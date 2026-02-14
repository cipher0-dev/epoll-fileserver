#include <stdlib.h>

#include "./printers.h"
#include "./socket.h"
#include "./worker.h"

int main(int argc, char *argv[]) {
  if (argc != 3) {
    print_usage(argv[0]);
    return EXIT_FAILURE;
  }

  // TODO: does this need to be free'd when we are done listening?
  struct addrinfo *res = get_addr_info(argv[1], argv[2]);

  int epafd = listen_on_addrs(res);

  records_init();

  int epcfd = start_pool();

  accept_loop(epcfd, epafd);

  return EXIT_SUCCESS;
}
