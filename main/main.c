
//#include "vl53l0x.h"
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "esp_log.h"

#define I2C_MASTER_SCL_IO 22
#define I2C_MASTER_SDA_IO 21
#define I2C_MASTER_NUM I2C_NUM_0
#define I2C_MASTER_FREQ_HZ 400000
#define VL53L0X_ADDR 0x29

#define REG_IDENTIFICATION_MODEL_ID 0xC0
#define REG_SYSRANGE_START 0x00
#define REG_RESULT_INTERRUPT_STATUS 0x13
#define REG_RESULT_RANGE_STATUS 0x14
#define REG_RESULT_DISTANCE 0x1E
#define REG_SYSTEM_INTERRUPT_CLEAR 0x0B

static const char *TAG = "VL53L0X";

static esp_err_t i2c_write_byte(uint8_t reg, uint8_t value) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (VL53L0X_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_write_byte(cmd, value, true);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_MASTER_NUM, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    return ret;
}

static esp_err_t i2c_read_bytes(uint8_t reg, uint8_t *data, size_t len) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (VL53L0X_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (VL53L0X_ADDR << 1) | I2C_MASTER_READ, true);
    if(len>1) i2c_master_read(cmd, data, len-1, I2C_MASTER_ACK);
    i2c_master_read_byte(cmd, data+len-1, I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_MASTER_NUM, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    return ret;
}

void i2c_master_init() {
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_MASTER_FREQ_HZ
    };
    i2c_param_config(I2C_MASTER_NUM, &conf);
    i2c_driver_install(I2C_MASTER_NUM, conf.mode, 0, 0, 0);
}

// --- Inicializa o sensor ---
bool vl53l0x_init() {
    uint8_t model_id;
    if (i2c_read_bytes(REG_IDENTIFICATION_MODEL_ID, &model_id, 1) != ESP_OK) return false;
    ESP_LOGI(TAG, "Sensor detectado! MODEL_ID: 0x%02X", model_id);

    // Inicia medições contínuas, modo back-to-back
    if (i2c_write_byte(REG_SYSRANGE_START, 0x02) != ESP_OK) return false;
    vTaskDelay(pdMS_TO_TICKS(10));
    return true;
}

// --- Ler distância ---
int16_t vl53l0x_read_distance() {
    uint8_t status;
    // Espera pelo fim da medição
    for(int i=0;i<100;i++){
        if(i2c_read_bytes(REG_RESULT_INTERRUPT_STATUS, &status,1) != ESP_OK) return -1;
        if(status & 0x07) break; // medição pronta
        vTaskDelay(pdMS_TO_TICKS(5));
    }

    uint8_t buf[2];
    if(i2c_read_bytes(REG_RESULT_DISTANCE, buf, 2) != ESP_OK) return -1;

    // Limpa interrupção
    i2c_write_byte(REG_SYSTEM_INTERRUPT_CLEAR, 0x01);

    return ((uint16_t)buf[0]<<8)|buf[1];
}

void app_main(void) {
    ;
    i2c_master_init();

    if(!vl53l0x_init()) {
        ESP_LOGE(TAG,"Falha na inicialização do sensor!");
        return;
    }

    while(1){
        int16_t dist = vl53l0x_read_distance();
        if(dist>=0) ESP_LOGI(TAG,"Distância: %d mm", dist);
        else ESP_LOGW(TAG,"Erro na leitura");
        vTaskDelay(pdMS_TO_TICKS(100));ESP_LOGI(TAG, "Inicializando I2C...")

 
    }


}


/*
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c.h"
#include "esp_log.h"

#define I2C_MASTER_SCL_IO 22
#define I2C_MASTER_SDA_IO 21
#define I2C_MASTER_NUM I2C_NUM_0
#define I2C_MASTER_FREQ_HZ 100000
#define I2C_MASTER_TX_BUF_DISABLE 0
#define I2C_MASTER_RX_BUF_DISABLE 0

static const char *TAG = "I2C_SCANNER";

void app_main(void)
{
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_MASTER_FREQ_HZ
    };
    i2c_param_config(I2C_MASTER_NUM, &conf);
    i2c_driver_install(I2C_MASTER_NUM, conf.mode, I2C_MASTER_RX_BUF_DISABLE, I2C_MASTER_TX_BUF_DISABLE, 0);

    ESP_LOGI(TAG, "Escaneando endereços I2C...");

    for (uint8_t addr = 1; addr < 127; addr++) {
        i2c_cmd_handle_t cmd = i2c_cmd_link_create();
        i2c_master_start(cmd);
        i2c_master_write_byte(cmd, (addr << 1) | I2C_MASTER_WRITE, true);
        i2c_master_stop(cmd);
        esp_err_t ret = i2c_master_cmd_begin(I2C_MASTER_NUM, cmd, 50 / portTICK_PERIOD_MS);
        i2c_cmd_link_delete(cmd);

        if (ret == ESP_OK) {
            ESP_LOGI(TAG, "Dispositivo encontrado no endereço 0x%02X", addr);
        }
    }

    ESP_LOGI(TAG, "Scan finalizado.");


}

*/