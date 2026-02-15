#ifndef EFS_EPOLL_H
#define EFS_EPOLL_H

int epoll_make(void);
void epoll_add_read(int efd, int fd);
void epoll_mod_write(int efd, int fd);
void epoll_mod_read(int efd, int fd);
void epoll_del(int efd, int fd);

#endif
