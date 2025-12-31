#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "../../include/protocol.h"
#include "../../include/sensor_handler.h"
#include "../../include/stream_processing.h"
#include "../../include/auth_helper.h"

// Struct truyền data cho client thread
typedef struct {
    int client_sock;
    char sensor_id[MAX_SENSOR_ID];
} ClientThreadData;

// Thread xử lý mỗi client
void *client_handler_thread(void *param) {
    ClientThreadData *data = (ClientThreadData*)param;
    printf("[Thread %lu] Xu ly client moi\n", pthread_self());
    
    handle_client_request(data->client_sock, data->sensor_id);
    
    printf("[Thread %lu] Dong ket noi\n", pthread_self());
    free(data);
    return NULL;
}

// Thread đo định kỳ
void *measurement_thread(void *param) {
    (void)param;  // Unused
    printf("[Thread] Bat dau do tu dong moi %d phut\n", MEASUREMENT_INTERVAL_MINUTES);
    
    // Đo lần đầu ngay
    update_cached_measurement();
    
    while (1) {
        sleep(MEASUREMENT_INTERVAL_MINUTES * 60);  // T phút
        update_cached_measurement();
    }
    
    return NULL;
}

int main(int argc, char *argv[]) {
    int server_sock, client_sock;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_addr_len = sizeof(client_addr);
    char sensor_id[MAX_SENSOR_ID];
    
    // Tạo sensor ID (có thể truyền vào hoặc auto)
    if (argc >= 2) {
        snprintf(sensor_id, MAX_SENSOR_ID, "SENSOR_%s", argv[1]);
    } else {
        strcpy(sensor_id, "SENSOR_AUTO");
    }
    
    srand(time(NULL));
    
    printf("========================================\n");
    printf("   SENSOR SERVER - %s\n", sensor_id);
    printf("========================================\n\n");
    
    // Tạo socket
    server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock < 0) {
        perror("Loi tao socket");
        return 1;
    }
    
    // Set SO_REUSEADDR để tránh "Address already in use"
    int opt = 1;
    if (setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt");
    }
    
    // Bind
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);
    
    if (bind(server_sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("Loi bind port");
        close(server_sock);
        return 1;
    }
    
    // Listen
    if (listen(server_sock, 5) < 0) {
        perror("Loi listen");
        close(server_sock);
        return 1;
    }
    
    printf("[OK] Sensor server dang nghe port %d...\n", PORT);
    
    // Khởi tạo mutex TRƯỚC KHI tạo thread
    init_sensor_mutex();
    
    // Khởi động thread đo định kỳ
    pthread_t measure_thread;
    if (pthread_create(&measure_thread, NULL, measurement_thread, NULL) != 0) {
        perror("Loi tao measurement thread");
        close(server_sock);
        return 1;
    }
    pthread_detach(measure_thread);
    printf("[OK] Measurement thread da khoi dong (T = %d phut)\n\n", MEASUREMENT_INTERVAL_MINUTES);
    
    printf("[OK] Cho ket noi tu controllers (multi-threaded)...\n\n");
    
    // Accept loop - tạo thread cho mỗi client
    while (1) {
        client_sock = accept(server_sock, (struct sockaddr*)&client_addr, &client_addr_len);
        
        if (client_sock >= 0) {
            printf("[Ket noi moi] Tao thread xu ly...\n");
            
            // Alloc data cho thread
            ClientThreadData *thread_data = (ClientThreadData*)malloc(sizeof(ClientThreadData));
            thread_data->client_sock = client_sock;
            strncpy(thread_data->sensor_id, sensor_id, MAX_SENSOR_ID);
            
            // Tạo thread
            pthread_t client_thread;
            if (pthread_create(&client_thread, NULL, client_handler_thread, thread_data) != 0) {
                perror("[Loi] Khong tao duoc thread, xu ly dong bo");
                handle_client_request(client_sock, sensor_id);
                free(thread_data);
            } else {
                pthread_detach(client_thread);  // Detach thread
            }
        }
    }
    
    close(server_sock);
    return 0;
}
