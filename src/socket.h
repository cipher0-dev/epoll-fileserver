#ifndef EFS_SOCKET_H
#define EFS_SOCKET_H

void set_nonblocking(int fd);
struct addrinfo *get_addr_info(const char *host, const char *port);
void free_addr_info(struct addrinfo *res);
int listen_on_addrs(struct addrinfo *res);

#endif
