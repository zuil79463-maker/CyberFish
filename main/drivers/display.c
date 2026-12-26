#include "drivers/hardware.h"
#include "render/renderer.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include <string.h>
#include <stdlib.h>

enum { TOUCH_CS = 3, SD_CS = 4, LCD_CS = 10, RESET = 20, DC = 21 };
static spi_device_handle_t lcd, panel;
static spi_transaction_t pending;
static bool busy;

void display_flush(void) {
    if (!busy)
        return;
    spi_transaction_t *done;
    ESP_ERROR_CHECK(spi_device_get_trans_result(lcd, &done, portMAX_DELAY));
    busy = false;
}
static void cmd(uint8_t op, const uint8_t *args, int n) {
    spi_transaction_t t = {.length = 8, .flags = SPI_TRANS_USE_TXDATA, .tx_data = {op}};
    gpio_set_level(DC, 0);
    ESP_ERROR_CHECK(spi_device_polling_transmit(lcd, &t));
    gpio_set_level(DC, 1);
    if (n) {
        spi_transaction_t data = {.length = n * 8, .tx_buffer = args};
        ESP_ERROR_CHECK(spi_device_polling_transmit(lcd, &data));
    }
}
static void lcd_speed(int mhz) {
    if (lcd)
        ESP_ERROR_CHECK(spi_bus_remove_device(lcd));
    spi_device_interface_config_t cfg = {.clock_speed_hz = mhz * 1000000,
                                         .spics_io_num = LCD_CS,
                                         .queue_size = 1,
                                         .flags = SPI_DEVICE_HALFDUPLEX};
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &cfg, &lcd));
}
void display_init(void) {
    // GPIO20/21 start as UART0 pins. Select the GPIO mux, not just output direction.
    const gpio_config_t outputs = {
        .pin_bit_mask = BIT64(TOUCH_CS) | BIT64(SD_CS) | BIT64(LCD_CS) | BIT64(RESET) | BIT64(DC),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&outputs));
    const int pins[] = {TOUCH_CS, SD_CS, LCD_CS, RESET, DC};
    for (int i = 0; i < 5; i++) {
        ESP_ERROR_CHECK(gpio_set_level(pins[i], 1));
    }
    spi_bus_config_t b = {.sclk_io_num = 6,
                          .mosi_io_num = 7,
                          .miso_io_num = 5,
                          .quadwp_io_num = -1,
                          .quadhd_io_num = -1,
                          .max_transfer_sz = BAND_BYTES};
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &b, SPI_DMA_CH_AUTO));
    lcd_speed(CONFIG_SHOWFISH_SPI_MHZ > 10 ? 10 : CONFIG_SHOWFISH_SPI_MHZ);
    vTaskDelay(pdMS_TO_TICKS(50));
    ESP_ERROR_CHECK(gpio_set_level(RESET, 0));
    vTaskDelay(pdMS_TO_TICKS(30));
    ESP_ERROR_CHECK(gpio_set_level(RESET, 1));
    vTaskDelay(pdMS_TO_TICKS(150));
    ESP_LOGI("lcd", "software reset");
    cmd(0x01, NULL, 0);
    vTaskDelay(pdMS_TO_TICKS(150));
    // ILI9488 register values per Bodmer/TFT_eSPI TFT_Drivers/ILI9488_Init.h
    ESP_LOGI("lcd", "gamma, power, VCOM and panel timing");
    cmd(0xe0, (uint8_t[]){0, 3, 9, 8, 22, 10, 63, 120, 76, 9, 10, 8, 22, 26, 15}, 15);
    cmd(0xe1, (uint8_t[]){0, 22, 25, 3, 15, 5, 50, 69, 70, 4, 14, 13, 53, 55, 15}, 15);
    cmd(0xc0, (uint8_t[]){0x17, 0x15}, 2);
    cmd(0xc1, (uint8_t[]){0x41}, 1);
    cmd(0xc5, (uint8_t[]){0, 0x12, 0x80}, 3);
    cmd(0xb0, (uint8_t[]){0}, 1);
    cmd(0xb1, (uint8_t[]){0xa0}, 1);
    cmd(0xb4, (uint8_t[]){2}, 1);
    cmd(0xb6, (uint8_t[]){2, 2, 0x3b}, 3);
    cmd(0xb7, (uint8_t[]){0xc6}, 1);
    cmd(0xf7, (uint8_t[]){0xa9, 0x51, 0x2c, 0x82}, 4);
    cmd(0x11, NULL, 0);
    vTaskDelay(pdMS_TO_TICKS(150));
    cmd(0x36, (uint8_t[]){0x28}, 1);
    cmd(0x3a, (uint8_t[]){0x66}, 1);
    cmd(0x29, NULL, 0);
    vTaskDelay(pdMS_TO_TICKS(50));

    lcd_speed(CONFIG_SHOWFISH_SPI_MHZ);
    display_clear();
}
void display_send(int x, int y, int w, int h, const uint8_t *rgb) {
    display_flush();
    int right = x + w - 1, bottom = y + h - 1;
    cmd(0x2a, (uint8_t[]){x >> 8, x, right >> 8, right}, 4);
    cmd(0x2b, (uint8_t[]){y >> 8, y, bottom >> 8, bottom}, 4);
    cmd(0x2c, NULL, 0);
    pending = (spi_transaction_t){.length = w * h * 24, .tx_buffer = rgb};
    ESP_ERROR_CHECK(spi_device_queue_trans(lcd, &pending, portMAX_DELAY));
    busy = true;
}

static DMA_ATTR uint8_t line[WIDTH * 3];
static void fill(uint32_t c, bool marker) {
    for (int x = 0; x < WIDTH; x++) {
        line[3 * x] = c >> 16;
        line[3 * x + 1] = c >> 8;
        line[3 * x + 2] = c;
    }
    for (int y = 0; y < HEIGHT; y++) {
        if (marker && y == 0)
            memset(line, 255, 24 * 3);
        if (marker && y == 8)
            for (int x = 8; x < 24; x++) {
                line[3 * x] = c >> 16;
                line[3 * x + 1] = c >> 8;
                line[3 * x + 2] = c;
            }
        if (marker && y == 24)
            for (int x = 0; x < 8; x++) {
                line[3 * x] = c >> 16;
                line[3 * x + 1] = c >> 8;
                line[3 * x + 2] = c;
            }
        display_send(0, y, WIDTH, 1, line);
        display_flush();
    }
    reset_damage();
}
void display_clear(void) { fill(0, false); }
void display_test(void) {
    uint32_t colors[] = {0xff0000, 0x00ff00, 0x0000ff, 0xffffff, 0};
    for (int i = 0;; i = (i + 1) % 5) {
        fill(colors[i], true);
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

// XPT2046 shares the display bus. All samples are taken between completed DMA transfers.
static int adc(uint8_t op) {
    spi_transaction_t t = {
        .length = 24, .flags = SPI_TRANS_USE_TXDATA | SPI_TRANS_USE_RXDATA, .tx_data = {op}};
    ESP_ERROR_CHECK(spi_device_polling_transmit(panel, &t));
    return ((t.rx_data[1] << 8) | t.rx_data[2]) >> 3;
}
static int median(uint8_t op) {
    int values[5];
    adc(op);
    for (int i = 0; i < 5; i++) {
        int v = adc(op), j = i;
        while (j && v < values[j - 1]) {
            values[j] = values[j - 1];
            j--;
        }
        values[j] = v;
    }
    return values[2];
}
static bool raw(int *u, int *v) {
    int p = adc(0xb0);
    if (p < 100 || p >= 4090)
        return false;
    *u = median(0xd0);
    *v = median(0x90);
    return *u > 10 && *u < 4085 && *v > 10 && *v < 4085 && adc(0xb0) >= 100;
}
typedef struct {
    int u, v, ux, vx, uy, vy;
} Calibration;
static Calibration cal;
static bool calibrated;
static nvs_handle_t store;
static int det(Calibration c) { return c.ux * c.vy - c.vx * c.uy; }
static Touch map(Calibration c, int u, int v) {
    int d = det(c);
    u -= c.u;
    v -= c.v;
    return (Touch){true, 240 + (int)((int64_t)(u * c.vy - v * c.uy) * 416 / d),
                   160 + (int)((int64_t)(v * c.ux - u * c.vx) * 256 / d)};
}
void touch_init(void) {
    spi_device_interface_config_t cfg = {
        .clock_speed_hz = 1000000, .spics_io_num = TOUCH_CS, .queue_size = 1};
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &cfg, &panel));
    if (nvs_flash_init() == ESP_OK && nvs_open("showfish", NVS_READWRITE, &store) == ESP_OK) {
        size_t len = sizeof cal;
        calibrated = nvs_get_blob(store, "touch1", &cal, &len) == ESP_OK && len == sizeof cal &&
                     abs(det(cal)) > 1000000;
    }
    ESP_LOGI("touch", "%s", calibrated ? "calibrated" : "tap once to start 5-point calibration");
}
static void cross(int x, int y, bool on) {
    static DMA_ATTR uint8_t mark[25 * 3];
    memset(mark, on ? 255 : 0, sizeof mark);
    for (int j = -12; j <= 12; j++) {
        int half = j == 0 ? 12 : 0;
        display_send(x - half, y + j, 2 * half + 1, 1, mark);
        display_flush();
    }
}
static void calibrate(void) {
    const int x[] = {32, 448, 448, 32, 240}, y[] = {32, 32, 288, 288, 160};
    int u[5], v[5], i = 0, hits = 0;
    bool released = false;
    display_clear();
    cross(x[0], y[0], true);
    int64_t until = esp_timer_get_time() + 15000000;
    while (esp_timer_get_time() < until) {
        int a, b;
        vTaskDelay(pdMS_TO_TICKS(12));
        if (raw(&a, &b)) {
            if (released && hits < 5) {
                u[i] = hits ? (u[i] * hits + a) / (hits + 1) : a;
                v[i] = hits ? (v[i] * hits + b) / (hits + 1) : b;
                hits++;
            }
            continue;
        }
        released = true;
        if (hits >= 3) {
            cross(x[i], y[i], false);
            if (++i == 5)
                break;
            cross(x[i], y[i], true);
            until = esp_timer_get_time() + 15000000;
        }
        hits = 0;
    }
    if (i == 5) {
        Calibration c = {(u[0] + u[1] + u[2] + u[3]) / 4, (v[0] + v[1] + v[2] + v[3]) / 4,
                         (u[1] + u[2] - u[0] - u[3]) / 2, (v[1] + v[2] - v[0] - v[3]) / 2,
                         (u[2] + u[3] - u[0] - u[1]) / 2, (v[2] + v[3] - v[0] - v[1]) / 2};
        calibrated = abs(det(c)) > 1000000;
        for (i = 0; i < 5 && calibrated; i++) {
            Touch t = map(c, u[i], v[i]);
            calibrated = abs(t.x - x[i]) < 24 && abs(t.y - y[i]) < 24;
        }
        if (calibrated) {
            cal = c;
            if (!store || nvs_set_blob(store, "touch1", &cal, sizeof cal) != ESP_OK ||
                nvs_commit(store) != ESP_OK)
                ESP_LOGW("touch", "calibration in RAM only");
        }
    }
    ESP_LOGI("touch", "calibration %s", calibrated ? "complete" : "cancelled, tap to retry");
    display_clear();
}
Touch touch_read(void) {
    int a, b;
    static Touch prev;
    static int misses;
    if (raw(&a, &b)) {
        if (!calibrated) {
            calibrate();
            return (Touch){0};
        }
        Touch t = map(cal, a, b);
        if (t.x >= -15 && t.y >= -15 && t.x < WIDTH + 15 && t.y < HEIGHT + 15) {
            if (prev.down) {
                t.x = (prev.x + 2 * t.x) / 3;
                t.y = (prev.y + 2 * t.y) / 3;
            }
            prev = t;
            misses = 0;
        } else
            prev.down = false;
    } else if (++misses >= 2) {
        prev.down = false;
        misses = 2;
    }
    return prev;
}
