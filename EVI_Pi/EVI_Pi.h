#ifndef EVI_PI_H
#define EVI_PI_H

#include <stdio.h>
#include <stdint.h>
#include <math.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "pico/sync.h"
#include "pico/time.h"
#include "hardware/structs/systick.h"
#include "hardware/adc.h"
#include "config.h"
#include "inputs.h"
#include "usb_midi2.h"

int t0;
int t1;
int t_sum;
float delta_t;
int c;

#endif // EVI_PI_H