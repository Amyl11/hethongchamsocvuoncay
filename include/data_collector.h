#ifndef DATA_COLLECTOR_H
#define DATA_COLLECTOR_H

#include "../include/protocol.h"

// Lấy dữ liệu từ sensor
int get_sensor_data(const char *ip, const char *token, float *nitrat, float *phosphat, float *kali, float *humidity);

// Cấu hình fertilizer
int configure_fertilizer(const char *ip, const char *token, float n_min, float p_min, float k_min, float c, float v);

// Auto fertilizer functions
// Return: 1 = started successfully, 2 = already running, 0 = failed
int start_auto_fertilizer(const char *ip, const char *token, SensorInfo *sensors, uint8_t count, uint32_t interval_minutes, AutoFertilizerStatusMessage *out_status);
int stop_auto_fertilizer(const char *ip, const char *token);
int get_auto_fertilizer_status(const char *ip, const char *token, AutoFertilizerStatusMessage *status);

#endif
