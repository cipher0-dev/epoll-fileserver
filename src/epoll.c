#include <stdio.h>
#include <stdlib.h>
#include <sys/epoll.h>

#include "./epoll.h"

int epoll_make(void) {
  int fd = epoll_create1(0);
  if (fd == -1) {
    perror("epoll_create1");
    exit(EXIT_FAILURE);
  }
  return fd;
}

void epoll_add_read(int efd, int fd) {
  struct epoll_event event = {
      .events = EPOLLIN,
      .data.fd = fd,
  };
  int err = epoll_ctl(efd, EPOLL_CTL_ADD, fd, &event);
  if (err == -1) {
    perror("epoll_ctl");
    exit(EXIT_FAILURE);
  }
}

void epoll_mod_write(int efd, int fd) {
  struct epoll_event event = {
      .events = EPOLLOUT,
      .data.fd = fd,
  };
  int err = epoll_ctl(efd, EPOLL_CTL_MOD, fd, &event);
  if (err == -1) {
    perror("epoll_ctl");
    exit(EXIT_FAILURE);
  }
}

void epoll_mod_read(int efd, int fd) {
  struct epoll_event event = {
      .events = EPOLLIN,
      .data.fd = fd,
  };
  int err = epoll_ctl(efd, EPOLL_CTL_MOD, fd, &event);
  if (err == -1) {
    perror("epoll_ctl");
    exit(EXIT_FAILURE);
  }
}

void epoll_del(int efd, int fd) {
  int err = epoll_ctl(efd, EPOLL_CTL_DEL, fd, NULL);
  if (err == -1) {
    perror("epoll_ctl");
    exit(EXIT_FAILURE);
  }
}
