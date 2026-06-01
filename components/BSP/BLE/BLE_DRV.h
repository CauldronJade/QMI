#ifndef BLE_DRV_H
#define BLE_DRV_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#define BLE_DEV_NAME_MAX_LEN    31
#define DEFAULT_BLE_DEV_NAME    "LegMotion-IMU"

/**
 * @brief 初始化 BLE 并从 NVS 读取设备名称
 */
esp_err_t ble_drv_init(void);

/**
 * @brief 发送数据通知
 */
esp_err_t ble_drv_notify_data(const char *data, size_t len);

/**
 * @brief 检查订阅状态
 */
bool ble_drv_is_subscribed(void);

#endif