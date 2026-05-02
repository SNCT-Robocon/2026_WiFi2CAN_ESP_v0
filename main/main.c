#include <stdint.h>
#include <string.h>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "esp_mac.h"

#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "lwip/err.h"
#include "lwip/sys.h"
#include "lwip/sockets.h"

#include "wifi.h"
#include "twai.h"


static const char *TAG = "UDP to TWAI";



#define ESP_PORT 50000
#define PC_IP "192.168.4.2"
#define PC_PORT 60000
 
void udp_to_twai_task(void *pvParameters);
void twai_to_udp_task(void *pvParameters);



void app_main(void)
{

    wifi_init();
    ESP_LOGI(TAG, "wifi init success");

    twai_init();
    ESP_LOGI(TAG, "twai init success");

    xTaskCreate(udp_to_twai_task, "udp_to_twai", 4096, NULL, 4, NULL);
    xTaskCreate(twai_to_udp_task, "twai_to_udp", 4096, NULL, 4, NULL);

}


void udp_to_twai_task(void *pvParameters)
{

    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        ESP_LOGE(TAG, "udp to twai socket failed : errno %d", errno);
        vTaskDelete(NULL);
        return;
    }

    struct sockaddr_in recv_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(ESP_PORT),
        .sin_addr.s_addr = htonl(INADDR_ANY)
    };

    if (bind(sock, (struct sockaddr *)&recv_addr, sizeof(recv_addr)) < 0) {
        ESP_LOGE(TAG, "udp to twai bind failed %d", errno);
        close(sock);
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "udp to twai started");

    uint8_t rx_buffer[128];
    struct sockaddr_in pc_addr;
    socklen_t socklen = sizeof(pc_addr);

    while (true){
        int len = recvfrom(sock, rx_buffer, sizeof(rx_buffer), 0, (struct sockaddr *)&pc_addr, &socklen);

        if(len < 0){
            ESP_LOGE(TAG, "udp to twai receive failed: errno %d", errno);
            break;
        }
        else if(len == 36){
            twaifd_packet packet;
            memcpy(&packet.id, &rx_buffer[0], 4);
            memcpy(packet.data, &rx_buffer[4], 32);
            if(xQueueSend(twai_tx_queue, &packet, 0) != pdTRUE){
                ESP_LOGE(TAG, "twai tx queue is full");
            }
        }
        else {
            ESP_LOGI(TAG, "udp received invalid length %d", len);
        }
    }

    close(sock);
    vTaskDelete(NULL);
}



void twai_to_udp_task(void *pvParameters)
{
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        ESP_LOGE(TAG, "twai to udp socket failed : errno %d", errno);
        vTaskDelete(NULL);
        return;
    }

    struct sockaddr_in pc_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(PC_PORT),
        .sin_addr.s_addr = inet_addr(PC_IP),
    };

    ESP_LOGI(TAG, "twai to udp init success");

    twaifd_packet packet;
    uint8_t buf[36];

    while (true){
        if(xQueueReceive(twai_rx_queue, &packet, portMAX_DELAY) != pdTRUE){
            continue;
        }

        memcpy(&buf[0], &packet.id, 4);
        memcpy(&buf[4], packet.data, 32);

        if(sendto(sock, buf, 36, 0, (struct sockaddr *)&pc_addr, sizeof(pc_addr)) < 0){
            ESP_LOGE(TAG, "udp sendto failed: errno %d", errno);
            continue;
        }
    }

    close(sock);
    vTaskDelete(NULL);
}
