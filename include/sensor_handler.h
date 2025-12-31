#ifndef SENSOR_HANDLER_H
#define SENSOR_HANDLER_H

// Khởi tạo mutex cho sensor
void init_sensor_mutex();

// Xử lý các request từ controller
void handle_client_request(int client_sock, const char *sensor_id);

// Tạo dữ liệu cảm biến ngẫu nhiên
void generate_sensor_data(float *nitrat, float *phosphat, float *kali, float *hum);

// Cập nhật dữ liệu đo (tự động mỗi T phút)
void update_cached_measurement();

// Lấy dữ liệu đo gần nhất
void get_cached_measurement(float *nitrat, float *phosphat, float *kali, float *hum);

#endif // SENSOR_HANDLER_H
