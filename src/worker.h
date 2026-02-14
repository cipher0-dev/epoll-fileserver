#include <sys/epoll.h>

void handle_event(int epfd, struct epoll_event e);
void *worker(void *arg);
int start_pool(void);
void accept_loop(int epcfd, int epafd);
