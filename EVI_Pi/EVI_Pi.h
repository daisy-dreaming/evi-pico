#ifndef EVI_PI_H
#define EVI_PI_H

#include <stdio.h>
#include <stdint.h>
// #include "boards/pico2_w.h"
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "boards/pico2_w.h"
#include "pico/time.h"
#include "tusb.h"
#include "bsp/board.h"
#include "config.h"
#include "menu.h"
#include "usb_midi2.h"
#include "inputs.h"

const uint8_t note_seq[];

absolute_time_t deglitch_timeout;
bool deglitch_reset;
midi_input_event_t midi_input_data;

#endif // EVI_PI_H