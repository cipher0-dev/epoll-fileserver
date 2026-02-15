#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include <pthread.h>
#include <sys/resource.h>

#include "./record.h"

struct fd_record *records;
rlim_t max_fds;

void records_init(void) {
  struct rlimit lim;
  int err = getrlimit(RLIMIT_NOFILE, &lim);
  if (err == -1) {
    perror("getrlimit");
    exit(EXIT_FAILURE);
  }

  max_fds = lim.rlim_cur;

  void *ptr = calloc(lim.rlim_cur, sizeof(struct fd_record));
  if (ptr == NULL) {
    perror("calloc");
    exit(EXIT_FAILURE);
  }
  records = (struct fd_record *)ptr;
}

void record_init(int fd) {
  void *buf = malloc(BUF_SIZE);
  if (buf == NULL) {
    perror("malloc");
    exit(EXIT_FAILURE);
  }
  pthread_mutex_init(&records[fd].mu, NULL);
  records[fd].mode = IO_MODE_READ;
  records[fd].buf = (char *)buf;
  records[fd].read_idx = 0;
  records[fd].write_ffd = 0;
}

void record_free(int fd) {
  records[fd].mode = IO_MODE_READ;
  free(records[fd].buf);
  records[fd].buf = NULL;
  records[fd].read_idx = 0;
  records[fd].write_ffd = 0;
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

void record_transition_to_write_mode(int fd, int ffd) {
  records[fd].mode = IO_MODE_WRITE;
  records[fd].buf[0] = '\0';
  records[fd].read_idx = 0;
  records[fd].write_ffd = ffd;
}

void record_transition_to_read_mode(int fd) {
  records[fd].mode = IO_MODE_READ;
  records[fd].buf[0] = '\0';
  records[fd].read_idx = 0;
  close(records[fd].write_ffd);
  records[fd].write_ffd = 0;
}
