#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "../../include/auto_fertilizer.h"
#include "../../include/protocol.h"
#include "../../include/stream_processing.h"
#include "../../include/fertilizer_handler.h"

// Auto mode state
static pthread_t auto_thread;
static int auto_running = 0;
static pthread_mutex_t auto_mutex;
static int auto_mutex_initialized = 0;

// Sensor list
static SensorInfo sensor_list[MAX_AUTO_SENSORS];
static uint8_t sensor_count = 0;
static uint32_t check_interval_minutes = 5;

// Last check data
static time_t last_check_time = 0;
static float last_avg_nitrat = 0.0;
static float last_avg_phosphat = 0.0;
static float last_avg_kali = 0.0;
static uint8_t last_fertilized = 0;

void init_auto_fertilizer() {
    if (!auto_mutex_initialized) {
        pthread_mutex_init(&auto_mutex, NULL);
        auto_mutex_initialized = 1;
        printf("[Auto] Mutex initialized\n");
    }
}

// Lấy dữ liệu từ 1 sensor
static int get_sensor_data_internal(const char *ip, const char *token, float *n, float *p, float *k) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        printf("[Auto] Socket error for %s\n", ip);
        return 0;
    }
    
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    inet_pton(AF_INET, ip, &addr.sin_addr);
    
    // Set timeout
    struct timeval timeout;
    timeout.tv_sec = 5;
    timeout.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    
    if (connect(sock, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        printf("[Auto] Connect failed to %s\n", ip);
        close(sock);
        return 0;
    }
    
    // Gửi request
    GetSensorDataMessage request;
    memset(&request, 0, sizeof(request));
    request.header.type = MSG_GET_SENSOR_DATA;
    request.header.length = 0;
    memcpy(request.header.token, token, TOKEN_SIZE);
    
    if (send_all(sock, (char*)&request, sizeof(request)) <= 0) {
        printf("[Auto] Send failed to %s\n", ip);
        close(sock);
        return 0;
    }
    
    // Nhận response
    SensorDataResponseMessage response;
    if (recv_all(sock, (char*)&response, sizeof(response)) <= 0) {
        printf("[Auto] Recv failed from %s\n", ip);
        close(sock);
        return 0;
    }
    
    *n = response.nitrat;
    *p = response.phosphat;
    *k = response.kali;
    
    close(sock);
    printf("[Auto] Got data from %s: N=%.2f P=%.2f K=%.2f\n", ip, *n, *p, *k);
    return 1;
}

// Auto thread - chạy mỗi T phút
static void* auto_fertilizer_thread(void* arg) {
    (void)arg;  // Unused parameter
    printf("[Auto] Thread started, interval=%u minutes\n", check_interval_minutes);
    
    while (1) {
        pthread_mutex_lock(&auto_mutex);
        int running = auto_running;
        pthread_mutex_unlock(&auto_mutex);
        
        if (!running) {
            printf("[Auto] Thread stopping...\n");
            break;
        }
        
        // Sleep 1 phút rồi check lại
        sleep(60);
        
        time_t now = time(NULL);
        time_t elapsed_minutes = (now - last_check_time) / 60;
        
        if (elapsed_minutes < check_interval_minutes) {
            continue;  // Chưa đủ thời gian
        }
        
        printf("\n[Auto] Starting check cycle at %s", ctime(&now));
        
        // Thu thập dữ liệu từ tất cả sensors
        float sum_n = 0.0, sum_p = 0.0, sum_k = 0.0;
        int valid_count = 0;
        
        pthread_mutex_lock(&auto_mutex);
        for (int i = 0; i < sensor_count; i++) {
            float n, p, k;
            if (get_sensor_data_internal(sensor_list[i].ip, sensor_list[i].token, &n, &p, &k)) {
                sum_n += n;
                sum_p += p;
                sum_k += k;
                valid_count++;
            }
        }
        pthread_mutex_unlock(&auto_mutex);
        
        if (valid_count == 0) {
            printf("[Auto] No valid sensor data, skipping cycle\n");
            last_check_time = now;
            continue;
        }
        
        // Tính trung bình
        float avg_n = sum_n / valid_count;
        float avg_p = sum_p / valid_count;
        float avg_k = sum_k / valid_count;
        
        printf("[Auto] Average NPK from %d sensors: N=%.2f P=%.2f K=%.2f\n", 
               valid_count, avg_n, avg_p, avg_k);
        
        // Lưu lại kết quả
        pthread_mutex_lock(&auto_mutex);
        last_check_time = now;
        last_avg_nitrat = avg_n;
        last_avg_phosphat = avg_p;
        last_avg_kali = avg_k;
        pthread_mutex_unlock(&auto_mutex);
        
        // Lấy ngưỡng
        float n_min, p_min, k_min, c, v;
        get_fertilizer_config(&n_min, &p_min, &k_min, &c, &v);
        
        // Kiểm tra và bón phân nếu cần
        if (avg_n < n_min || avg_p < p_min || avg_k < k_min) {
            printf("[Auto] Below threshold! N_min=%.1f P_min=%.1f K_min=%.1f\n", 
                   n_min, p_min, k_min);
            printf("[Auto] Activating fertilizer...\n");
            
            // Giả lập bón phân (trong thực tế sẽ gọi actuator)
            sleep(3);
            
            pthread_mutex_lock(&auto_mutex);
            last_fertilized = 1;
            pthread_mutex_unlock(&auto_mutex);
            
            printf("[Auto] Fertilization complete!\n");
        } else {
            printf("[Auto] All values OK, no fertilization needed\n");
            
            pthread_mutex_lock(&auto_mutex);
            last_fertilized = 0;
            pthread_mutex_unlock(&auto_mutex);
        }
        
        printf("[Auto] Next check in %u minutes\n\n", check_interval_minutes);
    }
    
    printf("[Auto] Thread exited\n");
    return NULL;
}

int start_auto_mode(SensorInfo *sensors, uint8_t count, uint32_t interval_minutes) {
    if (count == 0 || count > MAX_AUTO_SENSORS) {
        printf("[Auto] Invalid sensor count: %d\n", count);
        return 0;
    }
    
    pthread_mutex_lock(&auto_mutex);
    
    if (auto_running) {
        printf("[Auto] Already running! (current: %d sensors, interval=%u min)\n", 
               sensor_count, check_interval_minutes);
        pthread_mutex_unlock(&auto_mutex);
        return 0;  // Return 0 = already running
    }
    
    // Lưu danh sách sensors
    sensor_count = count;
    memcpy(sensor_list, sensors, sizeof(SensorInfo) * count);
    check_interval_minutes = interval_minutes;
    
    // Reset state
    last_check_time = time(NULL) - (interval_minutes * 60);  // Chạy ngay lần đầu
    last_avg_nitrat = 0.0;
    last_avg_phosphat = 0.0;
    last_avg_kali = 0.0;
    last_fertilized = 0;
    
    auto_running = 1;
    pthread_mutex_unlock(&auto_mutex);
    
    // Tạo thread
    if (pthread_create(&auto_thread, NULL, auto_fertilizer_thread, NULL) != 0) {
        printf("[Auto] Failed to create thread\n");
        auto_running = 0;
        return 0;
    }
    
    pthread_detach(auto_thread);
    
    printf("[Auto] Started with %d sensors, interval=%u minutes\n", count, interval_minutes);
    for (int i = 0; i < count; i++) {
        printf("[Auto]   Sensor %d: %s\n", i+1, sensors[i].ip);
    }
    
    return 1;
}

void stop_auto_mode() {
    pthread_mutex_lock(&auto_mutex);
    if (!auto_running) {
        printf("[Auto] Not running\n");
        pthread_mutex_unlock(&auto_mutex);
        return;
    }
    
    auto_running = 0;
    pthread_mutex_unlock(&auto_mutex);
    
    printf("[Auto] Stopping auto mode...\n");
    sleep(2);  // Đợi thread thoát
    printf("[Auto] Stopped\n");
}

void get_auto_status(AutoFertilizerStatusMessage *status) {
    pthread_mutex_lock(&auto_mutex);
    
    memset(status, 0, sizeof(AutoFertilizerStatusMessage));
    status->header.type = MSG_AUTO_FERTILIZER_STATUS;
    status->header.length = sizeof(AutoFertilizerStatusMessage) - sizeof(MessageHeader);
    
    status->is_running = auto_running;
    status->sensor_count = sensor_count;
    status->interval_minutes = check_interval_minutes;
    status->last_check_time = (uint32_t)last_check_time;
    status->next_check_time = (uint32_t)(last_check_time + check_interval_minutes * 60);
    status->avg_nitrat = last_avg_nitrat;
    status->avg_phosphat = last_avg_phosphat;
    status->avg_kali = last_avg_kali;
    status->last_action = last_fertilized;
    
    pthread_mutex_unlock(&auto_mutex);
}
