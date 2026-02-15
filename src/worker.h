#ifndef EFS_WORKER_H
#define EFS_WORKER_H

void records_init(void);
int start_pool(void);
void accept_loop(int epcfd, int epafd);

#endif
