#ifndef EFS_RECORD_H
#define EFS_RECORD_H

#define BUF_SIZE 4096

#include <pthread.h>
#include <sys/resource.h>

enum io_mode { IO_MODE_READ, IO_MODE_WRITE };

struct fd_record {
  pthread_mutex_t mu; // ensures a single worker thread has exclusive access
  enum io_mode mode;  // determines if fd is in read or write mode
  char *buf;          // buffer to read request header into
  int read_idx;       // index to track read offset while reading
  int write_ffd;      // opened file fd to track file offset while writing
};

extern struct fd_record *records;
extern rlim_t max_fds;

void records_init(void);
void record_init(int fd);
void record_free(int fd);
bool record_trylock(int fd);
void record_unlock(int fd);
void record_transition_to_write_mode(int fd, int ffd);
void record_transition_to_read_mode(int fd);

#endif
