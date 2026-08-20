#ifndef INPUTS_H
#define INPUTS_H

#include <stdio.h>
#include <stdint.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "pico/time.h"
#include "hardware/pio.h"
#include "hardware/i2c.h"
#include "hardware/adc.h"
#include "octave_shift_reg_in.pio.h"
#include "octave_shift_reg_out.pio.h"
#include "config.h"

#define BASE_FREQ 150000000

#define I2C_ADDR_TS 0x20 // I2C address for the touch sensor
#define REG_ADDR_TS 0x00 // Register address for the touch sensor data

#define BASE_ADC_PIN 26
#define BASE_NOTE 25

#define MENU_INPUT_QUEUE_SIZE 512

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

// initialize adc pins
extern uint breath_sensor_adc_pin;
extern uint bite_sensor_adc_pin;
extern float conversion_factor;

extern bool usb_keyboard_input;
extern uint8_t usb_keyboard_data;

// state for keeping track of midi events
typedef struct MIDIInputEvent {
    uint8_t note;
    uint32_t breath_sens_val;
    uint32_t bite_sens_val;
    uint32_t extra_ctrl_sens_val;
    uint32_t vibrato;
    uint32_t pitch_bend;
    uint16_t timestamp;
} midi_input_event_t;

typedef struct MenuInputEvent {
    int8_t wheel;
    bool up;
    bool down;
    bool left;
    bool right;
    bool center;
} menu_input_event_t;

typedef struct MenuInputFIFO {
    menu_input_event_t fifo[MENU_INPUT_QUEUE_SIZE];
    int head;
    int tail;
    uint16_t size;
} menu_input_fifo_t;

void init_pios(void);
void deinit_pios(void);

void init_menu_inputs(void);
void deinit_menu_inputs(void);
bool menu_inputs_isempty(void);
bool menu_inputs_isfull(void);
menu_input_event_t get_menu_input(void);
void menu_inputs_process(void);

void init_adc_gpios(void);
float read_adc(int pin);

midi_input_event_t read_midi_inputs_process(uint32_t loopback_val);

#endif // INPUTS_H