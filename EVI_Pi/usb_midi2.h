/*
 * The MIT License (MIT)
 *
 * Copyright (c) 2026 Saulo Verissimo
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#ifndef USB_MIDI2_H
#define USB_MIDI2_H

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "bsp/board_api.h"
#include "tusb.h"
#include "class/midi/midi2_device.h"

#ifndef ITF_NUM_MIDI2
#define ITF_NUM_MIDI2 3
#endif

// MIDI 2.0 message sending functions
void send_note_on(uint8_t grp, uint8_t ch, uint8_t note, uint16_t vel16);
void send_note_off(uint8_t grp, uint8_t ch, uint8_t note, uint16_t vel16);
void send_cc(uint8_t grp, uint8_t ch, uint8_t cc, uint32_t val32);
void send_program_change(uint8_t grp, uint8_t ch, uint8_t program, bool with_bank, uint8_t bank_msb, uint8_t bank_lsb);
void send_pitch_bend(uint8_t grp, uint8_t ch, uint32_t pb32);
void send_channel_pressure(uint8_t grp, uint8_t ch, uint32_t val32);
void send_poly_pressure(uint8_t grp, uint8_t ch, uint8_t note, uint32_t val32);

//--------------------------------------------------------------------+
// Note Data
//--------------------------------------------------------------------+

// Extended note event with MIDI 2.0 expression data
typedef struct midi2_note_t{
    uint8_t  pitch;       // MIDI pitch (0-127, 0=rest)
    uint16_t velocity;    // 16-bit velocity (MIDI 2.0)
    uint32_t pressure;    // 32-bit aftertouch (0 = none)
    uint32_t pitch_bend;  // 32-bit pitch bend (0 = none, for vibrato/ornaments)
    uint32_t timestamp;   // Duration in ms
};

typedef struct midi_state_t {
    struct midi2_note_t note;
    bool     note_on;
    uint8_t  breath_ctrl_fn;
    uint8_t  bite_ctrl_fn;
    uint8_t  extra_ctrl_fn;
    uint32_t breath_ctrl_val;
    uint32_t bite_ctrl_val;
    uint32_t extra_ctrl_val;
};

// 16-bit velocity (MIDI 2.0): values that have NO 7-bit equivalent.
// MIDI 1.0 can only express 128 levels (0x0000, 0x0200, 0x0400 ... 0xFE00).
// These use the full 16-bit range to prove genuine MIDI 2.0 resolution.
#define V_PPP   0x0A3D   //  2621 - between MIDI1 vel 5 and 6
#define V_PP    0x1C71   //  7281 - between MIDI1 vel 14 and 15
#define V_P     0x3219   // 12825 - between MIDI1 vel 24 and 25
#define V_MP    0x4F5C   // 20316 - between MIDI1 vel 39 and 40
#define V_MF    0x6E93   // 28307 - between MIDI1 vel 55 and 56
#define V_F     0x8DA5   // 36261 - between MIDI1 vel 70 and 71
#define V_FF    0xAC37   // 44087 - between MIDI1 vel 85 and 86
#define V_FFF   0xDEB8   // 57016 - between MIDI1 vel 111 and 112

void midi_process(struct midi_state_t midi_in, struct midi_state_t * midi_state);

#endif // USB_MIDI2_H