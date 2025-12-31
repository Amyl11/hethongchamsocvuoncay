#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "../../include/fertilizer_handler.h"
#include "../../include/auto_fertilizer.h"

#define PORT 8888

typedef struct {
    int client_sock;
    char device_id[50];
} ClientThreadParams;

void *client_handler_thread(void *param) {
    ClientThreadParams *params = (ClientThreadParams*)param;
    printf("[Thread %lu] Handling client connection\n", pthread_self());
    
    handle_fertilizer_request(params->client_sock, params->device_id);
    
    free(params);
    return NULL;
}

int main(int argc, char *argv[]) {
    char device_id[50];
    
    // Đọc device ID từ command line
    if (argc < 2) {
        printf("Usage: %s <DEVICE_ID>\n", argv[0]);
        printf("Example: %s FERTILIZER_001\n", argv[0]);
        return 1;
    }
    
    strncpy(device_id, argv[1], sizeof(device_id) - 1);
    device_id[sizeof(device_id) - 1] = '\0';
    
    int server_sock, client_sock;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    int opt = 1;
    
    printf("=== FERTILIZER DEVICE ===\n");
    printf("Device ID: %s\n", device_id);
    printf("Port: %d\n", PORT);
    
    // Khởi tạo mutex
    init_fertilizer_mutex();
    init_auto_fertilizer();
    
    // Cấu hình mặc định: Nmin=15, Pmin=10, Kmin=20, C=100, V=10
    update_fertilizer_config(15.0, 10.0, 20.0, 100.0, 10.0);
    
    // Tạo socket
    server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock < 0) {
        perror("socket failed");
        return 1;
    }
    
    // SO_REUSEADDR để tránh "Address already in use"
    if (setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt");
        close(server_sock);
        return 1;
    }
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);
    
    if (bind(server_sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind failed");
        close(server_sock);
        return 1;
    }
    
    if (listen(server_sock, 5) < 0) {
        perror("listen failed");
        close(server_sock);
        return 1;
    }
    
    printf("[Listening] Waiting for connections...\n\n");
    
    while (1) {
        client_sock = accept(server_sock, (struct sockaddr*)&client_addr, &client_len);
        if (client_sock < 0) {
            perror("accept failed");
            continue;
        }
        
        printf("[Accept] Connection from %s:%d\n",
               inet_ntoa(client_addr.sin_addr),
               ntohs(client_addr.sin_port));
        
        // Tạo thread xử lý client
        ClientThreadParams *params = malloc(sizeof(ClientThreadParams));
        params->client_sock = client_sock;
        strncpy(params->device_id, device_id, sizeof(params->device_id));
        
        pthread_t client_thread;
        if (pthread_create(&client_thread, NULL, client_handler_thread, params) != 0) {
            perror("pthread_create");
            free(params);
            close(client_sock);
            continue;
        }
        
        // Detach thread để tự động cleanup
        pthread_detach(client_thread);
    }
    
    close(server_sock);
    return 0;
}
