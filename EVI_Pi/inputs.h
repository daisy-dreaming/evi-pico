#include <stdio.h>
#include <stdint.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/pio.h"
#include "hardware/i2c.h"
#include "usb_midi2.h"

#define I2C_ADDR_TS 0x20 // I2C address for the touch sensor
#define REG_ADDR_TS 0x00 // Register address for the touch sensor data

#define BASE_NOTE 25

#define MIDI_CABLE_NUM 0
#define MIDI_CHANNEL   0

#define MIDI_NOTE_ON_TH  0x10
#define MIDI_NOTE_OFF_TH 0x04

#define MIDI_EXTRA_CTRL_FN MIDI_MOD_WHEEL
#define MIDI_SUS_TH 0x3F

// input shift register
PIO  pio_in;
uint sm_in;
uint offset_in;
// initialize pins with PIO
uint clk_out_pin;
uint ps_out_pin;
uint data_in_pin;

// output shift reg
PIO  pio_out;
uint sm_out;
uint offset_out;
// initialize pins with PIO
uint clk_in_pin;
uint ps_in_pin;
uint data_out_pin;
uint data0_in_pin;
uint data1_in_pin;
uint data2_in_pin;
uint data3_in_pin;
float clk_div;

struct midi_state_t * midi_state;
uint8_t n;
uint8_t oct_data_in;
uint32_t octave;
uint8_t key4;

uint32_t i2c_cnt;
uint32_t keys_data_in;
uint32_t key_data;

struct midi_state_t read_inputs_process(uint8_t loopback_val);