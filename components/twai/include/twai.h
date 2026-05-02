#include <stdint.h>
#include <string.h>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "esp_twai.h"
#include "esp_twai_onchip.h"
#include "soc/gpio_num.h"


// 公式ボード
// #define TWAI_TX_GPIO GPIO_NUM_7
// #define TWAI_RX_GPIO GPIO_NUM_6

// 自作ボード
#define TWAI_TX_GPIO GPIO_NUM_5
#define TWAI_RX_GPIO GPIO_NUM_4


typedef struct {
    uint32_t id;
    uint8_t data[32];
} twaifd_packet;


extern twai_node_handle_t twai_hdl;
extern QueueHandle_t twai_rx_queue;
extern QueueHandle_t twai_tx_queue;

esp_err_t twai_init(void);

bool twai_rx_callback(twai_node_handle_t handle, const twai_rx_done_event_data_t *edata, void *user_ctx);

void twai_tx_task(void *pvParameters);