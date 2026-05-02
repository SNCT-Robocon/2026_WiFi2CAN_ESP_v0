#include "twai.h"
#include "freertos/idf_additions.h"
#include <string.h>

static const char *TAG = "TWAI";


twai_node_handle_t twai_hdl = NULL;
QueueHandle_t twai_rx_queue = NULL;
QueueHandle_t twai_tx_queue = NULL;

esp_err_t twai_init(void){

    twai_rx_queue = xQueueCreate(64, sizeof(twaifd_packet));
    twai_tx_queue = xQueueCreate(64, sizeof(twaifd_packet));
    if (!twai_rx_queue || !twai_tx_queue) {
        ESP_LOGE(TAG, "queue create failed");
        return ESP_ERR_NO_MEM;
    }

    twai_onchip_node_config_t node_cfg = {};
    node_cfg.io_cfg.tx = TWAI_TX_GPIO;
    node_cfg.io_cfg.rx = TWAI_RX_GPIO;
    node_cfg.io_cfg.quanta_clk_out = GPIO_NUM_NC;
    node_cfg.io_cfg.bus_off_indicator = GPIO_NUM_NC;
    node_cfg.bit_timing.bitrate = 1000000;
    node_cfg.data_timing.bitrate = 4000000;
    node_cfg.data_timing.ssp_permill = 800;
    node_cfg.tx_queue_depth = 1;
    node_cfg.flags.enable_self_test = false;
    node_cfg.flags.enable_loopback = false;

    esp_err_t ret = twai_new_node_onchip(&node_cfg, &twai_hdl);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "twai_new_node_onchip failed: %s", esp_err_to_name(ret));
        return ret;
    };

    twai_event_callbacks_t callbacks = {};
    callbacks.on_rx_done = twai_rx_callback;
    ret = twai_node_register_event_callbacks(twai_hdl, &callbacks, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "register callbacks failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = twai_node_enable(twai_hdl);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "twai_node_enable failed: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "TWAI FD initialized");

    xTaskCreate(twai_tx_task, "twai_tx", 4096, NULL, 5, NULL);

    return ESP_OK;
}


IRAM_ATTR bool twai_rx_callback(twai_node_handle_t handle, const twai_rx_done_event_data_t *edata, void *user_ctx){
    static uint8_t buf[64];
    static twai_frame_t rx_packet;
    rx_packet.buffer = buf;
    rx_packet.buffer_len = 64;

    if (ESP_OK != twai_node_receive_from_isr(handle, &rx_packet)) {
        return false;
    }

    if(twaifd_dlc2len(rx_packet.header.dlc) != 32){
        return false;
    }

    twaifd_packet send_packet;
    send_packet.id = rx_packet.header.id;
    memcpy(send_packet.data, rx_packet.buffer, 32);

    BaseType_t task_woken = pdFALSE;
    xQueueSendFromISR(twai_rx_queue, &send_packet, &task_woken);
    return task_woken == pdTRUE;
}

void twai_tx_task(void *pvParameters){
    twaifd_packet packet;
    uint8_t buf[32];

    while (true) {
        if(xQueueReceive(twai_tx_queue, &packet, portMAX_DELAY) != pdTRUE){
            continue;
        }

        memcpy(buf, packet.data, 32);

        twai_frame_t tx_packet = {
            .header = {
                .id  = packet.id,
                .ide = 0,
                .fdf = 1,
                .brs = 1,
            },
            .buffer     = buf,
            .buffer_len = 32,
        };

        esp_err_t ret = twai_node_transmit(twai_hdl, &tx_packet, 0);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "twai_node_transmit failed: %s", esp_err_to_name(ret));
            continue;
        }

        twai_node_transmit_wait_all_done(twai_hdl, -1);
    }
}
