#include "BATTERY.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_log.h"

static const char *TAG = "BATTERY";

static adc_oneshot_unit_handle_t adc_handle;
static adc_cali_handle_t cali_handle = NULL;
static bool cali_enabled = false;

/**
 * @brief ADC 校准初始化 (适配 ESP32-C3 曲线拟合方案)
 */
static bool adc_calibration_init(adc_unit_t unit, adc_channel_t channel, adc_atten_t atten, adc_cali_handle_t *out_handle) {
    adc_cali_handle_t handle = NULL;
    esp_err_t ret = ESP_FAIL;
    bool calibrated = false;

    // ESP32-C3 必须使用曲线拟合配置
    adc_cali_curve_fitting_config_t cali_config = {
        .unit_id = unit,
        .chan = channel,
        .atten = atten,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };

    ret = adc_cali_create_scheme_curve_fitting(&cali_config, &handle);
    if (ret == ESP_OK) {
        calibrated = true;
    }

    *out_handle = handle;
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "ADC 曲线拟合校准生成成功");
    } else {
        ESP_LOGW(TAG, "校准初始化失败 (%s)，将使用未校准原始值", esp_err_to_name(ret));
    }

    return calibrated;
}

esp_err_t battery_init(void) {
    // 1. 创建 ADC 实例
    adc_oneshot_unit_init_cfg_t init_config = {
        .unit_id = BAT_ADC_UNIT,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config, &adc_handle));

    // 2. 配置通道 (12dB 衰减支持最高 ~3.1V 输入)
    adc_oneshot_chan_cfg_t config = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .atten = ADC_ATTEN_DB_12,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc_handle, BAT_ADC_CHAN, &config));

    // 3. 初始化曲线拟合校准
    cali_enabled = adc_calibration_init(BAT_ADC_UNIT, BAT_ADC_CHAN, ADC_ATTEN_DB_12, &cali_handle);

    // 4. 初始化充电检测 GPIO
    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_INPUT,
        .pin_bit_mask = (1ULL << BAT_CHRG_GPIO),
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&io_conf);

    ESP_LOGI(TAG, "电池驱动已就绪 (目标: ESP32-C3)");
    return ESP_OK;
}

float battery_get_voltage(void) {
    int adc_raw;
    int voltage_mv = 0;

    // 读取原始数据
    ESP_ERROR_CHECK(adc_oneshot_read(adc_handle, BAT_ADC_CHAN, &adc_raw));

    // 应用校准
    if (cali_enabled) {
        adc_cali_raw_to_voltage(cali_handle, adc_raw, &voltage_mv);
    } else {
        // 降级方案
        voltage_mv = (adc_raw * 3100) / 4095;
    }

    // 分压还原: mV -> V
    return (float)voltage_mv * BAT_DIVIDER_RATIO / 1000.0f;
}

int battery_get_percentage(void) {
    float voltage = battery_get_voltage();
    if (voltage >= BAT_VOLT_MAX) return 100;
    if (voltage <= BAT_VOLT_MIN) return 0;
    
    // 线性估算
    return (int)((voltage - BAT_VOLT_MIN) / (BAT_VOLT_MAX - BAT_VOLT_MIN) * 100.0f);
}

bool battery_is_charging(void) {
    // 充电时 TP4057 输出低电平
    return gpio_get_level(BAT_CHRG_GPIO) == 0;
}