#ifndef EVI_PI_H
#define EVI_PI_H

#include <stdio.h>
#include <stdint.h>
#include <math.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/pio.h"
#include "hardware/i2c.h"

#define BASE_FREQ 150000000

#define BASE_NOTE 25

#define I2C_ADDR_TS 0x20 // I2C address for the touch sensor
#define REG_ADDR_TS 0x00 // Register address for the touch sensor data

#define MIDI_CABLE_NUM 0
#define MIDI_CHANNEL   0

#define MIDI_NOTE_ON_TH  0x10
#define MIDI_NOTE_OFF_TH 0x04

// input shift register
PIO pio_in;
uint sm_in;
uint offset_in;
// initialize pins with PIO
uint clk_out_pin;
uint ps_out_pin;
uint data_in_pin;

// output shift reg
PIO pio_out;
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


struct midi_state_t * midi_state;
uint8_t n;
uint8_t oct_data_in;
uint32_t octave;
uint8_t key4;

uint32_t i2c_cnt;
uint32_t keys_data_in;
uint32_t key_data;

int t0;
int t1;
int t_sum;
float delta_t;
int c;

uint32_t decode_gray_code(uint8_t input, bool touch_sensor) {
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

uint32_t decode_keys_lut(uint8_t input) {
    // Implement logic as switch to model a mux/lut
    switch (input) {
        case 0b01110000: return 18; // 567      - G
        case 0b01010000: return 17; // 57       - F#
        case 0b01110010: return 17; // 2567     - F#
        case 0b01010010: return 16; // 257      - F
        case 0b01100000: return 16; // 67       - F
        case 0b01110001: return 16; // 1567     - F
        case 0b01000000: return 15; // 7        - E
        case 0b01010001: return 15; // 157      - E
        case 0b01100010: return 15; // 267      - E
        case 0b01110100: return 15; // 3567     - E
        case 0b01110011: return 15; // 12567    - E
        case 0b00110000: return 14; // 56       - Eb
        case 0b01000010: return 14; // 27       - Eb
        case 0b01010100: return 14; // 357      - Eb
        case 0b01010011: return 14; // 1257     - Eb
        case 0b01100001: return 14; // 167      - Eb
        case 0b01110110: return 14; // 23567    - Eb
        case 0b00010000: return 13; // 5        - D
        case 0b00110010: return 13; // 256      - D
        case 0b01000001: return 13; // 17       - D
        case 0b01010110: return 13; // 235      - D
        case 0b01100100: return 13; // 367      - D
        case 0b01100011: return 13; // 1267     - D
        case 0b01110101: return 13; // 13567    - D
        case 0b01111000: return 13; // 4567     - D
        case 0b00010010: return 12; // 25       - C#
        case 0b00100000: return 12; // 6        - C#
        case 0b00110001: return 12; // 156      - C#
        case 0b01000100: return 12; // 37       - C#
        case 0b01000011: return 12; // 127      - C#
        case 0b01010101: return 12; // 1357     - C#
        case 0b01011000: return 12; // 457      - C#
        case 0b01100110: return 12; // 2367     - C#
        case 0b01110111: return 12; // 123567   - C#
        case 0b01111010: return 12; // 24567    - C#
        case 0b00000000: return 11; // 0        - C
        case 0b00010001: return 11; // 15       - C
        case 0b00100010: return 11; // 26       - C
        case 0b00110100: return 11; // 356      - C
        case 0b00110011: return 11; // 1256     - C
        case 0b01000110: return 11; // 237      - C
        case 0b01010111: return 11; // 12357    - C
        case 0b01011010: return 11; // 2457     - C
        case 0b01100101: return 11; // 1367     - C
        case 0b01101000: return 11; // 467      - C
        case 0b01111001: return 11; // 14567    - C
        case 0b00000010: return 10; // 2        - B
        case 0b00010100: return 10; // 35       - B
        case 0b00010011: return 10; // 125      - B
        case 0b00100001: return 10; // 16       - B
        case 0b00110110: return 10; // 2356     - B
        case 0b01000101: return 10; // 137      - B
        case 0b01001000: return 10; // 47       - B
        case 0b01011001: return 10; // 1457     - B
        case 0b01100111: return 10; // 12367    - B
        case 0b01101010: return 10; // 2467     - B
        case 0b01111100: return 10; // 34567    - B
        case 0b01111011: return 10; // 124567   - B
        case 0b00000001: return 9;  // 1        - Bb
        case 0b00010110: return 9;  // 235      - Bb
        case 0b00100100: return 9;  // 36       - Bb
        case 0b00100011: return 9;  // 126      - Bb
        case 0b00110101: return 9;  // 1356     - Bb
        case 0b00111000: return 9;  // 456      - Bb
        case 0b01000111: return 9;  // 1237     - Bb
        case 0b01001010: return 9;  // 247      - Bb
        case 0b01011100: return 9;  // 3457     - Bb
        case 0b01011011: return 9;  // 12457    - Bb
        case 0b01101001: return 9;  // 1467     - Bb
        case 0b01111110: return 9;  // 234567   - Bb
        case 0b00000100: return 8;  // 3        - A
        case 0b00000011: return 8;  // 12       - A
        case 0b00010101: return 8;  // 135      - A
        case 0b00011000: return 8;  // 45       - A
        case 0b00100110: return 8;  // 236      - A
        case 0b00110111: return 8;  // 12356    - A
        case 0b00111010: return 8;  // 2456     - A
        case 0b01001001: return 8;  // 147      - A
        case 0b01011110: return 8;  // 23457    - A
        case 0b01101100: return 8;  // 3467     - A
        case 0b01101011: return 8;  // 12467    - A
        case 0b01111101: return 8;  // 134567   - A
        case 0b00000110: return 7;  // 23       - Ab
        case 0b00010111: return 7;  // 1235     - Ab
        case 0b00011010: return 7;  // 245      - Ab
        case 0b00100101: return 7;  // 136      - Ab
        case 0b00101000: return 7;  // 46       - Ab
        case 0b00111001: return 7;  // 1456     - Ab
        case 0b01001100: return 7;  // 347      - Ab
        case 0b01001011: return 7;  // 1247     - Ab
        case 0b01011101: return 7;  // 13457    - Ab
        case 0b01101110: return 7;  // 23467    - Ab
        case 0b01111111: return 7;  // 1234567  - Ab
        case 0b00000101: return 6;  // 13       - G
        case 0b00001000: return 6;  // 4        - G
        case 0b00011001: return 6;  // 145      - G
        case 0b00100111: return 6;  // 1236     - G
        case 0b00101010: return 6;  // 246      - G
        case 0b00111100: return 6;  // 3456     - G
        case 0b00111011: return 6;  // 12456    - G
        case 0b01001110: return 6;  // 2347     - G
        case 0b01011111: return 6;  // 123457   - G
        case 0b01101101: return 6;  // 13467    - G
        case 0b00000111: return 5;  // 123      - F#
        case 0b00001010: return 5;  // 24       - F#
        case 0b00011100: return 5;  // 345      - F#
        case 0b00011011: return 5;  // 1245     - F#
        case 0b00101001: return 5;  // 146      - F#
        case 0b00111110: return 5;  // 23456    - F#
        case 0b01001101: return 5;  // 1347     - F#
        case 0b01101111: return 5;  // 123467   - F#
        case 0b00001001: return 4;  // 14       - F
        case 0b00011110: return 4;  // 2345     - F
        case 0b00101100: return 4;  // 346      - F
        case 0b00101011: return 4;  // 1246     - F
        case 0b00111101: return 4;  // 13456    - F
        case 0b01001111: return 4;  // 12347    - F
        case 0b00001100: return 3;  // 34       - E
        case 0b00001011: return 3;  // 124      - E
        case 0b00011101: return 3;  // 1345     - E
        case 0b00101110: return 3;  // 2346     - E
        case 0b00111111: return 3;  // 123456   - E
        case 0b00001110: return 2;  // 234      - Eb
        case 0b00011111: return 2;  // 12345    - Eb
        case 0b00101101: return 2;  // 1346     - Eb
        case 0b00001101: return 1;  // 134      - D
        case 0b00101111: return 1;  // 12346    - D
        case 0b00001111: return 0;  // 1234     - C#
        
        default: return 11; // default to 0
    }
}

uint32_t decode_keys_arithm(uint8_t input) {
    // implement logic arithmetically per bit
    uint8_t out = 11;
    // Based off EVI fingering chart
    // K1
    out = out - 2*(input & 0b00000001);
    // K2
    out = out - 1*((input & 0b00000010)>>1);
    // K3
    out = out - 3*((input & 0b00000100)>>2);
    // K4
    out = out - 5*((input & 0b00001000)>>3);
    // K5
    out = out + 2*((input & 0b00010000)>>4);
    // K6
    out = out + 1*((input & 0b00100000)>>5);
    // K7
    out = out + 4*((input & 0b01000000)>>6);
    return out;
}

const uint8_t note_seq[] = {
    0b01110000,
    0b01010000,
    0b01110010,
    0b01010010,
    0b01100000,
    0b01110001,
    0b01000000,
    0b01010001,
    0b01100010,
    0b01110100,
    0b01110011,
    0b00110000,
    0b01000010,
    0b01010100,
    0b01010011,
    0b01100001,
    0b01110110,
    0b00010000,
    0b00110010,
    0b01000001,
    0b01010110,
    0b01100100,
    0b01100011,
    0b01110101,
    0b01111000,
    0b00010010,
    0b00100000,
    0b00110001,
    0b01000100,
    0b01000011,
    0b01010101,
    0b01011000,
    0b01100110,
    0b01110111,
    0b01111010,
    0b00000000,
    0b00010001,
    0b00100010,
    0b00110100,
    0b00110011,
    0b01000110,
    0b01010111,
    0b01011010,
    0b01100101,
    0b01101000,
    0b01111001,
    0b00000010,
    0b00010100,
    0b00010011,
    0b00100001,
    0b00110110,
    0b01000101,
    0b01001000,
    0b01011001,
    0b01100111,
    0b01101010,
    0b01111100,
    0b01111011,
    0b00000001,
    0b00010110,
    0b00100100,
    0b00100011,
    0b00110101,
    0b00111000,
    0b01000111,
    0b01001010,
    0b01011100,
    0b01011011,
    0b01101001,
    0b01111110,
    0b00000100,
    0b00000011,
    0b00010101,
    0b00011000,
    0b00100110,
    0b00110111,
    0b00111010,
    0b01001001,
    0b01011110,
    0b01101100,
    0b01101011,
    0b01111101,
    0b00000110,
    0b00010111,
    0b00011010,
    0b00100101,
    0b00101000,
    0b00111001,
    0b01001100,
    0b01001011,
    0b01011101,
    0b01101110,
    0b01111111,
    0b00000101,
    0b00001000,
    0b00011001,
    0b00100111,
    0b00101010,
    0b00111100,
    0b00111011,
    0b01001110,
    0b01011111,
    0b01101101,
    0b00000111,
    0b00001010,
    0b00011100,
    0b00011011,
    0b00101001,
    0b00111110,
    0b01001101,
    0b01101111,
    0b00001001,
    0b00011110,
    0b00101100,
    0b00101011,
    0b00111101,
    0b01001111,
    0b00001100,
    0b00001011,
    0b00011101,
    0b00101110,
    0b00111111,
    0b00001110,
    0b00011111,
    0b00101101,
    0b00001101,
    0b00101111,
    0b00001111
};

const char *note_names[19] = {"C#","D","Eb","E","F","F#","G","Ab","A","Bb","B","C","C#","D","Eb","E","F","F#","G"};


typedef enum {
    MIDI_MISC_FN          = 0x0, // size: 1-3, Miscellaneous function codes. Reserved for future extensions.
    MIDI_CABLE_EVT        = 0x1, // size: 1-3, Cable events. Reserved for future extensions.
    MIDI_SYS_COMMON_2B    = 0x2, // size: 2, Two-byte System Common messages like MTC, SongSelect, etc.
    MIDI_SYS_COMMON_3B    = 0x3, // size: 3, Three-byte System Common messages like SPP, etc.
    MIDI_SYSEX_START      = 0x4, // size: 3, SysEx starts or continues
    MIDI_SYSEX_END_1B     = 0x5, // size: 1, Single-byte System Common Message or SysEx ends with following single byte.
    MIDI_SYSEX_END_2B     = 0x6, // size: 2, SysEx ends with following two bytes.
    MIDI_SYSEX_END_3B     = 0x7, // size: 3, SysEx ends with following three bytes.
    MIDI_NOTE_OFF         = 0x8, // size: 3, Note-off
    MIDI_NOTE_ON          = 0x9, // size: 3, Note-on
    MIDI_POLY_KEYPRESS    = 0xA, // size: 3, Poly-KeyPress
    MIDI_CONTROL_CHANGE   = 0xB, // size: 3, Control Change
    MIDI_PROGRAM_CHANGE   = 0xC, // size: 2, Program Change
    MIDI_CHANNEL_PRESSURE = 0xD, // size: 2, Channel Pressure
    MIDI_PITCH_BEND       = 0xE, // size: 3, PitchBend Change
    MIDI_SINGLE_BYTE      = 0xF  // size: 1, Single Byte
} midi_cin_t;

uint8_t midi_cin_size[16] = {
    0, // 0x0: Miscellaneous function codes. Reserved for future extensions.
    0, // 0x1: Cable events. Reserved for future extensions.
    2, // 0x2: Two-byte System Common messages like MTC, SongSelect, etc.
    3, // 0x3: Three-byte System Common messages like SPP, etc.
    3, // 0x4: SysEx starts or continues
    1, // 0x5: Single-byte System Common Message or SysEx ends with following single byte.
    2, // 0x6: SysEx ends with following two bytes.
    3, // 0x7: SysEx ends with following three bytes.
    3, // 0x8: Note-off
    3, // 0x9: Note-on
    3, // 0xA: Poly-KeyPress
    3, // 0xB: Control Change
    2, // 0xC: Program Change
    2, // 0xD: Channel Pressure
    3, // 0xE: PitchBend Change
    1, // 0xF: Single Byte
};

typedef enum {
    MIDI_MOD_WHEEL = 0x1, // Modulation Wheel
    MIDI_BREATH_CTRL = 0x2, // Breath Controller
    MIDI_PORT_TIME = 0x5, // Portamento Time
    MIDI_CH_VOLUME = 0x7, // Channel Volume
    MIDI_EXP_CTRL = 0xB, // Expression Controller
    MIDI_SUSTAIN_PEDAL = 0x40, // Sustain Pedal (on/off)
    MIDI_PORTAMENTO = 0x41, // Portamento (on/off)
    MIDI_PORT_CTRL = 0x54, // Portamento Control
    MIDI_ALL_SOUND_OFF = 0x78, // All Sound Off
    MIDI_RESET_ALL_CTRL = 0x79, // Reset All Controllers
    MIDI_MONO_ON = 0x7E, // Mono Mode On
    MIDI_POLY_ON = 0x7F // Poly Mode On
} midi_ctrlr_num_t;

struct midi_state_t {
    bool note_on;
    uint8_t note_val;
    uint8_t velocity;
    uint8_t vibrato_val;
    uint8_t pitch_bend_val;
    bool sustain;
    bool portamento_on;
    uint8_t portamento_val;
    bool mod_wheel_on;
    uint8_t mod_wheel_val;
};

uint8_t read_octave_shift_reg(PIO pio, uint sm, uint8_t n_reads) {
    // reads n times to clear fifo and returns most recent value
    uint8_t data_in_arr[n_reads];
    for (int i = 0; i < n_reads; i++) {
            data_in_arr[i] = pio_sm_get_blocking(pio, sm);
        }
    return data_in_arr[n_reads - 1]; // Return the most recent value
}

uint32_t read_i2c(uint8_t i2c_addr, uint8_t reg_addr, uint32_t data) {
    // Implement I2C read logic here
    return data; // Placeholder return value
}

uint8_t read_breath_sensor(uint8_t loopback_val) {
    // Read pressure sensor over I2C
    // Scale and offset to 0-127 for MIDI values
    return loopback_val; // Placeholder return value
}

uint8_t read_bite_sensor(uint8_t loopback_val) {
    // Second pressure sensor for bite pressure
    // Implement pressure sensor reading logic here
    return loopback_val; // Placeholder return value
}

uint8_t read_extra_controller(uint8_t loopback_val) {
    // read capaciance to digital converter over I2C
    // scale and offset to 0-127 for midi values
    return loopback_val; // Placeholder return value
}

uint8_t read_vibrato_sensor(uint8_t loopback_val) {
    // read capaciance to digital converter over I2C
    // scale and offset to 0-127 for midi values
    return loopback_val; // Placeholder return value
}

uint8_t read_pitch_bend_sensor(uint8_t loopback_val) {
    // read capaciance to digital converter over I2C
    // scale and offset to 0-127 for midi values
    return loopback_val; // Placeholder return value
}

#endif // EVI_PI_H