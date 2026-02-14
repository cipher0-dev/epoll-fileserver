#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include <pthread.h>
#include <sys/epoll.h>
#include <sys/socket.h>

#include "./epoll.h"
#include "./socket.h"

#define POOL_SIZE 3
#define BUF_SIZE 4096
#define IO_EPOLL_EVENTS_SIZE 10
#define ACCEPT_EPOLL_EVENTS_SIZE 10

// TODO: this is just temporary to implement echo server
struct echo_record {
  pthread_mutex_t mu;
  int n;
  char *buf;
};

// TODO: this is just temporary to implement echo server
// TODO: this needs to be sized based on ulimit
struct echo_record bufs[4096];

void handle_event(int epfd, struct epoll_event e) {
  int err = pthread_mutex_trylock(&bufs[e.data.fd].mu);
  if (err != 0) {
    if (err == EBUSY) {
      goto cleanup;
    }
    perror("pthread_mutex_trylock");
    exit(EXIT_FAILURE);
  }

  fprintf(stderr, "[%ld] working on fd: %d, type: %d\n", pthread_self(),
          e.data.fd, e.events);

  if (e.events & EPOLLIN) {
    // TODO: huge assumption that reads are atomic, what about partial
    // reads?
    int n = read(e.data.fd, bufs[e.data.fd].buf, BUF_SIZE);
    if (n < 0) {
      // TODO: what if read fails with EAGAIN/EWOULDBLOCK?
      perror("read");
      exit(EXIT_FAILURE);
    }
    if (n == 0) {
      fprintf(stderr, "removing fd: %d\n", e.data.fd);
      err = epoll_ctl(epfd, EPOLL_CTL_DEL, e.data.fd, NULL);
      if (err == -1) {
        perror("epoll_ctl");
        exit(EXIT_FAILURE);
      }
    }
    bufs[e.data.fd].n = n;

    n = write(e.data.fd, bufs[e.data.fd].buf, bufs[e.data.fd].n);
    if (n < 0) {
      // TODO: what if read fails with EAGAIN/EWOULDBLOCK?
      perror("read");
      exit(EXIT_FAILURE);
    }
  } else if (e.events & EPOLLOUT) {
    // TODO: need to figure out handling delayed/partial writes
  } else {
    fprintf(stderr, "unknown epoll event type: %d\n", e.events);
  }

cleanup:
  bufs[e.data.fd].n = 0;
  free(bufs[e.data.fd].buf);
  bufs[e.data.fd].buf = NULL;
  err = pthread_mutex_unlock(&bufs[e.data.fd].mu);
  if (err != 0) {
    perror("pthread_mutex_unlock");
    exit(EXIT_FAILURE);
  }
}

void *worker(void *arg) {
  int epfd = (int)(intptr_t)arg;
  fprintf(stderr, "[%ld] worker started on fd: %d\n", pthread_self(), epfd);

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

      void *buf = malloc(BUF_SIZE);
      if (buf == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
      }
      pthread_mutex_init(&bufs[cfd].mu, NULL);
      bufs[cfd].n = 0;
      bufs[cfd].buf = (char *)buf;

      epoll_add_read(epcfd, cfd);

      fprintf(stderr, "connection ready to handle!\n");
    }
  }
}
