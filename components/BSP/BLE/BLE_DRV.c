#include "ble_drv.h"
#include "esp_log.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

static const char *TAG = "BLE_DRV";
static uint8_t own_addr_type;

// UUID
static const ble_uuid128_t svc_uuid = BLE_UUID128_INIT(0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12, 0x34, 0x12, 0x34, 0x12, 0x34, 0x12, 0x78, 0x56, 0x34, 0x12);
static const ble_uuid128_t chr_data_uuid = BLE_UUID128_INIT(0xbd, 0x9a, 0x78, 0x56, 0x34, 0x12, 0x34, 0x12, 0x34, 0x12, 0x34, 0x12, 0x78, 0x56, 0x34, 0x12);

static uint16_t conn_handle = BLE_HS_CONN_HANDLE_NONE;
static uint16_t data_chr_val_handle;
static bool notify_enabled = false;

// GAP 事件处理
static int ble_gap_event(struct ble_gap_event *event, void *arg) {
    switch (event->type) {
        case BLE_GAP_EVENT_CONNECT:
            if (event->connect.status == 0) {
                conn_handle = event->connect.conn_handle;
                ESP_LOGI(TAG, ">>> 已连接，正在同步参数...");

                // 1. 核心修复：请求交换 MTU，解决数据截断（显示不全）问题
                // 建议值 256，足够容纳你的长字符串
                ble_gattc_exchange_mtu(conn_handle, NULL, NULL);

                // 2. 优化连接间隔
                struct ble_gap_upd_params params = { 
                    .itvl_min = 24, 
                    .itvl_max = 40, 
                    .latency = 0, 
                    .supervision_timeout = 500 
                };
                ble_gap_update_params(conn_handle, &params);
            } else {
                extern void ble_app_advertise(void);
                ble_app_advertise();
            }
            break;

        case BLE_GAP_EVENT_MTU:
            // 打印实际协商成功的包大小
            ESP_LOGI(TAG, ">>> MTU 协商完成，当前最大包长: %d 字节", event->mtu.value);
            break;

        case BLE_GAP_EVENT_DISCONNECT:
            conn_handle = BLE_HS_CONN_HANDLE_NONE;
            notify_enabled = false;
            ESP_LOGW(TAG, ">>> 连接断开，原因: %d", event->disconnect.reason);
            extern void ble_app_advertise(void);
            ble_app_advertise();
            break;

        case BLE_GAP_EVENT_SUBSCRIBE:
            if (event->subscribe.attr_handle == data_chr_val_handle) {
                notify_enabled = event->subscribe.cur_notify;
                ESP_LOGI(TAG, "数据订阅: %s", notify_enabled ? "ON" : "OFF");
            }
            break;
    }
    return 0;
}
// 广播设置
void ble_app_advertise(void) {
    struct ble_gap_adv_params adv_params = { .conn_mode = BLE_GAP_CONN_MODE_UND, .disc_mode = BLE_GAP_DISC_MODE_GEN, .itvl_min = 160, .itvl_max = 160 };
    struct ble_hs_adv_fields fields = {0};
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.name = (uint8_t *)DEFAULT_BLE_DEV_NAME;
    fields.name_len = strlen(DEFAULT_BLE_DEV_NAME);
    fields.name_is_complete = 1;
    ble_gap_adv_set_fields(&fields);
    ble_gap_adv_start(own_addr_type, NULL, BLE_HS_FOREVER, &adv_params, ble_gap_event, NULL);
}

static int gatt_access_cb(uint16_t conn_handle, uint16_t attr_handle, struct ble_gatt_access_ctxt *ctxt, void *arg) { return 0; }

static const struct ble_gatt_chr_def gatt_chrs[] = {
    { .uuid = (ble_uuid_t *)&chr_data_uuid, .access_cb = gatt_access_cb, .flags = BLE_GATT_CHR_F_NOTIFY, .val_handle = &data_chr_val_handle },
    { 0 }
};

static const struct ble_gatt_svc_def gatt_svcs[] = {
    { .type = BLE_GATT_SVC_TYPE_PRIMARY, .uuid = (ble_uuid_t *)&svc_uuid, .characteristics = gatt_chrs },
    { 0 }
};

static void ble_on_sync(void) {
    ble_hs_id_infer_auto(0, &own_addr_type);
    ble_app_advertise();
}

void ble_host_task(void *p) { nimble_port_run(); nimble_port_freertos_deinit(); }

esp_err_t ble_drv_init(void) {
    ESP_ERROR_CHECK(nimble_port_init());
    ble_hs_cfg.sync_cb = ble_on_sync;
    // 禁用配对，进入“无感连接”模式
    ble_hs_cfg.sm_io_cap = BLE_HS_IO_NO_INPUT_OUTPUT;
    ble_hs_cfg.sm_bonding = 0;

    ble_svc_gap_init(); ble_svc_gatt_init();
    ble_svc_gap_device_name_set(DEFAULT_BLE_DEV_NAME);
    // 修复 rc=3 的关键：先计数，再添加
    ESP_ERROR_CHECK(ble_gatts_count_cfg(gatt_svcs));
    ESP_ERROR_CHECK(ble_gatts_add_svcs(gatt_svcs));
    nimble_port_freertos_init(ble_host_task);
    return ESP_OK;
}

esp_err_t ble_drv_notify_data(const char *data, size_t len) {
    struct os_mbuf *om = ble_hs_mbuf_from_flat(data, len);
    return ble_gatts_notify_custom(conn_handle, data_chr_val_handle, om);
}

bool ble_drv_is_subscribed(void) { return notify_enabled && conn_handle != BLE_HS_CONN_HANDLE_NONE; }