#include "QMI8658.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "QMI8658_DRV";
static i2c_master_bus_handle_t bus_handle = NULL;
static i2c_master_dev_handle_t dev_handle = NULL;

// 寄存器单字节写入
static esp_err_t qmi8658_write_byte(uint8_t reg, uint8_t val) {
    uint8_t buffer[2] = {reg, val};
    return i2c_master_transmit(dev_handle, buffer, 2, -1);
}

// 寄存器批量读取
static esp_err_t qmi8658_read_bytes(uint8_t reg, uint8_t *data, size_t len) {
    return i2c_master_transmit_receive(dev_handle, &reg, 1, data, len, -1);
}

esp_err_t qmi8658_init(void) {
    // 1. I2C 总线初始化 
    i2c_master_bus_config_t bus_cfg = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = -1,
        .scl_io_num = QMI8658_PIN_SCL,
        .sda_io_num = QMI8658_PIN_SDA,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus_handle));

    i2c_device_config_t dev_cfg = {
        .device_address = QMI8658_I2C_ADDR,
        .scl_speed_hz = 400000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_handle, &dev_cfg, &dev_handle));

    // 2. 软件复位 
    qmi8658_write_byte(QMI8658_REG_RESET, 0xB0);
    vTaskDelay(pdMS_TO_TICKS(50));

    // 3. 校验 ID
    uint8_t id = 0;
    qmi8658_read_bytes(QMI8658_REG_WHO_AM_I, &id, 1);
    if (id != 0x05) {
        ESP_LOGE(TAG, "芯片识别失败，ID: 0x%02X", id);
        return ESP_FAIL;
    }

    // 4. 关键配置 
    // CTRL1: 0x40 -> 必须开启地址自动递增，否则批量读取数据会报错
    qmi8658_write_byte(QMI8658_REG_CTRL1, 0x40);

    // CTRL2: 加速度计设置为 +/- 8g, 500Hz ODR
    qmi8658_write_byte(QMI8658_REG_CTRL2, 0x1E);

    // CTRL3: 陀螺仪设置为 +/- 2048 dps, 500Hz ODR 
    qmi8658_write_byte(QMI8658_REG_CTRL3, 0x74);

    // CTRL7: 使能加速度计和陀螺仪
    qmi8658_write_byte(QMI8658_REG_CTRL7, 0x03);

    ESP_LOGI(TAG, "QMI8658 初始化完成，已进入 2048dps 模式");
    return ESP_OK;
}

esp_err_t qmi8658_read_raw(qmi8658_raw_data_t *data) {
    uint8_t raw_buf[12];
    // 从 0x35 开始读取 12 字节原始数据
    esp_err_t ret = qmi8658_read_bytes(QMI8658_REG_DATA_START, raw_buf, 12);
    
    if (ret == ESP_OK) {      
        data->ax = (int16_t)((raw_buf[1] << 8) | raw_buf[0]);
        data->ay = (int16_t)((raw_buf[3] << 8) | raw_buf[2]);
        data->az = (int16_t)((raw_buf[5] << 8) | raw_buf[4]);
        
        data->gx = (int16_t)((raw_buf[7] << 8) | raw_buf[6]);
        data->gy = (int16_t)((raw_buf[9] << 8) | raw_buf[8]);
        data->gz = (int16_t)((raw_buf[11] << 8) | raw_buf[10]);
    }
    
    return ret;
}