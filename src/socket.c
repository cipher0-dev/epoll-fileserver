#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>

#include "./epoll.h"
#include "./helpers.h"
#include "./socket.h"

void set_nonblocking(int fd) {
  int flags = fcntl(fd, F_GETFL, 0);
  if (flags == -1) {
    perror("fcntl F_GETFL");
    exit(EXIT_FAILURE);
  }

  flags |= O_NONBLOCK;
  if (fcntl(fd, F_SETFL, flags) == -1) {
    perror("fcntl F_SETFL");
    exit(EXIT_FAILURE);
  }
}

struct addrinfo *get_addr_info(const char *host, const char *port) {
  struct addrinfo hints = {
      .ai_family = AF_UNSPEC,
      .ai_socktype = SOCK_STREAM,
  };

  struct addrinfo *res;
  int err = getaddrinfo(host, port, &hints, &res);
  if (err != 0) {
    perror("getaddrinfo");
    exit(EXIT_FAILURE);
  }
  return res;
}

void free_addr_info(struct addrinfo *res) { freeaddrinfo(res); }

int listen_and_bind(struct addrinfo *rp) {
  int fd =
      socket(rp->ai_family, rp->ai_socktype | SOCK_NONBLOCK, rp->ai_protocol);
  if (fd == -1) {
    perror("socket");
    exit(EXIT_FAILURE);
  }

  int opt = 1;
  int err = setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
  if (err == -1) {
    perror("setsockopt");
    exit(EXIT_FAILURE);
  }

  err = bind(fd, rp->ai_addr, rp->ai_addrlen);
  if (err != 0) {
    perror("bind");
    exit(EXIT_FAILURE);
  }

  err = listen(fd, 1024);
  if (err < 0) {
    perror("listen");
    exit(EXIT_FAILURE);
  }

  return fd;
}

int listen_on_addrs(struct addrinfo *res) {
  // epoll fd for accepting connections
  int epafd = epoll_make();

  // iterate over result and create sockets to accept on
  int afd_count = 0;
  struct addrinfo *rp;
  for (rp = res; rp != NULL; rp = rp->ai_next) {
    int afd = listen_and_bind(rp);

    epoll_add_read(epafd, afd);

    print_listening(rp->ai_addr, rp->ai_addrlen);

    afd_count++;
  }
  if (afd_count < 1) {
    fprintf(stderr, "no sockets were added\n");
    exit(EXIT_FAILURE);
  }

  return epafd;
}
