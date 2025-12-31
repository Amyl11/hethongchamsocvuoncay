#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <unistd.h>
#include "../../include/fertilizer_handler.h"
#include "../../include/protocol.h"
#include "../../include/stream_processing.h"
#include "../../include/auth_helper.h"
#include "../../include/auto_fertilizer.h"

// Cấu hình bón phân
static float Nmin = 15.0, Pmin = 10.0, Kmin = 20.0;
static float C = 100.0;  // Nồng độ dung dịch
static float V = 10.0;   // Thể tích bơm mỗi lần

// Token xác thực
static char device_token[TOKEN_SIZE] = {0};
static int authenticated = 0;

// Mutex
static pthread_mutex_t config_mutex;
static pthread_mutex_t token_mutex;
static int mutex_initialized = 0;

void init_fertilizer_mutex() {
    if (!mutex_initialized) {
        pthread_mutex_init(&config_mutex, NULL);
        pthread_mutex_init(&token_mutex, NULL);
        mutex_initialized = 1;
        printf("[Mutex] Fertilizer mutex initialized\n");
    }
}

void update_fertilizer_config(float n_min, float p_min, float k_min, float c, float v) {
    pthread_mutex_lock(&config_mutex);
    Nmin = n_min;
    Pmin = p_min;
    Kmin = k_min;
    C = c;
    V = v;
    pthread_mutex_unlock(&config_mutex);
    printf("[Config] Nmin=%.1f Pmin=%.1f Kmin=%.1f C=%.1f V=%.1f\n", n_min, p_min, k_min, c, v);
}

void get_fertilizer_config(float *n_min, float *p_min, float *k_min, float *c, float *v) {
    pthread_mutex_lock(&config_mutex);
    *n_min = Nmin;
    *p_min = Pmin;
    *k_min = Kmin;
    *c = C;
    *v = V;
    pthread_mutex_unlock(&config_mutex);
}

void handle_fertilizer_request(int client_sock, const char *fert_id) {
    MessageHeader header;
    
    // Nhận header
    if (recv_all(client_sock, (char*)&header, sizeof(header)) <= 0) {
        close(client_sock);
        return;
    }
    
    printf("[Request] Type=%d Length=%u\n", header.type, header.length);
    
    if (header.type == MSG_IDENTIFY_REQUEST) {
        // Gửi thông tin thiết bị
        IdentifyResponseMessage response;
        memset(&response, 0, sizeof(response));
        response.header.type = MSG_IDENTIFY_RESPONSE;
        response.header.length = sizeof(IdentifyResponseMessage) - sizeof(MessageHeader);
        response.device_type = DEVICE_FERTILIZER;
        strncpy(response.device_id, fert_id, MAX_SENSOR_ID);
        
        send_all(client_sock, (char*)&response, sizeof(response));
        printf("[Identify] Gui thong tin: %s\n", fert_id);
        
    } else if (header.type == MSG_AUTH_REQUEST) {
        AuthRequestMessage auth_req;
        if (recv_all(client_sock, (char*)&auth_req + sizeof(MessageHeader),
                    sizeof(auth_req) - sizeof(MessageHeader)) > 0) {
            
            pthread_mutex_lock(&token_mutex);
            generate_token(auth_req.password, auth_req.app_id, device_token);
            authenticated = 1;
            
            AuthResponseMessage auth_resp;
            memset(&auth_resp, 0, sizeof(auth_resp));
            auth_resp.header.type = MSG_AUTH_RESPONSE;
            auth_resp.header.length = sizeof(AuthResponseMessage) - sizeof(MessageHeader);
            strncpy(auth_resp.token, device_token, TOKEN_SIZE);
            auth_resp.success = 1;
            pthread_mutex_unlock(&token_mutex);
            
            send_all(client_sock, (char*)&auth_resp, sizeof(auth_resp));
            printf("[Auth] Token created for app: %s\n", auth_req.app_id);
        }
        
    } else if (header.type == MSG_GET_FERTILIZER_CONFIG) {
        // Controller gửi token nhưng không kiểm tra
        printf("[Request] Get config\n");
        
        // Trả cấu hình hiện tại
        float n_min, p_min, k_min, c, v;
        get_fertilizer_config(&n_min, &p_min, &k_min, &c, &v);
        
        FertilizerConfigResponseMessage response;
        memset(&response, 0, sizeof(response));
        response.header.type = MSG_FERTILIZER_CONFIG_RESPONSE;
        response.header.length = sizeof(FertilizerConfigResponseMessage) - sizeof(MessageHeader);
        set_token(&response.header, device_token);
        response.nmin = n_min;
        response.pmin = p_min;
        response.kmin = k_min;
        response.concentration = c;
        response.volume = v;
        
        send_all(client_sock, (char*)&response, sizeof(response));
        printf("[Config] Sent: Nmin=%.1f Pmin=%.1f Kmin=%.1f\n", n_min, p_min, k_min);
        
    } else if (header.type == MSG_SET_FERTILIZER_CONFIG) {
        // Controller gửi token nhưng không kiểm tra
        printf("[Request] Set config\n");
        
        // Nhận cấu hình mới
        SetFertilizerConfigMessage config;
        if (recv_all(client_sock, (char*)&config + sizeof(MessageHeader),
                    sizeof(config) - sizeof(MessageHeader)) > 0) {
            
            update_fertilizer_config(config.nmin, config.pmin, config.kmin, 
                                    config.concentration, config.volume);
            
            // Gửi response với cấu hình mới
            FertilizerConfigResponseMessage response;
            memset(&response, 0, sizeof(response));
            response.header.type = MSG_FERTILIZER_CONFIG_RESPONSE;
            response.header.length = sizeof(FertilizerConfigResponseMessage) - sizeof(MessageHeader);
            set_token(&response.header, device_token);
            response.nmin = config.nmin;
            response.pmin = config.pmin;
            response.kmin = config.kmin;
            response.concentration = config.concentration;
            response.volume = config.volume;
            
            send_all(client_sock, (char*)&response, sizeof(response));
            printf("[Config] Updated: Nmin=%.1f Pmin=%.1f Kmin=%.1f C=%.1f V=%.1f\n",
                   config.nmin, config.pmin, config.kmin, config.concentration, config.volume);
        }
        
    } else if (header.type == MSG_START_AUTO_FERTILIZER) {
        printf("[Request] Start auto fertilizer mode\n");
        
        // Nhận danh sách sensors
        StartAutoFertilizerMessage auto_msg;
        if (recv_all(client_sock, (char*)&auto_msg + sizeof(MessageHeader),
                    sizeof(auto_msg) - sizeof(MessageHeader)) > 0) {
            
            // Start auto mode
            if (start_auto_mode(auto_msg.sensors, auto_msg.sensor_count, auto_msg.interval_minutes)) {
                printf("[Auto] Started with %d sensors, interval=%u minutes\n", 
                       auto_msg.sensor_count, auto_msg.interval_minutes);
                
                // Gửi status
                AutoFertilizerStatusMessage status;
                get_auto_status(&status);
                set_token(&status.header, device_token);
                send_all(client_sock, (char*)&status, sizeof(status));
            } else {
                printf("[Auto] Failed to start\n");
            }
        }
        
    } else if (header.type == MSG_STOP_AUTO_FERTILIZER) {
        printf("[Request] Stop auto fertilizer mode\n");
        
        stop_auto_mode();
        
        // Gửi status
        AutoFertilizerStatusMessage status;
        get_auto_status(&status);
        set_token(&status.header, device_token);
        send_all(client_sock, (char*)&status, sizeof(status));
        
    } else if (header.type == MSG_AUTO_FERTILIZER_STATUS) {
        printf("[Request] Get auto fertilizer status\n");
        
        // Gửi status
        AutoFertilizerStatusMessage status;
        get_auto_status(&status);
        set_token(&status.header, device_token);
        send_all(client_sock, (char*)&status, sizeof(status));
    }
    
    close(client_sock);
}
