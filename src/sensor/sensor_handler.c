#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <unistd.h>
#include "../../include/sensor_handler.h"
#include "../../include/protocol.h"
#include "../../include/stream_processing.h"
#include "../../include/auth_helper.h"

// Dữ liệu đo gần nhất (cached)
static float cached_nitrat = 0;
static float cached_phosphat = 0;
static float cached_kali = 0;
static float cached_humidity = 0;
static time_t last_measurement_time = 0;

// Token xác thực
static char device_token[TOKEN_SIZE] = {0};
static int authenticated = 0;

// Mutex bảo vệ shared data
static pthread_mutex_t data_mutex;
static pthread_mutex_t token_mutex;
static int mutex_initialized = 0;

void init_sensor_mutex() {
    if (!mutex_initialized) {
        pthread_mutex_init(&data_mutex, NULL);
        pthread_mutex_init(&token_mutex, NULL);
        mutex_initialized = 1;
        printf("[Mutex] Sensor mutex initialized\n");
    }
}

void generate_sensor_data(float *nitrat, float *phosphat, float *kali, float *hum) {
    *nitrat = 10.0 + (rand() % 20);      // 10-30 mg
    *phosphat = 5.0 + (rand() % 15);     // 5-20 mg
    *kali = 15.0 + (rand() % 25);        // 15-40 mg
    *hum = 50.0 + (rand() % 30);         // 50-80%
}

void update_cached_measurement() {
    pthread_mutex_lock(&data_mutex);
    generate_sensor_data(&cached_nitrat, &cached_phosphat, &cached_kali, &cached_humidity);
    last_measurement_time = time(NULL);
    printf("[Do] N=%.1f P=%.1f K=%.1f H=%.1f%%\n", 
           cached_nitrat, cached_phosphat, cached_kali, cached_humidity);
    pthread_mutex_unlock(&data_mutex);
}

void get_cached_measurement(float *nitrat, float *phosphat, float *kali, float *hum) {
    pthread_mutex_lock(&data_mutex);
    *nitrat = cached_nitrat;
    *phosphat = cached_phosphat;
    *kali = cached_kali;
    *hum = cached_humidity;
    pthread_mutex_unlock(&data_mutex);
}

void handle_client_request(int client_sock, const char *sensor_id) {
    MessageHeader header;
    
    // Nhận header
    if (recv_all(client_sock, (char*)&header, sizeof(header)) <= 0) {
        close(client_sock);
        return;
    }
    
    printf("[Request] Type=%d Length=%u\n", header.type, header.length);
    
    if (header.type == MSG_IDENTIFY_REQUEST) {
        // Trả lời thông tin thiết bị (không cần auth)
        IdentifyResponseMessage response;
        memset(&response, 0, sizeof(response));
        response.header.type = MSG_IDENTIFY_RESPONSE;
        response.header.length = sizeof(IdentifyResponseMessage) - sizeof(MessageHeader);
        response.device_type = DEVICE_SENSOR;
        strncpy(response.device_id, sensor_id, MAX_SENSOR_ID);
        
        send_all(client_sock, (char*)&response, sizeof(response));
        printf("[Identify] Gui thong tin: %s\n", sensor_id);
        
    } else if (header.type == MSG_AUTH_REQUEST) {
        // Xử lý auth request
        AuthRequestMessage auth_req;
        if (recv_all(client_sock, (char*)&auth_req + sizeof(MessageHeader),
                    sizeof(auth_req) - sizeof(MessageHeader)) > 0) {
            
            pthread_mutex_lock(&token_mutex);
            // Tạo token từ password + app_id
            generate_token(auth_req.password, auth_req.app_id, device_token);
            authenticated = 1;
            
            // Gửi token về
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
        
    } else if (header.type == MSG_GET_SENSOR_DATA) {
        // Controller gửi token nhưng không kiểm tra
        printf("[Request] Get sensor data\n");
        fflush(stdout);
        
        // Trả dữ liệu cached (đo gần nhất)
        printf("[Debug] Getting cached measurement...\n");
        fflush(stdout);
        
        float nitrat, phosphat, kali, hum;
        get_cached_measurement(&nitrat, &phosphat, &kali, &hum);  // Hàm này đã có lock
        printf("[Debug] Got data: N=%.1f P=%.1f K=%.1f H=%.1f%%\n", nitrat, phosphat, kali, hum);
        fflush(stdout);
        
        SensorDataResponseMessage response;
        memset(&response, 0, sizeof(response));
        response.header.type = MSG_SENSOR_DATA_RESPONSE;
        response.header.length = sizeof(SensorDataResponseMessage) - sizeof(MessageHeader);
        
        // Set token
        pthread_mutex_lock(&token_mutex);
        set_token(&response.header, device_token);
        pthread_mutex_unlock(&token_mutex);
        
        printf("[Debug] Prepared response header\n");
        fflush(stdout);
        
        strncpy(response.sensor_id, sensor_id, MAX_SENSOR_ID);
        response.nitrat = nitrat;
        response.phosphat = phosphat;
        response.kali = kali;
        response.humidity = hum;
        response.timestamp = last_measurement_time;
        
        printf("[Debug] Prepared response, size=%zu bytes\n", sizeof(response));
        printf("[Debug] Sending response...\n");
        fflush(stdout);
        
        int sent = send_all(client_sock, (char*)&response, sizeof(response));
        printf("[Debug] send_all returned: %d\n", sent);
        fflush(stdout);
        
        if (sent > 0) {
            printf("[Response] Sent data: N=%.1f P=%.1f K=%.1f H=%.1f%%\n",
                   response.nitrat, response.phosphat, response.kali, response.humidity);
        } else {
            printf("[Error] Failed to send response\n");
        }
        fflush(stdout);
    }
    
    close(client_sock);
}
