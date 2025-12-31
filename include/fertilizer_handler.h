#ifndef FERTILIZER_HANDLER_H
#define FERTILIZER_HANDLER_H

#include <time.h>

// Khởi tạo mutex cho fertilizer
void init_fertilizer_mutex();

// Cập nhật cấu hình (ngưỡng, nồng độ, thể tích)
void update_fertilizer_config(float n_min, float p_min, float k_min, float c, float v);

// Lấy cấu hình hiện tại
void get_fertilizer_config(float *n_min, float *p_min, float *k_min, float *c, float *v);

// Xử lý request từ controller
void handle_fertilizer_request(int client_sock, const char *fert_id);

#endif
