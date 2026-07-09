#include <stdio.h>
#include <stdint.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/pio.h"
#include "hardware/i2c.h"
#include "hardware/adc.h"
#include "config.h"
#include "usb_midi2.h"
#include "octave_shift_reg_in.pio.h"
#include "octave_shift_reg_out.pio.h"

#define BASE_FREQ 150000000

#define I2C_ADDR_TS 0x20 // I2C address for the touch sensor
#define REG_ADDR_TS 0x00 // Register address for the touch sensor data

#define BASE_ADC_PIN 26

#define BASE_NOTE 25

#define MIDI_CABLE_NUM 0
#define MIDI_CHANNEL   0

#define MIDI_NOTE_ON_TH  0x10
#define MIDI_NOTE_OFF_TH 0x04

#define MIDI_EXTRA_CTRL_FN MIDI_MOD_WHEEL
#define MIDI_SUS_TH 0x3F

// input shift register
extern PIO  pio_in;
extern uint sm_in;
extern uint offset_in;
// initialize pins with PIO
extern uint clk_out_pin;
extern uint ps_out_pin;
extern uint data_in_pin;

// output shift reg
extern PIO  pio_out;
extern uint sm_out;
extern uint offset_out;
// initialize pins with PIO
extern uint clk_in_pin;
extern uint ps_in_pin;
extern uint data_out_pin;
extern uint data0_in_pin;
extern uint data1_in_pin;
extern uint data2_in_pin;
extern uint data3_in_pin;
extern float clk_div;

extern uint8_t n;
extern uint8_t oct_data_in;
extern uint32_t octave;
extern uint8_t key4;

extern uint32_t i2c_cnt;
extern uint32_t keys_data_in;
extern uint32_t key_data;

struct midi_state_t get_midi_event(uint8_t loopback_val);