#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/i2c_master.h"
#include "onewire_bus.h"
#include "ds18b20.h"
#include "wifi.h"
#include "esp_http_server.h"

#define SDA_PIN     32
#define SCL_PIN     33
#define TEMP_PIN    13
#define INA226_ADDR 0x40
#define REG_SHUNT   0x01
#define REG_BUS     0x02
#define SHUNT_OHMS  0.127f   // calibrated against multimeter: 0.235 A measured

typedef struct {
    float voltage;
    float current;
    float temp_c;
} reading_t;

static i2c_master_dev_handle_t ina;
static onewire_bus_handle_t ow_bus;
static ds18b20_device_handle_t probe = NULL;
static QueueHandle_t q;   // the counter between the cook and the waiter
static reading_t latest;   // newest reading, shared with the web page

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

// Find the DS18B20 on the 1-Wire line
static void setup_probe(void)
{
    onewire_bus_config_t bus_cfg = { .bus_gpio_num = TEMP_PIN };
    onewire_bus_rmt_config_t rmt_cfg = { .max_rx_bytes = 10 };
    ESP_ERROR_CHECK(onewire_new_bus_rmt(&bus_cfg, &rmt_cfg, &ow_bus));

    onewire_device_iter_handle_t iter;
    onewire_device_t dev;
    ESP_ERROR_CHECK(onewire_new_device_iter(ow_bus, &iter));
    while (onewire_device_iter_get_next(iter, &dev) == ESP_OK) {
        ds18b20_config_t ds_cfg = {};
        if (ds18b20_new_device_from_enumeration(&dev, &ds_cfg, &probe) == ESP_OK) {
            printf("Found temp probe, ID: %016llX\n", dev.address);
            break;
        }
    }
    onewire_del_device_iter(iter);
    if (probe == NULL) {
        printf("No temp probe found - check wiring and the 4.7k pull-up\n");
    }
}

// COOK: reads both sensors every second, puts a plate on the counter
static void read_task(void *arg)
{
    reading_t r;
    while (1) {
        read_ina226(&r);
        r.temp_c = -999.0f;   // means "no reading"
        if (probe != NULL) {
            ds18b20_trigger_temperature_conversion_for_all(ow_bus);
            ds18b20_get_temperature(probe, &r.temp_c);
        }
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
        latest = r;                // write the newest reading on the whiteboard
        printf("Voltage: %.3f V   Current: %.3f A   Temp: %.2f C\n",
               r.voltage, r.current, r.temp_c);
    }
}
// Runs when a phone visits http://<ESP32 address>/
static esp_err_t root_get(httpd_req_t *req)
{
    char page[768];
    snprintf(page, sizeof(page),
        "<!DOCTYPE html><html><head>"
        "<meta name='viewport' content='width=device-width'>"
        "<meta http-equiv='refresh' content='2'>"          // reload every 2 seconds
        "<title>ESP32 Power Monitor</title></head>"
        "<body style='font-family:sans-serif;text-align:center'>"
        "<h1>ESP32 Power Monitor</h1>"
        "<p style='font-size:2em'>%.3f V</p>"
        "<p style='font-size:2em'>%.3f A</p>"
        "<p style='font-size:2em'>%.2f &deg;C</p>"
        "<p>Power: %.3f W</p>"
        "</body></html>",
        latest.voltage, latest.current, latest.temp_c,
        latest.voltage * latest.current);
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, page, HTTPD_RESP_USE_STRLEN);
}

// Start the web server and tell it which function answers "/"
static void start_web_server(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    httpd_handle_t server = NULL;
    ESP_ERROR_CHECK(httpd_start(&server, &config));
    httpd_uri_t root = { .uri = "/", .method = HTTP_GET, .handler = root_get };
    httpd_register_uri_handler(server, &root);
}

void app_main(void)
{
    wifi_connect();
    start_web_server();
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

    setup_probe();

    q = xQueueCreate(10, sizeof(reading_t));   // counter holds 10 plates

    xTaskCreate(read_task,  "read",  4096, NULL, 5, NULL);   // hire the cook
    xTaskCreate(print_task, "print", 4096, NULL, 4, NULL);   // hire the waiter
}