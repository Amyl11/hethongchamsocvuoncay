#ifndef STREAM_PROCESSING_H
#define STREAM_PROCESSING_H

#include <stddef.h>

// Nhận đủ n bytes (blocking)
int recv_all(int sock, char *buffer, size_t length);

// Gửi đủ n bytes (blocking)
int send_all(int sock, const char *buffer, size_t length);

#endif // STREAM_PROCESSING_H
