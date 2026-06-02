#include <stdio.h>
#include <math.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "QMI8658.h"
#include "BATTERY.h"
#include "ble_drv.h"
#include <inttypes.h> // 必须包含这个头文件

static const char *TAG = "MAIN";

void ble_imu_report_task(void *pvParameters) {
    qmi8658_raw_data_t raw;
    char buf[160]; 
    int64_t start_us = esp_timer_get_time();

    while (1) {
        if (qmi8658_read_raw(&raw) == ESP_OK) {
            float ax = (float)raw.ax / 4096.0f, ay = (float)raw.ay / 4096.0f, az = (float)raw.az / 4096.0f;
            float gx = (float)raw.gx / 16.0f, gy = (float)raw.gy / 16.0f, gz = (float)raw.gz / 16.0f;
            
            float roll = atan2f(ay, az) * 180.0f / M_PI;
            float pitch = atan2f(-ax, sqrtf(ay * ay + az * az)) * 180.0f / M_PI;
            uint32_t ms = (uint32_t)((esp_timer_get_time() - start_us) / 1000);

            // 使用 PRIu32 宏来安全地打印 uint32_t 类型
            int len = snprintf(buf, sizeof(buf), 
                               "Time:%" PRIu32 "ms | Acc:%.2f,%.2f,%.2f | Gyro:%.1f,%.1f,%.1f | Pitch:%.1f Roll:%.1f\n", 
                               ms, ax, ay, az, gx, gy, gz, pitch, roll);

            if (ble_drv_is_subscribed()) {
                ble_drv_notify_data(buf, len);
            }
            
            // 串口同步打印，方便你在电脑上观察
            ESP_LOGI("IMU_DATA", "%s", buf);
        }
        
        // 延时 1000 毫秒 (1秒)
        vTaskDelay(pdMS_TO_TICKS(1500)); 
    }
}

void app_main(void) {
    // 1. NVS 必须第一个初始化
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // 2. 硬件初始化
    ESP_ERROR_CHECK(qmi8658_init());
    ESP_ERROR_CHECK(battery_init());

    // 3. 蓝牙驱动初始化
    ESP_ERROR_CHECK(ble_drv_init());

    ESP_LOGI(TAG, "系统完全启动，等待蓝牙连接...");//

    xTaskCreate(ble_imu_report_task, "imu_task", 4096, NULL, 5, NULL);
}