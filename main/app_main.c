#include "drivers/hardware.h"
#include "render/renderer.h"
#include "fish/model.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static uint32_t millis(void) { return esp_timer_get_time() / 1000; }
void app_main(void) {
    display_init();
#ifdef CONFIG_SHOWFISH_LCD_TEST
    display_test();
#endif
    touch_init();
#ifdef SHOWFISH_CHECK_MODELS
    for (int i = 0; i < SPECIES; i++) {
        uint32_t begin = millis(), peak = 0;
        for (int a = 0; a < 360; a += 15) {
            uint32_t t = millis();
            render_fish(i, a * 1000, t, 256, display_send);
            display_flush();
            uint32_t cost = millis() - t;
            if (peak < cost)
                peak = cost;
            vTaskDelay(1);
        }
        ESP_LOGI("check", "page=%d ms=%lu peak=%lu", i + 1, (unsigned long)(millis() - begin),
                 (unsigned long)peak);
    }
#endif
    motion_init();
    static Viewer v;
    uint32_t start = millis(), frames = 0, worst = 0;
    viewer_init(&v, start);
    ESP_LOGI("viewer", "ready 480x320 RGB666 SPI=%d MHz", CONFIG_SHOWFISH_SPI_MHZ);
    while (1) {
        uint32_t now = millis();
        Touch t = touch_read();
        MotionInput motion = motion_read(now);
        viewer_motion(&v, now, t, motion);
        viewer_draw(&v, display_send);
        display_flush();
        frames++;
        uint32_t elapsed = millis() - now;
        if (elapsed > worst)
            worst = elapsed;
        if (now - start >= 5000) {
            ESP_LOGI(
                "viewer",
                "tank=%d fish=%d yaw=%d tilt=%d frames=%lu dt=%lu ms max=%lu ms heap=%lu min=%lu",
                v.in_tank, v.fish + 1, v.angle / 1000, motion.x / 1000, (unsigned long)frames,
                (unsigned long)(now - start), (unsigned long)worst,
                (unsigned long)esp_get_free_heap_size(),
                (unsigned long)esp_get_minimum_free_heap_size());
            frames = 0;
            start = now;
            worst = 0;
        }
        vTaskDelay(pdMS_TO_TICKS(elapsed < 50 ? 50 - elapsed : 1));
    }
}
