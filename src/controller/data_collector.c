#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "../../include/data_collector.h"
#include "../../include/protocol.h"
#include "../../include/stream_processing.h"
#include "../../include/auth_helper.h"

#define PORT 8888
#define TIMEOUT_SEC 5

int get_sensor_data(const char *ip, const char *token, float *nitrat, float *phosphat, float *kali, float *humidity) {
    int sock;
    struct sockaddr_in server_addr;
    struct timeval timeout;
    
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
        return 0;
    
    timeout.tv_sec = TIMEOUT_SEC;
    timeout.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = inet_addr(ip);
    server_addr.sin_port = htons(PORT);
    
    if (connect(sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        close(sock);
        return 0;
    }
    
    // Gửi GET_SENSOR_DATA
    MessageHeader request;
    memset(&request, 0, sizeof(request));
    request.type = MSG_GET_SENSOR_DATA;
    request.length = 0;
    set_token(&request, token);
    
    printf("[Debug] Sending GET_SENSOR_DATA to %s...\n", ip);
    if (send_all(sock, (char*)&request, sizeof(request)) <= 0) {
        printf("[Debug] Send failed\n");
        close(sock);
        return 0;
    }
    printf("[Debug] Sent %zu bytes\n", sizeof(request));
    
    // Nhận SENSOR_DATA_RESPONSE
    printf("[Debug] Waiting for response (%zu bytes)...\n", sizeof(SensorDataResponseMessage));
    SensorDataResponseMessage response;
    if (recv_all(sock, (char*)&response, sizeof(response)) <= 0) {
        printf("[Debug] Recv failed\n");
        close(sock);
        return 0;
    }
    
    *nitrat = response.nitrat;
    *phosphat = response.phosphat;
    *kali = response.kali;
    *humidity = response.humidity;
    
    close(sock);
    return 1;
}

int configure_fertilizer(const char *ip, const char *token, float n_min, float p_min, float k_min, float c, float v) {
    int sock;
    struct sockaddr_in server_addr;
    struct timeval timeout;
    
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
        return 0;
    
    timeout.tv_sec = TIMEOUT_SEC;
    timeout.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = inet_addr(ip);
    server_addr.sin_port = htons(PORT);
    
    if (connect(sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        close(sock);
        return 0;
    }
    
    // Gửi SET_FERTILIZER_CONFIG
    SetFertilizerConfigMessage config;
    memset(&config, 0, sizeof(config));
    config.header.type = MSG_SET_FERTILIZER_CONFIG;
    config.header.length = sizeof(SetFertilizerConfigMessage) - sizeof(MessageHeader);
    set_token(&config.header, token);
    config.nmin = n_min;
    config.pmin = p_min;
    config.kmin = k_min;
    config.concentration = c;
    config.volume = v;
    
    if (send_all(sock, (char*)&config, sizeof(config)) <= 0) {
        close(sock);
        return 0;
    }
    
    // Nhận RESPONSE
    FertilizerConfigResponseMessage response;
    if (recv_all(sock, (char*)&response, sizeof(response)) <= 0) {
        close(sock);
        return 0;
    }
    
    close(sock);
    return 1;
}

int start_auto_fertilizer(const char *ip, const char *token, SensorInfo *sensors, uint8_t count, uint32_t interval_minutes, AutoFertilizerStatusMessage *out_status) {
    int sock;
    struct sockaddr_in server_addr;
    struct timeval timeout;
    
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
        return 0;
    
    timeout.tv_sec = TIMEOUT_SEC;
    timeout.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = inet_addr(ip);
    server_addr.sin_port = htons(PORT);
    
    if (connect(sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        close(sock);
        return 0;
    }
    
    // Lưu số sensors và interval trước khi gửi (để so sánh)
    uint8_t requested_count = count;
    uint32_t requested_interval = interval_minutes;
    
    // Gửi START_AUTO_FERTILIZER
    StartAutoFertilizerMessage msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_START_AUTO_FERTILIZER;
    msg.header.length = sizeof(StartAutoFertilizerMessage) - sizeof(MessageHeader);
    set_token(&msg.header, token);
    msg.sensor_count = count;
    memcpy(msg.sensors, sensors, sizeof(SensorInfo) * count);
    msg.interval_minutes = interval_minutes;
    
    if (send_all(sock, (char*)&msg, sizeof(msg)) <= 0) {
        close(sock);
        return 0;
    }
    
    // Nhận STATUS
    AutoFertilizerStatusMessage status;
    if (recv_all(sock, (char*)&status, sizeof(status)) <= 0) {
        close(sock);
        return 0;
    }
    
    // Copy status ra ngoài nếu cần
    if (out_status) {
        memcpy(out_status, &status, sizeof(AutoFertilizerStatusMessage));
    }
    
    close(sock);
    
    // Kiểm tra: nếu đang chạy với config khác -> đã bật từ trước
    if (status.is_running) {
        // Nếu số sensors hoặc interval khác với request -> đã bật từ trước
        if (status.sensor_count != requested_count || 
            status.interval_minutes != requested_interval) {
            return 2;  // Already running with different config
        }
        return 1;  // Started successfully (or already running with same config)
    }
    
    return 0;  // Failed to start
}

int stop_auto_fertilizer(const char *ip, const char *token) {
    int sock;
    struct sockaddr_in server_addr;
    struct timeval timeout;
    
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
        return 0;
    
    timeout.tv_sec = TIMEOUT_SEC;
    timeout.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = inet_addr(ip);
    server_addr.sin_port = htons(PORT);
    
    if (connect(sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        close(sock);
        return 0;
    }
    
    // Gửi STOP_AUTO_FERTILIZER
    StopAutoFertilizerMessage msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_STOP_AUTO_FERTILIZER;
    msg.header.length = 0;
    set_token(&msg.header, token);
    
    if (send_all(sock, (char*)&msg, sizeof(msg)) <= 0) {
        close(sock);
        return 0;
    }
    
    // Nhận STATUS
    AutoFertilizerStatusMessage status;
    if (recv_all(sock, (char*)&status, sizeof(status)) <= 0) {
        close(sock);
        return 0;
    }
    
    close(sock);
    return !status.is_running;
}

int get_auto_fertilizer_status(const char *ip, const char *token, AutoFertilizerStatusMessage *status) {
    int sock;
    struct sockaddr_in server_addr;
    struct timeval timeout;
    
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
        return 0;
    
    timeout.tv_sec = TIMEOUT_SEC;
    timeout.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = inet_addr(ip);
    server_addr.sin_port = htons(PORT);
    
    if (connect(sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        close(sock);
        return 0;
    }
    
    // Gửi GET_AUTO_STATUS
    MessageHeader msg;
    memset(&msg, 0, sizeof(msg));
    msg.type = MSG_AUTO_FERTILIZER_STATUS;
    msg.length = 0;
    set_token(&msg, token);
    
    if (send_all(sock, (char*)&msg, sizeof(msg)) <= 0) {
        close(sock);
        return 0;
    }
    
    // Nhận STATUS
    if (recv_all(sock, (char*)status, sizeof(AutoFertilizerStatusMessage)) <= 0) {
        close(sock);
        return 0;
    }
    
    close(sock);
    return 1;
}
