#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <pthread.h>
#include <sys/epoll.h>
#include <sys/resource.h>
#include <sys/sendfile.h>
#include <sys/socket.h>
#include <sys/stat.h>

#include "./epoll.h"
#include "./socket.h"

#define POOL_SIZE 3
#define BUF_SIZE 4096
#define IO_EPOLL_EVENTS_SIZE 10
#define ACCEPT_EPOLL_EVENTS_SIZE 10

const char *resp_500 = "500 Internal Server Error\r\n\r\n";

struct req_record {
  pthread_mutex_t mu;
  int n;
  char *buf;
};

struct req_record *records;
rlim_t max_fds;

void records_init(void) {
  struct rlimit lim;
  int err = getrlimit(RLIMIT_NOFILE, &lim);
  if (err == -1) {
    perror("getrlimit");
    exit(EXIT_FAILURE);
  }

  max_fds = lim.rlim_cur;

  void *ptr = calloc(lim.rlim_cur, sizeof(struct req_record));
  if (ptr == NULL) {
    perror("calloc");
    exit(EXIT_FAILURE);
  }
  records = (struct req_record *)ptr;
}

void record_init(int fd) {
  void *buf = malloc(BUF_SIZE);
  if (buf == NULL) {
    perror("malloc");
    exit(EXIT_FAILURE);
  }
  pthread_mutex_init(&records[fd].mu, NULL);
  records[fd].buf = (char *)buf;
}

void record_free(int fd) {
  records[fd].n = 0;
  free(records[fd].buf);
  records[fd].buf = NULL;
}

bool record_trylock(int fd) {
  int err = pthread_mutex_trylock(&records[fd].mu);
  if (err != 0) {
    if (err == EBUSY) {
      return false;
    }
    perror("pthread_mutex_trylock");
    exit(EXIT_FAILURE);
  }
  return true;
}

void record_unlock(int fd) {
  int err = pthread_mutex_unlock(&records[fd].mu);
  if (err != 0) {
    perror("pthread_mutex_unlock");
    exit(EXIT_FAILURE);
  }
}

void terminate_at_newline(char *buf, size_t max_len) {
  for (size_t i = 0; i < max_len; ++i) {
    if (buf[i] == '\n') {
      buf[i] = '\0';
      return;
    }
    if (buf[i] == '\0') {
      return;
    }
  }
}

void handle_event(int epfd, struct epoll_event e) {
  if (!(e.events & EPOLLIN)) {
    fprintf(stderr, "[%d] unknown epoll event type: %d\n", gettid(), e.events);
    return;
  }

  if (!record_trylock(e.data.fd)) {
    return;
  }

  fprintf(stderr, "[%d] working on fd: %d, type: %d\n", gettid(), e.data.fd,
          e.events);

  // TODO: huge assumption that reads are atomic, what about partial
  // reads?
  // TODO: if request header size exceeds BUF_SIZE, respond with 431
  int n = read(e.data.fd, records[e.data.fd].buf, BUF_SIZE);
  if (n < 0) {
    // TODO: what if read fails with EAGAIN/EWOULDBLOCK?
    perror("read (the silly one)");
    exit(EXIT_FAILURE);
  }
  if (n == 0) {
    fprintf(stderr, "[%d] removing fd: %d\n", gettid(), e.data.fd);
    // NOTE: since the fd gets closed, deleting from the epoll fd might not be
    // necessary
    int err = epoll_ctl(epfd, EPOLL_CTL_DEL, e.data.fd, NULL);
    if (err == -1) {
      perror("epoll_ctl");
      exit(EXIT_FAILURE);
    }
    record_free(e.data.fd);
    close(e.data.fd);
    goto unlock;
  }
  records[e.data.fd].n = n;

  terminate_at_newline(records[e.data.fd].buf, records[e.data.fd].n);

  int ffd = open(records[e.data.fd].buf, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
  if (ffd == -1) {
    perror("open");
    write(e.data.fd, resp_500, strlen(resp_500));
    goto unlock;
  }

  struct stat statbuf;
  int err = fstat(ffd, &statbuf);
  if (err == -1) {
    perror("fstat");
    write(e.data.fd, resp_500, strlen(resp_500));
    goto unlock;
  }

  // TODO: huge assumption that sendfile is atomic
  n = sendfile(e.data.fd, ffd, NULL, statbuf.st_size);
  if (n == -1) {
    perror("sendfile");
    write(e.data.fd, resp_500, strlen(resp_500));
    goto unlock;
  }

unlock:
  record_unlock(e.data.fd);
}

void *worker(void *arg) {
  int epfd = (int)(intptr_t)arg;
  fprintf(stderr, "[%d] worker started on fd: %d\n", gettid(), epfd);

  struct epoll_event events[IO_EPOLL_EVENTS_SIZE];
  for (;;) {
    int n = epoll_wait(epfd, events, IO_EPOLL_EVENTS_SIZE, -1);
    if (n == -1) {
      perror("epoll_wait");
      continue;
    }

    for (int i = 0; i < n; ++i) {
      handle_event(epfd, events[i]);
    }
  }
  return NULL;
}

int start_pool(void) {
  int epcfd = epoll_make();

  pthread_t threads[POOL_SIZE];
  for (int i = 0; i < POOL_SIZE; ++i) {
    int err =
        pthread_create(&threads[i], NULL, &worker, (void *)(intptr_t)epcfd);
    if (err != 0) {
      perror("pthread_create");
      exit(EXIT_FAILURE);
    }
  }

  return epcfd;
}

void accept_loop(int epcfd, int epafd) {
  struct epoll_event events[ACCEPT_EPOLL_EVENTS_SIZE];
  for (;;) {
    int n = epoll_wait(epafd, events, ACCEPT_EPOLL_EVENTS_SIZE, -1);
    if (n == -1) {
      perror("epoll_wait");
      exit(EXIT_FAILURE);
    }

    for (int i = 0; i < n; ++i) {
      struct epoll_event e = events[i];

      int cfd = accept(e.data.fd, NULL, NULL);
      if (cfd == -1) {
        perror("accept");
        if (cfd == EAGAIN || cfd == EWOULDBLOCK) {
          continue;
        }
        exit(EXIT_FAILURE);
      }

      set_nonblocking(cfd);

      record_init(cfd);

      epoll_add_read(epcfd, cfd);

      fprintf(stderr, "[%d] connection ready to handle, fd: %d\n", getpid(),
              cfd);
    }
  }
}
