#include "inputs.h"

// input shift register
PIO pio_in;
uint sm_in;
uint offset_in;
// input PIO pins
uint clk_out_pin = 2;
uint ps_out_pin = 3;
uint data_in_pin = 4;
// output shift reg
PIO pio_out;
uint sm_out;
uint offset_out;
// output PIO pins
uint clk_in_pin = 6;
uint ps_in_pin = 7;
uint data_out_pin = 8;
uint data0_in_pin = 10;
uint data1_in_pin = 11;
uint data2_in_pin = 12;
uint data3_in_pin = 13;
// PIO clk freq
float clk_div = 1.0f; //(float)BASE_FREQ / 10000.0f; // set clock to 10kHz for testing

static inline uint32_t decode_gray_code(uint8_t input, bool touch_sensor) {
    // Implement logic as switch to model a mux/lut
    switch (input) {
        case 0b000: return 0b000; // 0
        case 0b001: return 0b001; // 1
        case 0b011: return 0b010; // 2
        case 0b010: return 0b011; // 3
        case 0b110: return 0b100; // 4
        case 0b111: return 0b101; // 5
        case 0b101: return 0b110; // 6
        case 0b100: return 0b111; // 7
        default:    return 0b100; // default case: 4 to be in middle octave
    }
}

static inline uint32_t get_midi_note(uint8_t loopback_val) {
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

struct midi_state_t read_inputs_process(uint8_t loopback_val) {
    struct midi_state_t midi_state_in;
    // read octave and keys, decode to midi note value
    midi_state_in.note_val = get_midi_note(loopback_val);
    // velocity, histeresis for note on/off
    midi_state_in.velocity = read_breath_sensor(0xFF); // Full velocity
    if (midi_state_in.velocity > MIDI_NOTE_ON_TH) {
        midi_state_in.note_on = true;
    }
    else if (midi_state_in.velocity < MIDI_NOTE_OFF_TH) {
        midi_state_in.note_on = false;
    }
    // portamento
    midi_state_in.portamento_val = read_bite_sensor(0x00);
    if (midi_state_in.portamento_val > 0) {
        midi_state_in.portamento_on = true;
    }
    else {
        midi_state_in.portamento_on = false;
    }
    // vibrato and pitch bend
    midi_state_in.vibrato_val = read_vibrato_sensor(0x00);
    midi_state_in.pitch_bend_val = read_pitch_bend_sensor(0x40);
    switch (MIDI_EXTRA_CTRL_FN) {
        case MIDI_MOD_WHEEL:
            midi_state_in.mod_wheel_val = read_extra_controller(0x00);
            midi_state_in.mod_wheel_on = (midi_state_in.mod_wheel_val > 0) ? true : false;
            break;
        case MIDI_FOOT_CTRL:
            midi_state_in.extra_ctrl_val = read_extra_controller(0x00);
            break;
        case MIDI_SUSTAIN_PEDAL:
            midi_state_in.extra_ctrl_val = read_extra_controller(0x00);
            midi_state_in.sustain = (midi_state_in.extra_ctrl_val > MIDI_SUS_TH) ? true : false;
            break;
        case MIDI_SOUND_CTRL_5:
            midi_state_in.extra_ctrl_val = read_extra_controller(0x00);
            break;
        default:
            midi_state_in.extra_ctrl_val = read_extra_controller(0x00);
            break;
    }
    return midi_state_in;
}