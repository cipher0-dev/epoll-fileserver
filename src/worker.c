#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include <pthread.h>
#include <sys/epoll.h>
#include <sys/sendfile.h>
#include <sys/socket.h>
#include <sys/stat.h>

#include "./epoll.h"
#include "./helpers.h"
#include "./http.h"
#include "./record.h"
#include "./socket.h"
#include "./worker.h"

#define POOL_SIZE 3
#define IO_EPOLL_EVENTS_SIZE 10
#define ACCEPT_EPOLL_EVENTS_SIZE 10

void close_connection(int epfd, int fd) {
  fprintf(stderr, "[%d] removing fd: %d\n", gettid(), fd);
  // NOTE: Since fd gets closed, deleting from efd might not be necessary.
  epoll_del(epfd, fd);
  record_free(fd);
  close(fd);
}

// TODO: should probably ignore dotfiles
void handle_read_event(int epfd, struct epoll_event e) {
  if (!record_trylock(e.data.fd)) {
    return;
  }

  struct fd_record *record = &records[e.data.fd];

  if (record->mode != IO_MODE_READ) {
    goto unlock;
  }

  fprintf(stderr,
          "[%d] reading from fd: %d, type: %d, read_idx: %d, buf: %.*s\n",
          gettid(), e.data.fd, e.events, record->read_idx, record->read_idx,
          record->buf);

  if (BUF_SIZE - record->read_idx < 1) {
    write_status(e.data.fd, status_431);
    close_connection(epfd, e.data.fd);
    goto unlock;
  }

  ssize_t n = read(e.data.fd, record->buf + record->read_idx,
                   BUF_SIZE - record->read_idx);
  if (n < 0) {
    if (n == EAGAIN || n == EWOULDBLOCK) {
      goto unlock;
    }
    // TODO: debug situation where client closes connection and server crashes
    perror("read");
    write_status(e.data.fd, status_500);
    close_connection(epfd, e.data.fd);
    goto unlock;
  }
  if (n == 0) {
    close_connection(epfd, e.data.fd);
    goto unlock;
  }
  record->read_idx += n;

  // TODO: add debug logging mode, disable for now
  // fprintf(stderr, "[%d] read from fd: %d, type: %d, read_idx: %d, buf:
  // %.*s\n",
  //         gettid(), e.data.fd, e.events, record->read_idx, record->read_idx,
  //         record->buf);

  if (!done_reading_header(record->buf, record->read_idx)) {
    goto unlock;
  }
  char *path = header_buf_to_path(record->buf, record->read_idx);
  if (path == NULL) {
    // TODO: should probably write out 4xx as well
    close_connection(epfd, e.data.fd);
    goto unlock;
  }

  int ffd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
  if (ffd == -1) {
    if (errno == ENOENT) {
      write_status(e.data.fd, status_404);
      // TODO: do not require closing connection for every error, need to
      // transition back to reading next header
      close_connection(epfd, e.data.fd);
      goto unlock;
    }
    perror("open");
    write_status(e.data.fd, status_500);
    // TODO: do not require closing connection for every error, need to
    // transition back to reading next header
    close_connection(epfd, e.data.fd);
    goto unlock;
  }

  // TODO: write http header for file contents

  record_transition_to_write_mode(e.data.fd, ffd);
  epoll_mod_write(epfd, e.data.fd);

unlock:
  record_unlock(e.data.fd);
}

void handle_write_event(int epfd, struct epoll_event e) {
  if (!record_trylock(e.data.fd)) {
    return;
  }

  struct fd_record *record = &records[e.data.fd];

  if (record->mode != IO_MODE_WRITE) {
    goto unlock;
  }

  fprintf(stderr, "[%d] writing to fd: %d, type: %d\n", gettid(), e.data.fd,
          e.events);

  struct stat statbuf;
  int err = fstat(record->write_ffd, &statbuf);
  if (err == -1) {
    perror("fstat");
    write_status(e.data.fd, status_500);
    goto transition_to_read;
  }

  ssize_t n = sendfile(e.data.fd, record->write_ffd, NULL, statbuf.st_size);
  if (n < 0) {
    if (n == EAGAIN || n == EWOULDBLOCK) {
      goto unlock;
    }
    perror("sendfile");
    write_status(e.data.fd, status_500);
    close_connection(epfd, e.data.fd);
    goto transition_to_read;
  }

  off_t offset = lseek(record->write_ffd, 0, SEEK_CUR);
  if (offset == (off_t)-1) {
    perror("lseek");
    close_connection(epfd, e.data.fd);
    goto transition_to_read;
  }

  if (offset < statbuf.st_size) {
    goto unlock;
  }

transition_to_read:
  record_transition_to_read_mode(e.data.fd);
  epoll_mod_read(epfd, e.data.fd);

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
      if (n != EINTR) {
        perror("epoll_wait");
      }
      continue;
    }

    for (int i = 0; i < n; ++i) {
      if (events[i].events & EPOLLIN) {
        handle_read_event(epfd, events[i]);
      }
      if (events[i].events & EPOLLOUT) {
        handle_write_event(epfd, events[i]);
      }
      if (!(events[i].events & EPOLLIN) && !(events[i].events & EPOLLOUT)) {
        fprintf(stderr, "[%d] unknown epoll event type: %d\n", gettid(),
                events[i].events);
      }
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
      if (n != EINTR) {
        perror("epoll_wait");
      }
      continue;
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
