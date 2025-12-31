#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include "../../include/network_scanner.h"
#include "../../include/data_collector.h"
#include "../../include/protocol.h"

#define PASSWORD "mypassword123"

void print_menu() {
    printf("\n=== MENU ===\n");
    printf("1. Quet mang\n");
    printf("2. Xac thuc voi tat ca thiet bi\n");
    printf("3. Lay du lieu tu sensor\n");
    printf("4. Cau hinh fertilizer\n");
    printf("5. Bat dau bon phan tu dong (tu nhieu sensors)\n");
    printf("6. Dung bon phan tu dong\n");
    printf("7. Xem trang thai bon phan tu dong\n");
    printf("0. Thoat\n");
    printf("Chon: ");
}

int main(int argc, char *argv[]) {
    char controller_id[MAX_APP_ID];
    
    // Đọc controller ID từ command line
    if (argc < 2) {
        printf("Usage: %s <CONTROLLER_ID>\n", argv[0]);
        printf("Example: %s CONTROLLER_001\n", argv[0]);
        return 1;
    }
    
    strncpy(controller_id, argv[1], MAX_APP_ID - 1);
    controller_id[MAX_APP_ID - 1] = '\0';
    
    DiscoveredDevice devices[MAX_DEVICES];
    int device_count = 0;
    int choice;
    
    printf("=== CONTROLLER APPLICATION ===\n");
    printf("Controller ID: %s\n", controller_id);
    
    while (1) {
        print_menu();
        
        if (scanf("%d", &choice) != 1) {
            while (getchar() != '\n');  // Clear input
            continue;
        }
        
        switch (choice) {
            case 1:
                printf("\n[Scanning Network...]\n");
                device_count = scan_network(devices, MAX_DEVICES);
                
                printf("\n=== DANH SACH THIET BI ===\n");
                for (int i = 0; i < device_count; i++) {
                    const char *type_name = "UNKNOWN";
                    if (devices[i].device_type == DEVICE_SENSOR)
                        type_name = "SENSOR";
                    else if (devices[i].device_type == DEVICE_FERTILIZER)
                        type_name = "FERTILIZER";
                    
                    printf("%d. %s - %s [%s] %s\n",
                           i + 1,
                           type_name,
                           devices[i].device_id,
                           devices[i].ip_address,
                           devices[i].authenticated ? "(Authenticated)" : "(Not Authenticated)");
                }
                break;
                
            case 2:
                if (device_count == 0) {
                    printf("[Error] Chua co thiet bi nao. Hay quet mang truoc!\n");
                    break;
                }
                
                printf("\n[Authenticating...]\n");
                for (int i = 0; i < device_count; i++) {
                    printf("Authenticating %s... ", devices[i].ip_address);
                    
                    if (authenticate_device(devices[i].ip_address, PASSWORD, controller_id, devices[i].token)) {
                        devices[i].authenticated = 1;
                        printf("OK (Token: %.16s)\n", devices[i].token);
                    } else {
                        printf("FAILED\n");
                    }
                }
                break;
                
            case 3:
                if (device_count == 0) {
                    printf("[Error] Chua co thiet bi nao.\n");
                    break;
                }
                
                printf("\n=== LAY DU LIEU SENSOR ===\n");
                for (int i = 0; i < device_count; i++) {
                    if (devices[i].device_type != DEVICE_SENSOR)
                        continue;
                    
                    if (!devices[i].authenticated) {
                        printf("%s: Not authenticated - Skipped\n", devices[i].device_id);
                        continue;
                    }
                    
                    float nitrat, phosphat, kali, humidity;
                    // Sử dụng token đã lưu, không authenticate lại
                    if (get_sensor_data(devices[i].ip_address, devices[i].token, &nitrat, &phosphat, &kali, &humidity)) {
                        printf("%s: N=%.1f P=%.1f K=%.1f H=%.1f%%\n",
                               devices[i].device_id, nitrat, phosphat, kali, humidity);
                    } else {
                        printf("%s: Failed to get data\n", devices[i].device_id);
                    }
                }
                break;
                
            case 4: {
                if (device_count == 0) {
                    printf("[Error] Chua co thiet bi nao.\n");
                    break;
                }
                
                // Tìm fertilizer
                int fert_idx = -1;
                for (int i = 0; i < device_count; i++) {
                    if (devices[i].device_type == DEVICE_FERTILIZER && devices[i].authenticated) {
                        fert_idx = i;
                        break;
                    }
                }
                
                if (fert_idx == -1) {
                    printf("[Error] Khong tim thay fertilizer da xac thuc.\n");
                    break;
                }
                
                float n_min, p_min, k_min, c, v;
                printf("Nhap Nmin (mg): ");
                scanf("%f", &n_min);
                printf("Nhap Pmin (mg): ");
                scanf("%f", &p_min);
                printf("Nhap Kmin (mg): ");
                scanf("%f", &k_min);
                printf("Nhap nong do C (mg/mL): ");
                scanf("%f", &c);
                printf("Nhap the tich V (mL): ");
                scanf("%f", &v);
                
                // Sử dụng token đã lưu
                if (configure_fertilizer(devices[fert_idx].ip_address, devices[fert_idx].token, n_min, p_min, k_min, c, v)) {
                    printf("[Success] Da cau hinh fertilizer\n");
                } else {
                    printf("[Error] Khong the cau hinh\n");
                }
                break;
            }
                
            case 5: {
                if (device_count == 0) {
                    printf("[Error] Chua co thiet bi nao.\n");
                    break;
                }
                
                // Đếm số sensors đã authenticated
                int sensor_count = 0;
                for (int i = 0; i < device_count; i++) {
                    if (devices[i].device_type == DEVICE_SENSOR && devices[i].authenticated) {
                        sensor_count++;
                    }
                }
                
                if (sensor_count == 0) {
                    printf("[Error] Khong co sensor nao da xac thuc.\n");
                    break;
                }
                
                // Tìm fertilizer
                int fert_idx = -1;
                for (int i = 0; i < device_count; i++) {
                    if (devices[i].device_type == DEVICE_FERTILIZER && devices[i].authenticated) {
                        fert_idx = i;
                        break;
                    }
                }
                
                if (fert_idx == -1) {
                    printf("[Error] Khong tim thay fertilizer da xac thuc.\n");
                    break;
                }
                
                // Tạo danh sách sensors
                SensorInfo sensor_list[MAX_AUTO_SENSORS];
                int list_idx = 0;
                
                printf("\n=== DANH SACH SENSORS ===\n");
                for (int i = 0; i < device_count && list_idx < MAX_AUTO_SENSORS; i++) {
                    if (devices[i].device_type == DEVICE_SENSOR && devices[i].authenticated) {
                        strncpy(sensor_list[list_idx].ip, devices[i].ip_address, 16);
                        memcpy(sensor_list[list_idx].token, devices[i].token, TOKEN_SIZE);
                        printf("%d. %s (%s)\n", list_idx + 1, devices[i].device_id, devices[i].ip_address);
                        list_idx++;
                    }
                }
                
                uint32_t interval;
                printf("\nNhap chu ky kiem tra (phut): ");
                scanf("%u", &interval);
                
                if (interval < 1) {
                    printf("[Error] Chu ky phai >= 1 phut\n");
                    break;
                }
                
                // Gửi lệnh START AUTO đến fertilizer
                printf("\n[Starting auto mode...]\n");
                AutoFertilizerStatusMessage status;
                int result = start_auto_fertilizer(devices[fert_idx].ip_address, devices[fert_idx].token, 
                                                   sensor_list, list_idx, interval, &status);
                
                if (result == 1) {
                    printf("[Success] Da bat dau bon phan tu dong voi %d sensors, chu ky %u phut\n", 
                           list_idx, interval);
                } else if (result == 2) {
                    printf("[Warning] Che do tu dong da duoc bat truoc do!\n");
                    printf("          Dang chay voi %d sensors, chu ky %u phut\n",
                           status.sensor_count, status.interval_minutes);
                    printf("          (Dung menu option 7 de dung truoc khi bat lai)\n");
                } else {
                    printf("[Error] Khong the bat dau auto mode\n");
                }
                break;
            }
                
            case 6: {
                if (device_count == 0) {
                    printf("[Error] Chua co thiet bi nao.\n");
                    break;
                }
                
                // Tìm fertilizer
                int fert_idx = -1;
                for (int i = 0; i < device_count; i++) {
                    if (devices[i].device_type == DEVICE_FERTILIZER && devices[i].authenticated) {
                        fert_idx = i;
                        break;
                    }
                }
                
                if (fert_idx == -1) {
                    printf("[Error] Khong tim thay fertilizer.\n");
                    break;
                }
                
                printf("\n[Stopping auto mode...]\n");
                if (stop_auto_fertilizer(devices[fert_idx].ip_address, devices[fert_idx].token)) {
                    printf("[Success] Da dung bon phan tu dong\n");
                } else {
                    printf("[Error] Khong the dung auto mode\n");
                }
                break;
            }
                
            case 7: {
                if (device_count == 0) {
                    printf("[Error] Chua co thiet bi nao.\n");
                    break;
                }
                
                // Tìm fertilizer
                int fert_idx = -1;
                for (int i = 0; i < device_count; i++) {
                    if (devices[i].device_type == DEVICE_FERTILIZER && devices[i].authenticated) {
                        fert_idx = i;
                        break;
                    }
                }
                
                if (fert_idx == -1) {
                    printf("[Error] Khong tim thay fertilizer.\n");
                    break;
                }
                
                printf("\n[Getting auto status...]\n");
                AutoFertilizerStatusMessage status;
                if (get_auto_fertilizer_status(devices[fert_idx].ip_address, devices[fert_idx].token, &status)) {
                    printf("=== TRANG THAI BON PHAN TU DONG ===\n");
                    printf("Trang thai: %s\n", status.is_running ? "DANG CHAY" : "DUNG");
                    printf("So sensors: %d\n", status.sensor_count);
                    printf("Chu ky: %u phut\n", status.interval_minutes);
                    
                    if (status.is_running) {
                        // Kiểm tra timestamp hợp lệ trước khi sử dụng localtime_r (thread-safe)
                        if (status.last_check_time > 0) {
                            time_t last = (time_t)status.last_check_time;
                            struct tm tm_last;
                            char last_str[64];
                            localtime_r(&last, &tm_last);
                            strftime(last_str, sizeof(last_str), "%Y-%m-%d %H:%M:%S", &tm_last);
                            printf("Lan check cuoi: %s\n", last_str);
                        } else {
                            printf("Lan check cuoi: Chua co\n");
                        }
                        
                        if (status.next_check_time > 0) {
                            time_t next = (time_t)status.next_check_time;
                            struct tm tm_next;
                            char next_str[64];
                            localtime_r(&next, &tm_next);
                            strftime(next_str, sizeof(next_str), "%Y-%m-%d %H:%M:%S", &tm_next);
                            printf("Lan check tiep: %s\n", next_str);
                        }
                        
                        printf("NPK trung binh lan cuoi:\n");
                        printf("  N = %.2f mg/L\n", status.avg_nitrat);
                        printf("  P = %.2f mg/L\n", status.avg_phosphat);
                        printf("  K = %.2f mg/L\n", status.avg_kali);
                        printf("Hanh dong: %s\n", status.last_action ? "DA BON PHAN" : "KHONG BON");
                    }
                } else {
                    printf("[Error] Khong the lay trang thai\n");
                }
                break;
            }
                
            case 0:
                printf("Thoat chuong trinh.\n");
                return 0;
                
            default:
                printf("Lua chon khong hop le!\n");
        }
    }
    
    return 0;
}
