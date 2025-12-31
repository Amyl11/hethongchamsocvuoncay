#ifndef AUTO_FERTILIZER_H
#define AUTO_FERTILIZER_H

#include <stdint.h>
#include "protocol.h"

// Khởi tạo hệ thống auto fertilizer
void init_auto_fertilizer();

// Start/stop auto mode
int start_auto_mode(SensorInfo *sensors, uint8_t count, uint32_t interval_minutes);
void stop_auto_mode();

// Lấy trạng thái
void get_auto_status(AutoFertilizerStatusMessage *status);

#endif // AUTO_FERTILIZER_H
