#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

void print_usage(char *cmd) {
  fprintf(stderr, "usage: %s <host> <port>\n", cmd);
}

void print_listening(const struct sockaddr *addr, socklen_t addrlen) {
  char host[NI_MAXHOST];
  char serv[NI_MAXSERV];

  int err = getnameinfo(addr, addrlen, host, sizeof(host), serv, sizeof(serv),
                        NI_NUMERICHOST | NI_NUMERICSERV);
  if (err != 0) {
    perror("getnameinfo");
    exit(EXIT_FAILURE);
  }

  const char *fmt = "[%ld] listening on %s:%s\n";
  if (addrlen == 28) {
    // ipv6 addr needs special formatting cus it is a special boy!
    fmt = "[%ld] listening on [%s]:%s\n";
  }
  fprintf(stderr, fmt, getpid(), host, serv);
}
