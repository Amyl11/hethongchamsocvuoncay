#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>

#define PORT 8888               // Tất cả sensor đều dùng port 8888
#define SUBNET "192.168.0"      // Subnet để quét mạng mặc định
#define MAX_SENSOR_ID 32
#define MAX_PASSWORD 32
#define MAX_APP_ID 32
#define TOKEN_SIZE 16           // Token 16 bytes
#define MEASUREMENT_INTERVAL_MINUTES 5  // Chu kỳ đo của sensor (phút)

// Loại thông điệp
typedef enum {
    MSG_IDENTIFY_REQUEST = 1,   // Check server (không cần token)
    MSG_IDENTIFY_RESPONSE = 2,  // Server trả lời (không cần token)
    MSG_AUTH_REQUEST = 3,       // Yêu cầu xác thực
    MSG_AUTH_RESPONSE = 4,      // Trả token
    MSG_GET_SENSOR_DATA = 5,    // Controller yêu cầu dữ liệu sensor
    MSG_SENSOR_DATA_RESPONSE = 6, // Sensor trả dữ liệu
    MSG_GET_FERTILIZER_CONFIG = 7,     // Lấy cấu hình bón phân
    MSG_FERTILIZER_CONFIG_RESPONSE = 8, // Trả cấu hình
    MSG_SET_FERTILIZER_CONFIG = 9,     // Đặt cấu hình
    MSG_ACTIVATE_FERTILIZER = 10,        // Kích hoạt bón phân
    MSG_FERTILIZER_STATUS = 11,          // Trạng thái bón phân
    MSG_START_AUTO_FERTILIZER = 12,      // Bắt đầu bón phân tự động
    MSG_STOP_AUTO_FERTILIZER = 13,       // Dừng bón phân tự động
    MSG_AUTO_FERTILIZER_STATUS = 14      // Trạng thái bón phân tự động
} MessageType;

// Loại thiết bị
typedef enum {
    DEVICE_UNKNOWN = 0,
    DEVICE_SENSOR = 1,          // Cảm biến (NPK, humidity)
    DEVICE_FERTILIZER = 2,      // Bộ bón phân NPK tự động
    DEVICE_ACTUATOR = 3,        // Thiết bị điều khiển khác (pump, fan)
    DEVICE_CONTROLLER = 4       // Bộ điều khiển trung tâm
} DeviceType;

// Header chung (có token cho tất cả messages trừ IDENTIFY và AUTH)
typedef struct {
    uint8_t type;
    uint32_t length;
    char token[TOKEN_SIZE];  // Token xác thực (rỗng nếu không cần)
} __attribute__((packed)) MessageHeader;

// 1. IDENTIFY REQUEST (Controller → Server)
typedef struct {
    MessageHeader header;
} __attribute__((packed)) IdentifyRequestMessage;

// 2. IDENTIFY RESPONSE (Server → Controller)
typedef struct {
    MessageHeader header;
    uint8_t device_type;        // DEVICE_SENSOR, DEVICE_ACTUATOR...
    char device_id[MAX_SENSOR_ID];  // ID duy nhất của thiết bị
} __attribute__((packed)) IdentifyResponseMessage;

// 3. AUTH REQUEST (Controller → Device)
typedef struct {
    MessageHeader header;
    char password[MAX_PASSWORD];
    char app_id[MAX_APP_ID];
} __attribute__((packed)) AuthRequestMessage;

// 4. AUTH RESPONSE (Device → Controller)
typedef struct {
    MessageHeader header;
    char token[TOKEN_SIZE];     // Token được tạo từ password
    uint8_t success;            // 1 = thành công, 0 = thất bại
} __attribute__((packed)) AuthResponseMessage;

// 5. GET SENSOR DATA REQUEST (Controller → Sensor)
typedef struct {
    MessageHeader header;
} __attribute__((packed)) GetSensorDataMessage;

// 6. SENSOR DATA RESPONSE (Sensor → Controller)
typedef struct {
    MessageHeader header;
    char sensor_id[MAX_SENSOR_ID];
    float nitrat;
    float phosphat;
    float kali;
    float humidity;
    uint32_t timestamp;
} __attribute__((packed)) SensorDataResponseMessage;

// 7. GET FERTILIZER CONFIG REQUEST (Controller → Fertilizer)
typedef struct {
    MessageHeader header;
} __attribute__((packed)) GetFertilizerConfigMessage;

// 8. FERTILIZER CONFIG RESPONSE (Fertilizer → Controller)
typedef struct {
    MessageHeader header;
    float nmin;        // Ngưỡng nitrat tối thiểu (mg)
    float pmin;        // Ngưỡng phosphat tối thiểu (mg)
    float kmin;        // Ngưỡng kali tối thiểu (mg)
    float concentration; // Nồng độ phân bón C (gam/lít)
    float volume;      // Lượng nước tưới V (lít)
} __attribute__((packed)) FertilizerConfigResponseMessage;

// 9. SET FERTILIZER CONFIG (Controller → Fertilizer)
typedef struct {
    MessageHeader header;
    float nmin;
    float pmin;
    float kmin;
    float concentration;
    float volume;
} __attribute__((packed)) SetFertilizerConfigMessage;

// 10. ACTIVATE FERTILIZER (Controller → Fertilizer)
typedef struct {
    MessageHeader header;
    uint8_t activate;  // 1 = bón phân, 0 = dừng
} __attribute__((packed)) ActivateFertilizerMessage;

// 11. FERTILIZER STATUS (Fertilizer → Controller)
typedef struct {
    MessageHeader header;
    uint8_t is_active;      // 1 = đang bón, 0 = dừng
    uint32_t timestamp;     // Thời gian bắt đầu bón
    float total_volume;     // Tổng lượng nước đã tưới (lít)
} __attribute__((packed)) FertilizerStatusMessage;

// 12. START AUTO FERTILIZER (Controller → Fertilizer)
#define MAX_AUTO_SENSORS 10
typedef struct {
    char ip[16];            // IP của sensor
    char token[TOKEN_SIZE]; // Token xác thực
} __attribute__((packed)) SensorInfo;

typedef struct {
    MessageHeader header;
    uint8_t sensor_count;                  // Số lượng sensors
    SensorInfo sensors[MAX_AUTO_SENSORS];  // Danh sách sensors
    uint32_t interval_minutes;             // Chu kỳ kiểm tra (phút)
} __attribute__((packed)) StartAutoFertilizerMessage;

// 13. STOP AUTO FERTILIZER (Controller → Fertilizer)
typedef struct {
    MessageHeader header;
} __attribute__((packed)) StopAutoFertilizerMessage;

// 14. AUTO FERTILIZER STATUS (Fertilizer → Controller)
typedef struct {
    MessageHeader header;
    uint8_t is_running;        // 1 = đang chạy auto, 0 = dừng
    uint8_t sensor_count;      // Số sensors đang theo dõi
    uint32_t interval_minutes; // Chu kỳ kiểm tra
    uint32_t last_check_time;  // Lần check cuối
    uint32_t next_check_time;  // Lần check tiếp theo
    float avg_nitrat;          // NPK trung bình lần check cuối
    float avg_phosphat;
    float avg_kali;
    uint8_t last_action;       // 1 = đã bón, 0 = không bón
} __attribute__((packed)) AutoFertilizerStatusMessage;

#endif // PROTOCOL_H
