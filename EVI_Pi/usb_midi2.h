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
#include "tusb.h"
#include "config.h"
#include "inputs.h"

#ifndef ITF_NUM_MIDI2
#define ITF_NUM_MIDI2 3
#endif

typedef struct midi_ctrl_mapping_t {
    uint8_t breath_ctrl;
    // uint8_t velocity; // will always be set by breath controller initial val
    uint8_t pressure;
    uint8_t portamento;
    uint8_t sustain;
    uint8_t mod_wheel;
    uint8_t filter;
    uint8_t foot_ctrl;
    uint8_t ch_volume;
    uint8_t exp_ctrl;
} midi_ctrl_mapping_t;

// State struct type to store most recent midi event and expression data
typedef struct MIDIState{
    // always in use
    bool     note_on;   // note on/off
    uint8_t  pitch;     // MIDI pitch (0-127, 0=rest)
    uint16_t velocity;  // 16-bit velocity (MIDI 2.0)
    uint32_t pitch_bend;// 32-bits pitch-bend + vibrato
    // typically used additional controllers
    uint32_t pressure;        // 32-bits pressure/aftertouch
    bool portamento_on;       // 32-bits portamento (on/off)
    uint32_t portamento_time; // 32-bits portamento (time)
    uint32_t mod_wheel;       // 32-bits modulation wheel
    // all the rest
    uint32_t breath_ctrl; // 32-bits breath controller
    bool sustain;         // sustain save as bool and translate to 0xFFFF/0x0000 when sending
    uint32_t filter;      // 32-bits filter cutoff
    uint32_t foot_ctrl;   // 32-bits foot controller
    uint32_t ch_volume;   // 32-bits channel volume
    uint32_t exp_ctrl;    // 32-bits expression controller
} midi_state_t;

extern midi_ctrl_mapping_t *midi_config;
extern midi_state_t midi_state;
extern bool midi_state_change;
extern char note_names[128][8];

// make private/static since not used outside midi_process
// // MIDI 2.0 message sending functions
// void send_note_on(uint8_t grp, uint8_t ch, uint8_t note, uint16_t vel16);
// void send_note_off(uint8_t grp, uint8_t ch, uint8_t note, uint16_t vel16);
// void send_cc(uint8_t grp, uint8_t ch, uint8_t cc, uint32_t val32);
// void send_program_change(uint8_t grp, uint8_t ch, uint8_t program, bool with_bank, uint8_t bank_msb, uint8_t bank_lsb);
// void send_pitch_bend(uint8_t grp, uint8_t ch, uint32_t pb32);
// void send_channel_pressure(uint8_t grp, uint8_t ch, uint32_t val32);
// void send_poly_pressure(uint8_t grp, uint8_t ch, uint8_t note, uint32_t val32);

void init_midi(void);
void midi_process(midi_input_event_t input);

#endif // USB_MIDI2_H