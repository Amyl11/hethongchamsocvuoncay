#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include "../../include/network_scanner.h"
#include "../../include/protocol.h"
#include "../../include/stream_processing.h"

#define PORT 8888
#define TIMEOUT_SEC 1
#define MAX_PARALLEL_SCANS 50  // Số socket kết nối đồng thời

// Lấy thông tin network interface (IP + subnet mask)
int get_local_network_info(char *local_ip, char *subnet_mask) {
    struct ifaddrs *ifaddr, *ifa;
    int found = 0;
    
    if (getifaddrs(&ifaddr) == -1) {
        perror("getifaddrs");
        return 0;
    }
    
    // Duyệt qua các interface
    for (ifa = ifaddr; ifa != NULL; ifa = ifa->ifa_next) {
        if (ifa->ifa_addr == NULL)
            continue;
        
        // Chỉ lấy IPv4, không phải loopback
        if (ifa->ifa_addr->sa_family == AF_INET &&
            !(ifa->ifa_flags & IFF_LOOPBACK)) {
            
            struct sockaddr_in *addr = (struct sockaddr_in *)ifa->ifa_addr;
            struct sockaddr_in *mask = (struct sockaddr_in *)ifa->ifa_netmask;
            
            strncpy(local_ip, inet_ntoa(addr->sin_addr), 16);
            strncpy(subnet_mask, inet_ntoa(mask->sin_addr), 16);
            
            printf("[Network] Interface: %s\n", ifa->ifa_name);
            printf("[Network] IP: %s\n", local_ip);
            printf("[Network] Subnet Mask: %s\n", subnet_mask);
            
            found = 1;
            break;
        }
    }
    
    freeifaddrs(ifaddr);
    return found;
}

// Tính network address và broadcast
void calculate_network_range(const char *ip, const char *mask, unsigned int *network, unsigned int *broadcast) {
    unsigned int ip_addr = inet_addr(ip);
    unsigned int subnet = inet_addr(mask);
    
    *network = ip_addr & subnet;
    *broadcast = *network | (~subnet);
}

// Kết nối và nhận dạng thiết bị
int identify_device(const char *ip, int *device_type, char *device_id) {
    int sock;
    struct sockaddr_in server_addr;
    struct timeval timeout;
    
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
        return 0;
    
    // Timeout 1 giây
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
    
    // Gửi IDENTIFY_REQUEST
    MessageHeader identify_req;
    memset(&identify_req, 0, sizeof(identify_req));
    identify_req.type = MSG_IDENTIFY_REQUEST;
    identify_req.length = 0;
    
    if (send_all(sock, (char*)&identify_req, sizeof(identify_req)) <= 0) {
        close(sock);
        return 0;
    }
    
    // Nhận IDENTIFY_RESPONSE
    IdentifyResponseMessage response;
    if (recv_all(sock, (char*)&response, sizeof(response)) <= 0) {
        close(sock);
        return 0;
    }
    
    *device_type = response.device_type;
    strncpy(device_id, response.device_id, MAX_SENSOR_ID);
    
    close(sock);
    return 1;
}

int scan_network(DiscoveredDevice *devices, int max_devices) {
    char local_ip[16], subnet_mask[16];
    int device_count = 0;
    
    // Lấy thông tin mạng local
    if (!get_local_network_info(local_ip, subnet_mask)) {
        printf("[Error] Khong the lay thong tin network\n");
        return 0;
    }
    
    // Tính network range
    unsigned int network, broadcast;
    calculate_network_range(local_ip, subnet_mask, &network, &broadcast);
    
    unsigned int start_ip = ntohl(network) + 1;
    unsigned int end_ip = ntohl(broadcast);
    
    printf("[Scan] Scanning from %s to ", inet_ntoa(*(struct in_addr*)&network));
    printf("%s\n", inet_ntoa(*(struct in_addr*)&broadcast));
    printf("[Scan] Total IPs: %u\n", end_ip - start_ip);
    printf("[Scan] Using non-blocking parallel scan (batch size: %d)\n\n", MAX_PARALLEL_SCANS);
    
    // Quét theo batch với non-blocking sockets
    typedef struct {
        int sock;
        unsigned int ip_value;
        char ip_str[16];
        int connecting;
    } ScanJob;
    
    ScanJob jobs[MAX_PARALLEL_SCANS];
    for (int i = 0; i < MAX_PARALLEL_SCANS; i++) {
        jobs[i].sock = -1;
        jobs[i].connecting = 0;
    }
    
    unsigned int current_ip = start_ip;
    int active_jobs = 0;
    int scanned = 0;
    int total = end_ip - start_ip;
    
    while (current_ip < end_ip || active_jobs > 0) {
        // Khởi tạo các job mới cho slot trống
        for (int i = 0; i < MAX_PARALLEL_SCANS && current_ip < end_ip; i++) {
            if (jobs[i].sock == -1) {
                jobs[i].ip_value = current_ip;
                struct in_addr addr;
                addr.s_addr = htonl(current_ip);
                strncpy(jobs[i].ip_str, inet_ntoa(addr), 16);
                
                // Tạo non-blocking socket
                jobs[i].sock = socket(AF_INET, SOCK_STREAM, 0);
                if (jobs[i].sock >= 0) {
                    // Set non-blocking
                    int flags = fcntl(jobs[i].sock, F_GETFL, 0);
                    fcntl(jobs[i].sock, F_SETFL, flags | O_NONBLOCK);
                    
                    // Bắt đầu connect
                    struct sockaddr_in server_addr;
                    memset(&server_addr, 0, sizeof(server_addr));
                    server_addr.sin_family = AF_INET;
                    server_addr.sin_addr.s_addr = htonl(current_ip);
                    server_addr.sin_port = htons(PORT);
                    
                    int ret = connect(jobs[i].sock, (struct sockaddr*)&server_addr, sizeof(server_addr));
                    if (ret < 0 && errno == EINPROGRESS) {
                        jobs[i].connecting = 1;
                        active_jobs++;
                    } else if (ret == 0) {
                        jobs[i].connecting = 1;
                        active_jobs++;
                    } else {
                        close(jobs[i].sock);
                        jobs[i].sock = -1;
                    }
                }
                current_ip++;
            }
        }
        
        // Dùng select để check các socket đã kết nối
        fd_set write_fds, error_fds;
        FD_ZERO(&write_fds);
        FD_ZERO(&error_fds);
        int max_fd = -1;
        
        for (int i = 0; i < MAX_PARALLEL_SCANS; i++) {
            if (jobs[i].sock >= 0 && jobs[i].connecting) {
                FD_SET(jobs[i].sock, &write_fds);
                FD_SET(jobs[i].sock, &error_fds);
                if (jobs[i].sock > max_fd) max_fd = jobs[i].sock;
            }
        }
        
        if (max_fd >= 0) {
            struct timeval tv = {0, 100000};  // 100ms timeout
            int ready = select(max_fd + 1, NULL, &write_fds, &error_fds, &tv);
            
            if (ready > 0) {
                for (int i = 0; i < MAX_PARALLEL_SCANS; i++) {
                    if (jobs[i].sock < 0 || !jobs[i].connecting) continue;
                    
                    int connected = 0;
                    if (FD_ISSET(jobs[i].sock, &write_fds)) {
                        // Check nếu connect thành công
                        int error = 0;
                        socklen_t len = sizeof(error);
                        if (getsockopt(jobs[i].sock, SOL_SOCKET, SO_ERROR, &error, &len) == 0 && error == 0) {
                            connected = 1;
                        }
                    }
                    
                    if (connected && device_count < max_devices) {
                        // Set lại blocking mode để giao tiếp
                        int flags = fcntl(jobs[i].sock, F_GETFL, 0);
                        fcntl(jobs[i].sock, F_SETFL, flags & ~O_NONBLOCK);
                        
                        // Gửi IDENTIFY_REQUEST
                        MessageHeader identify_req;
                        memset(&identify_req, 0, sizeof(identify_req));
                        identify_req.type = MSG_IDENTIFY_REQUEST;
                        identify_req.length = 0;
                        
                        struct timeval timeout = {1, 0};
                        setsockopt(jobs[i].sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
                        setsockopt(jobs[i].sock, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
                        
                        if (send_all(jobs[i].sock, (char*)&identify_req, sizeof(identify_req)) > 0) {
                            IdentifyResponseMessage response;
                            if (recv_all(jobs[i].sock, (char*)&response, sizeof(response)) > 0) {
                                strncpy(devices[device_count].ip_address, jobs[i].ip_str, 16);
                                devices[device_count].device_type = response.device_type;
                                strncpy(devices[device_count].device_id, response.device_id, MAX_SENSOR_ID);
                                devices[device_count].authenticated = 0;
                                
                                const char *type_name = "UNKNOWN";
                                if (response.device_type == DEVICE_SENSOR) type_name = "SENSOR";
                                else if (response.device_type == DEVICE_FERTILIZER) type_name = "FERTILIZER";
                                
                                printf("[%d/%d] %s -> FOUND %s [%s]\n", 
                                       ++scanned, total, jobs[i].ip_str, type_name, response.device_id);
                                device_count++;
                            }
                        }
                    } else {
                        scanned++;
                        if (scanned % 20 == 0) {
                            printf("[Progress] %d/%d IPs scanned...\n", scanned, total);
                        }
                    }
                    
                    // Đóng và reset job
                    close(jobs[i].sock);
                    jobs[i].sock = -1;
                    jobs[i].connecting = 0;
                    active_jobs--;
                }
            }
        }
    }
    
    printf("\n[Scan] Complete: %d devices found\n", device_count);
    return device_count;
}

int authenticate_device(const char *ip, const char *password, const char *app_id, char *token_out) {
    int sock;
    struct sockaddr_in server_addr;
    struct timeval timeout;
    
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
        return 0;
    
    timeout.tv_sec = 2;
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
    
    // Gửi AUTH_REQUEST
    AuthRequestMessage auth_req;
    memset(&auth_req, 0, sizeof(auth_req));
    auth_req.header.type = MSG_AUTH_REQUEST;
    auth_req.header.length = sizeof(AuthRequestMessage) - sizeof(MessageHeader);
    strncpy(auth_req.password, password, MAX_PASSWORD);
    strncpy(auth_req.app_id, app_id, MAX_APP_ID);
    
    if (send_all(sock, (char*)&auth_req, sizeof(auth_req)) <= 0) {
        close(sock);
        return 0;
    }
    
    // Nhận AUTH_RESPONSE
    AuthResponseMessage auth_resp;
    if (recv_all(sock, (char*)&auth_resp, sizeof(auth_resp)) <= 0) {
        close(sock);
        return 0;
    }
    
    if (auth_resp.success) {
        strncpy(token_out, auth_resp.token, TOKEN_SIZE);
        close(sock);
        return 1;
    }
    
    close(sock);
    return 0;
}
