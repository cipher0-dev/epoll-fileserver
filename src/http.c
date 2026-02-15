#include <stdbool.h>
#include <string.h>
#include <unistd.h>

#include "./http.h"

const char status_404[] = "404 Not Found\r\n\r\n";
const char status_431[] = "431 Request Header Fields Too Large\r\n\r\n";
const char status_500[] = "500 Internal Server Error\r\n\r\n";

void write_status(int fd, const char *status) {
  write(fd, status, strlen(status_500));
}

bool done_reading_header(const char *buf, size_t max_len) {
  for (size_t i = 0; i < max_len; ++i) {
    // TODO: modify this one we implement http 1.1
    if (buf[i] == '\n') {
      return true;
    }
  }
  return false;
}

char *header_buf_to_path(char *buf, size_t max_len) {
  char *ptr = buf;
  for (size_t i = 0; i < max_len; ++i) {
    // TODO: modify this one we implement http 1.1
    if (buf[i] == '\n') {
      buf[i] = '\0';
      return ptr;
    }
    if (buf[i] == '\0') {
      return ptr;
    }
  }
  return NULL;
}
