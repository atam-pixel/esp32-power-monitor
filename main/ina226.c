#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/i2c_master.h"

#define SDA_PIN     32
#define SCL_PIN     33
#define INA226_ADDR 0x40
#define REG_SHUNT   0x01
#define REG_BUS     0x02
#define SHUNT_OHMS  0.127f   // calibrated against multimeter: 0.235 A measured

typedef struct {
    float voltage;
    float current;
} reading_t;

static i2c_master_dev_handle_t ina;
static QueueHandle_t q;   // the counter between the cook and the waiter

// Ask the INA226 for one register (2 bytes) and glue them into one number
static uint16_t read_reg(uint8_t reg)
{
    uint8_t data[2];
    ESP_ERROR_CHECK(i2c_master_transmit_receive(ina, &reg, 1, data, 2, 100));
    return (data[0] << 8) | data[1];
}

// Fill the lunchbox: turn raw numbers into volts and amps
static void read_ina226(reading_t *r)
{
    uint16_t bus   = read_reg(REG_BUS);
    int16_t  shunt = (int16_t)read_reg(REG_SHUNT);

    r->voltage = bus * 0.00125f;                      // 1.25 mV per step
    r->current = (shunt * 0.0000025f) / SHUNT_OHMS;   // 2.5 uV per step, then I = V / R
}

// COOK: reads the sensor every second, puts a plate on the counter
static void read_task(void *arg)
{
    reading_t r;
    while (1) {
        read_ina226(&r);
        xQueueSend(q, &r, portMAX_DELAY);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

// WAITER: waits for a plate, then prints it
static void print_task(void *arg)
{
    reading_t r;
    while (1) {
        xQueueReceive(q, &r, portMAX_DELAY);
        printf("Voltage: %.3f V   Current: %.3f A\n", r.voltage, r.current);
    }
}

void app_main(void)
{
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = SDA_PIN,
        .scl_io_num = SCL_PIN,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus));

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = INA226_ADDR,
        .scl_speed_hz = 100000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &dev_cfg, &ina));

    q = xQueueCreate(10, sizeof(reading_t));   // counter holds 10 plates

    xTaskCreate(read_task,  "read",  4096, NULL, 5, NULL);   // hire the cook
    xTaskCreate(print_task, "print", 4096, NULL, 4, NULL);   // hire the waiter
}