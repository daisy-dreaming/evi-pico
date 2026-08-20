#include "outputs.h"

//--------------------------------------------------------------------+
// BLINKING TASK
//--------------------------------------------------------------------+

uint32_t blink_interval_ms = BLINK_NOT_MOUNTED;

void init_led(void) {
    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN,true);
    gpio_put(LED_PIN,false);
}

void led_blink_single(uint32_t duration_ms) {
    gpio_put(LED_PIN,false);
    gpio_put(LED_PIN,true);
    sleep_ms(duration_ms);
    gpio_put(LED_PIN,false);
    sleep_ms(duration_ms);
}
void led_blink_double(uint32_t duration_ms) {
    for (int i=0;i<2;i++) {
        led_blink_single(duration_ms);
    }
    sleep_ms(duration_ms);
}
void led_blink_triple(uint32_t duration_ms) {
    for (int i=0;i<3;i++) {
        led_blink_single(duration_ms);
    }
    sleep_ms(duration_ms);
}

void led_blink_process(void) {
    static bool led_state = false;
    static absolute_time_t blink_timeout = 0;
    if (blink_timeout == 0) {
        blink_timeout = make_timeout_time_ms(0);
    }
    // Blink every interval ms
    if (time_reached(blink_timeout)) {
        led_state = !led_state; // toggle
        gpio_put(LED_PIN,led_state);
        blink_timeout = make_timeout_time_ms(blink_interval_ms);
    }
}

// Invoked when device is mounted
void tud_mount_cb(void) {
    blink_interval_ms = BLINK_MOUNTED;
}

// Invoked when device is unmounted
void tud_umount_cb(void) {
    blink_interval_ms = BLINK_NOT_MOUNTED;
}
