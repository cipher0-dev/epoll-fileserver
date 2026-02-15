#ifndef EFS_HTTP_H
#define EFS_HTTP_H

#include <unistd.h>

extern const char status_404[];
extern const char status_431[];
extern const char status_500[];

void write_status(int fd, const char *status);
bool done_reading_header(const char *buf, size_t max_len);
char *header_buf_to_path(char *buf, size_t max_len);

#endif
