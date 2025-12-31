#ifndef AUTH_HELPER_H
#define AUTH_HELPER_H

#include "protocol.h"

// Tạo token từ password + app_id
void generate_token(const char *password, const char *app_id, char *token_out);

// Validate token
int validate_token(const char *token, const char *stored_token);

// Set token vào message header
void set_token(MessageHeader *header, const char *token);

// Check token từ message header (trả về 1 nếu hợp lệ hoặc không cần check)
int check_token(const MessageHeader *header, const char *stored_token);

#endif // AUTH_HELPER_H
