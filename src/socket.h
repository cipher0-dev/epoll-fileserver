
void set_nonblocking(int fd);
struct addrinfo *get_addr_info(const char *host, const char *port);
int listen_and_bind(struct addrinfo *rp);
int listen_on_addrs(struct addrinfo *res);
