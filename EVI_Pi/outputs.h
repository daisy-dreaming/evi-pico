#ifndef OUTPUTS_H
#define OUTPUTS_H
#include <stdio.h>
#include <stdint.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "pico/time.h"

#define LED_PIN 0
/* Blink pattern
 * - 250 ms  : device not mounted
 * - 1000 ms : device mounted
 * - 2500 ms : device is suspended
 */
enum {
    BLINK_NOT_MOUNTED = 250,
    BLINK_MOUNTED = 1000,
    BLINK_SUSPENDED = 2500,
};
extern uint32_t blink_interval_ms;

void init_led(void);
void led_blink_single(uint32_t duration_ms);
void led_blink_double(uint32_t duration_ms);
void led_blink_triple(uint32_t duration_ms);
void led_blink_process(void);
void tud_mount_cb(void);
void tud_umount_cb(void);

#endif // OUTPUTS_H