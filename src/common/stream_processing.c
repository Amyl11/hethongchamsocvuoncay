#include <stdio.h>
#include <errno.h>
#include <sys/socket.h>
#include <unistd.h>
#include "../include/stream_processing.h"

int recv_all(int sock, char *buffer, size_t length) {
    size_t total = 0;
    int n;
    
    while (total < length) {
        n = recv(sock, buffer + total, length - total, 0);
        
        if (n <= 0) {
            if (n == 0) {
                printf("[Stream] Connection closed\n");
                return -1;
            }
            // Check if it's a temporary error
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                printf("[Stream] Timeout waiting for data\n");
                return -1;
            }
            perror("[Stream] recv error");
            return -1;
        }
        
        total += n;
    }
    
    return total;
}

int send_all(int sock, const char *buffer, size_t length) {
    size_t total = 0;
    int n;
    
    while (total < length) {
        n = send(sock, buffer + total, length - total, 0);
        
        if (n <= 0) {
            if (n == 0) {
                printf("[Stream] Connection closed\n");
                return -1;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                printf("[Stream] Send timeout\n");
                return -1;
            }
            perror("[Stream] send error");
            return -1;
        }
        
        total += n;
    }
    
    return total;
}
