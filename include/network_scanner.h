#ifndef NETWORK_SCANNER_H
#define NETWORK_SCANNER_H

#include "../include/protocol.h"

#define MAX_DEVICES 50

typedef struct {
    char ip_address[16];
    int device_type;
    char device_id[MAX_SENSOR_ID];
    int authenticated;
    char token[TOKEN_SIZE];  // Lưu token sau khi authenticate
} DiscoveredDevice;

// Quét mạng và phát hiện thiết bị
int scan_network(DiscoveredDevice *devices, int max_devices);

// Xác thực với thiết bị
int authenticate_device(const char *ip, const char *password, const char *app_id, char *token_out);

#endif
