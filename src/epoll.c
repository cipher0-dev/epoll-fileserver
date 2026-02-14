#include <stdio.h>
#include <stdlib.h>
#include <sys/epoll.h>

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

int epoll_make(void) {
  int fd = epoll_create1(0);
  if (fd == -1) {
    perror("epoll_create1");
    exit(EXIT_FAILURE);
  }
  return fd;
}
