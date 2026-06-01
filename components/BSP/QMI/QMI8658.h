#ifndef QMI8658_H
#define QMI8658_H

#include <stdint.h>
#include "esp_err.h"
#include "driver/i2c_master.h"

// 引脚与地址定义
#define QMI8658_I2C_ADDR         0x6A
#define QMI8658_PIN_SCL          4
#define QMI8658_PIN_SDA          3

// 核心寄存器
#define QMI8658_REG_WHO_AM_I     0x00
#define QMI8658_REG_CTRL1        0x02
#define QMI8658_REG_CTRL2        0x03  // 加速度控制
#define QMI8658_REG_CTRL3        0x04  // 陀螺仪控制
#define QMI8658_REG_CTRL7        0x08  // 使能控制
#define QMI8658_REG_RESET        0x60
#define QMI8658_REG_DATA_START   0x35  // 数据起始地址

// 原始数据结构体
typedef struct {
    int16_t ax, ay, az;
    int16_t gx, gy, gz;
} qmi8658_raw_data_t;

/**
 * @brief 初始化 QMI8658 
 */
esp_err_t qmi8658_init(void);

/**
 * @brief 读取 6 轴原始整数数据
 */
esp_err_t qmi8658_read_raw(qmi8658_raw_data_t *data);

#endif