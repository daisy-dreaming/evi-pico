#include "EVI_Pi.h"
// #include <stdio.h>
// #include <math.h>

// #include "pico/stdlib.h"
// #include "pico/cyw43_arch.h"
#include "pico/time.h"
#include "hardware/structs/systick.h"
#include "hardware/sync.h"
// #include "hardware/pio.h"
// #include "hardware/i2c.h"
#include "hardware/adc.h"

#include "bsp/board_api.h"
#include "tusb.h"

#include "octave_shift_reg_in.pio.h"
#include "octave_shift_reg_out.pio.h"

// globals

// input shift register
PIO pio_in;
uint sm_in;
uint offset_in;
// initialize pins with PIO
uint clk_out_pin = 2;
uint ps_out_pin = 3;
uint data_in_pin = 4;
// output shift reg
PIO pio_out;
uint sm_out;
uint offset_out;
// initialize pins with PIO
uint clk_in_pin = 6;
uint ps_in_pin = 7;
uint data_out_pin = 8;
uint data0_in_pin = 10;
uint data1_in_pin = 11;
uint data2_in_pin = 12;
uint data3_in_pin = 13;

// PIO clk freq
float clk_div = 1.0f; //(float)BASE_FREQ / 10000.0f; // set clock to 10kHz for testing

uint32_t get_midi_note(uint8_t loopback_val) {
    // Read octave data
    uint8_t d_oct_in = read_octave_shift_reg(pio_in, sm_in, n);
    // Read touch (trumpet) keys
    uint32_t d_keys_in = read_i2c(I2C_ADDR_TS, REG_ADDR_TS, loopback_val);
    // octave touch bar (1st bit) OR with 4th (pinkie if I add it) key
    d_keys_in |= (d_oct_in & 0b0001) << 4;
    uint8_t d_sus_in = (d_keys_in & 0x100) >> 8; // 9th key is sustain
    // just take the 8 lsb for key data
    d_keys_in &= 0xFF;
    // Remove 1st bit since redundant, decode octave roller gray code
    d_oct_in = d_oct_in>>1;
    uint8_t n_oct = decode_gray_code(d_oct_in, false);
    printf("Octave input: 0x%01X, decoded: 0x%01X\n", d_oct_in, n_oct);
    uint32_t n_keys = decode_keys_lut(d_keys_in);
    const char * note = note_names[n_keys];
    uint32_t n_note = n_keys + 12*n_oct + BASE_NOTE; // shift octave to be above
    printf("octave input: 0b%03b, val: %d keys input: 0b%07b, val: %d\n", d_oct_in, n_oct, d_keys_in, n_keys);
    printf("note: %s%d, val: %d\n",note,n_oct + 1 + (n_keys+1)/12,n_note);
    return n_note;
}

void read_inputs_process(struct midi_state_t * midi_state, uint8_t loopback_val) {
    struct midi_state_t midi_state_in;
    midi_state->note_val = get_midi_note(loopback_val);
    midi_state->velocity = read_breath_sensor(0xFF); // Full velocity
    if (midi_state->velocity > MIDI_NOTE_ON_TH) {
        midi_state->note_on = true;
    }
    else if (midi_state->velocity < MIDI_NOTE_OFF_TH) {
        midi_state->note_on = false;
    }
    midi_state->portamento_val = read_bite_sensor(0x00);
    if (midi_state->portamento_val > 0) {
        midi_state->portamento_on = true;
    }
    else {
        midi_state->portamento_on = false;
    }
    midi_state->vibrato_val = read_vibrato_sensor(0x00);
    midi_state->pitch_bend_val = read_pitch_bend_sensor(0x40);

}

void midi_process(uint32_t note_in, uint32_t * note_state) {
    // The MIDI interface always creates input and output port/jack descriptors
    // regardless of these being used or not. Therefore incoming traffic should be read
    // (possibly just discarded) to avoid the sender blocking in IO
    while (tud_midi_available()) {
        uint8_t packet[4];
        tud_midi_packet_read(packet);
    }

    // Send Note On for current position at full velocity (127) on channel 1.
    uint8_t note_on[3] = { MIDI_NOTE_ON << 4 | MIDI_CHANNEL, note_in, 127 };
    tud_midi_stream_write(MIDI_CABLE_NUM, note_on, 3);

    // Send Note Off for previous note.
    uint8_t note_off[3] = { MIDI_NOTE_OFF << 4 | MIDI_CHANNEL, note_in, 0};
    tud_midi_stream_write(MIDI_CABLE_NUM, note_off, 3);

}

int main()
{
    // stdio init for logging (printf) and input (getchar)
    stdio_init_all();
    // adc init
    adc_init();
    // usb init
    board_init();
    // init device stack on configured roothub port
    tusb_rhport_init_t dev_init = {
        .role = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_AUTO
    };
    tusb_init(BOARD_TUD_RHPORT, &dev_init);
    board_init_after_tusb();

    // PIO initialization

    // Output shift reg simulation (loopback test)

    
    bool success = pio_claim_free_sm_and_add_program_for_gpio_range(&octave_shift_reg_in_program, &pio_in, &sm_in, &offset_in, clk_out_pin, 3, true);
    hard_assert(success);
    octave_shift_reg_in_program_init(pio_in, sm_in, offset_in, clk_out_pin, clk_div);
    printf("Loaded program at %d\n", offset_in);

    
    success = pio_claim_free_sm_and_add_program_for_gpio_range(&octave_shift_reg_out_program, &pio_out, &sm_out, &offset_out, clk_in_pin, 8, true);
    hard_assert(success);
    octave_shift_reg_out_program_init(pio_out, sm_out, offset_out, clk_in_pin, clk_div);
    printf("Loaded program at %d\n", offset_out);

    // I2C initialization
    // placeholder for later
    // will use i2c touch sensor array for keys and other sensors
    
    // initialize adc pin
    // uint adc_pin = 26;
    // const float conversion_factor = 3.3f / (1 << 12); // 12-bit ADC, assume 3.3V max
    // adc_gpio_init(adc_pin);
    // adc_select_input(adc_pin - 26);
    // uint16_t adc_value;
    // float adc_voltage;

    // uint8_t data = 0;
    // uint32_t data_out = 0;
    // uint32_t data_in_arr[n], time[n];
    // uint32_t data_and, data_or;
    // uint32_t data_out_readback[n];
    // uint32_t D_par_in[4];
    // uint8_t  D_parallel_in;

    struct midi_state_t * midi_state;

    int n = 5; // read 4 times to clear fifo, then once more for recent data
    uint8_t oct_data_in = 0;
    uint32_t octave;
    uint8_t key4;

    uint32_t i2c_cnt = 0; // counter for i2c data for indexing trumpet keys
    uint32_t keys_data_in;
    uint32_t key_data;
    uint8_t l = 50;
    const char *note;

    uint32_t note_data;
    int t0 = 0;
    int t1 = 0;
    int t_sum;
    float delta_t = 0.0f;

    int c;
    c = getchar(); // wait for initial key press to start test
    while (getchar_timeout_us(0) == PICO_ERROR_TIMEOUT) {
        read_inputs_process(midi_state, 0x07);

        i2c_cnt++;
        i2c_cnt %= 0b10000000;
        sleep_ms(100);
    }

    // This will free resources and unload our program
    pio_remove_program_and_unclaim_sm(&octave_shift_reg_in_program, pio_in, sm_in, offset_in);
    pio_remove_program_and_unclaim_sm(&octave_shift_reg_out_program, pio_out, sm_out, offset_out);
}
