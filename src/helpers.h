#ifndef EFS_HELPERS_H
#define EFS_HELPERS_H

#include <netdb.h>

void print_usage(char *cmd);
void print_listening(const struct sockaddr *addr, socklen_t addrlen);
void string_terminate_at_newline(char *buf, size_t max_len);

#endif
