#include "drivers/hardware.h"
#include "drivers/tilt.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "sdkconfig.h"

enum { IMU_ADDR = 0x69, RTC_ADDR = 0x68 };
static i2c_master_bus_handle_t bus;
static i2c_master_dev_handle_t imu;
static bool active;
static unsigned failures, attempts;
static uint32_t last_probe;
static TiltFilter state;

static bool connect_imu(void) {
    esp_err_t result = i2c_master_probe(bus, IMU_ADDR, 20);
    if (result != ESP_OK) {
        if (attempts++ % 12 == 0) {
            ESP_LOGW("motion", "MPU6050 0x69: %s, 0x68 ACK=%d (reserved for RTC), retrying",
                     esp_err_to_name(result), i2c_master_probe(bus, RTC_ADDR, 20) == ESP_OK);
        }
        return false;
    }
    uint8_t reg = 0x75, id = 0;
    if (i2c_master_transmit_receive(imu, &reg, 1, &id, 1, 20) != ESP_OK ||
        ((id & 0xfe) != 0x68 && id != 0x70)) {
        ESP_LOGW("motion", "Unexpected WHO_AM_I=0x%02x at 0x69", id);
        return false;
    }
    uint8_t wake[] = {0x6b, 1}, filter[] = {0x1a, 4, 0, 0};
    if (i2c_master_transmit(imu, wake, sizeof wake, 30) != ESP_OK ||
        i2c_master_transmit(imu, filter, sizeof filter, 30) != ESP_OK)
        return false;
    state = (TiltFilter){0};
    failures = attempts = 0;
    ESP_LOGI("motion", "MPU%s ready, WHO_AM_I=0x%02x, keep still for 2s",
             id == 0x70 ? "6500" : "6050", id);
    return true;
}

void motion_init(void) {
    i2c_master_bus_config_t cfg = {.sda_io_num = 0,
                                   .scl_io_num = 1,
                                   .i2c_port = 0,
                                   .clk_source = I2C_CLK_SRC_DEFAULT,
                                   .glitch_ignore_cnt = 7,
                                   .flags.enable_internal_pullup = true};
    i2c_device_config_t dev = {.device_address = IMU_ADDR, .scl_speed_hz = 100000};
    if (i2c_new_master_bus(&cfg, &bus) != ESP_OK ||
        i2c_master_bus_add_device(bus, &dev, &imu) != ESP_OK) {
        ESP_LOGW("motion", "I2C unavailable");
        return;
    }
    active = connect_imu();
}

MotionInput motion_read(uint32_t now) {
    if (!active) {
        if (imu && now - last_probe >= 5000) {
            last_probe = now;
            active = connect_imu();
        }
        return (MotionInput){0};
    }
    uint8_t reg = 0x3b, data[14];
    if (i2c_master_transmit_receive(imu, &reg, 1, data, sizeof data, 20) != ESP_OK) {
        if (++failures >= 3) {
            active = false;
            ESP_LOGW("motion", "sensor disconnected");
        }
        return (MotionInput){0};
    }
    failures = 0;
    int n = state.samples;
    int tilt = tilt_sample(&state, now, data, CONFIG_SHOWFISH_TILT_AXIS - 1);
    if (n == 39)
        ESP_LOGI("motion", "neutral=%d degrees", (int)state.neutral);
#ifdef CONFIG_SHOWFISH_INVERT_TILT
    tilt = -tilt;
#endif
    int pitch = (int)(state.vertical * 1000);
#ifdef CONFIG_SHOWFISH_INVERT_PITCH
    pitch = -pitch;
#endif
    return (MotionInput){tilt, pitch, n >= 40};
}
