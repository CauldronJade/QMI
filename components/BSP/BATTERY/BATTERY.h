#ifndef BATTERY_H
#define BATTERY_H

#include <stdbool.h>
#include "esp_err.h"
#include "hal/adc_types.h"
#include "driver/gpio.h"

/** * 硬件连接说明:
 * - ADC: GPIO1 (ADC1_CH1)
 * - CHRG: GPIO12
 * - 分压: 1:1 (100k/100k 或 10k/10k)
 */

#define BAT_ADC_UNIT            ADC_UNIT_1
#define BAT_ADC_CHAN            ADC_CHANNEL_1    // GPIO1 对应 ADC1_CH1
#define BAT_CHRG_GPIO           GPIO_NUM_12      // 充电状态引脚

#define BAT_DIVIDER_RATIO       2.0f             // 电压还原倍数
#define BAT_VOLT_MAX            4.2f             // 锂电池满电电压
#define BAT_VOLT_MIN            3.3f             // 锂电池保护电压

/**
 * @brief 初始化电池采样的 ADC 及充电检测 GPIO
 */
esp_err_t battery_init(void);

/**
 * @brief 获取当前电池电压 (V)
 */
float battery_get_voltage(void);

/**
 * @brief 获取电池电量百分比 (0-100)
 */
int battery_get_percentage(void);

/**
 * @brief 检查是否正在充电 (低电平有效)
 */
bool battery_is_charging(void);

#endif