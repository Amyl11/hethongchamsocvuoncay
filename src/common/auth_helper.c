#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../include/auth_helper.h"

// Hash đơn giản (djb2)
static unsigned long hash_string(const char *str) {
    unsigned long hash = 5381;
    int c;
    while ((c = *str++)) {
        hash = ((hash << 5) + hash) + c;
    }
    return hash;
}

void generate_token(const char *password, const char *app_id, char *token_out) {
    unsigned long hash1 = hash_string(password);
    unsigned long hash2 = hash_string(app_id);
    unsigned long random = rand();
    
    unsigned long combined = hash1 ^ hash2 ^ random;
    
    snprintf(token_out, TOKEN_SIZE + 1, "%016lX", combined);
    
    printf("[Auth] Token generated: %s\n", token_out);
}

int validate_token(const char *token, const char *stored_token) {
    return (strcmp(token, stored_token) == 0);
}

void set_token(MessageHeader *header, const char *token) {
    strncpy(header->token, token, TOKEN_SIZE);
}

int check_token(const MessageHeader *header, const char *stored_token) {
    // Không check token cho IDENTIFY và AUTH messages
    if (header->type == MSG_IDENTIFY_REQUEST || 
        header->type == MSG_IDENTIFY_RESPONSE ||
        header->type == MSG_AUTH_REQUEST ||
        header->type == MSG_AUTH_RESPONSE) {
        return 1;
    }
    
    return validate_token(header->token, stored_token);
}
