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

#include "usb_midi2.h"


//--------------------------------------------------------------------+
// Tiny-usb MIDI 2.0 UMP implementation
//--------------------------------------------------------------------+

// private/static constants


//--------------------------------------------------------------------+
// MIDI 2.0 UMP Message Type Constants (M2-104-UM, Section 4)
//--------------------------------------------------------------------+
// Message Type (MT) occupies bits 31-28 of Word 0
#define UMP_MT_UTILITY        0x00000000  // 32-bit:  Utility (NOOP, JR Clock, JR Timestamp)
#define UMP_MT_SYSTEM          0x10000000  // 32-bit:  System Common / Real Time
#define UMP_MT_MIDI1_CV        0x20000000  // 32-bit:  MIDI 1.0 Channel Voice
#define UMP_MT_DATA64          0x30000000  // 64-bit:  Data (SysEx 7-bit)
#define UMP_MT_MIDI2_CV        0x40000000  // 64-bit:  MIDI 2.0 Channel Voice
#define UMP_MT_DATA128         0x50000000  // 128-bit: Data (SysEx 8-bit)

// MIDI 2.0 Channel Voice status (bits 23-20 of Word 0)
#define UMP_STATUS_NOTE_OFF       0x00800000
#define UMP_STATUS_NOTE_ON        0x00900000
#define UMP_STATUS_POLY_PRESSURE  0x00A00000
#define UMP_STATUS_CC             0x00B00000
#define UMP_STATUS_PROGRAM        0x00C00000
#define UMP_STATUS_CHAN_PRESSURE  0x00D00000
#define UMP_STATUS_PITCH_BEND     0x00E00000
#define UMP_STATUS_PN_MGMT        0x00F00000  // Per-Note Management

// Note Attribute Types (MIDI 2.0 spec, Section 4.2.6)
#define UMP_ATTR_NONE             0x00
#define UMP_ATTR_MANUFACTURER     0x01
#define UMP_ATTR_PROFILE          0x02
#define UMP_ATTR_PITCH_7_9        0x03  // Pitch 7.9 format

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

//--------------------------------------------------------------------+
// MIDI 2.0 UMP Builders - Full Spec Coverage
//--------------------------------------------------------------------+

// Helper: send a 64-bit UMP (2 words)
static inline void ump_send_64(uint32_t w0, uint32_t w1) {
    uint32_t words[2] = { w0, w1 };
    tud_midi2_ump_write(words, 2);
}

// Helper: send a 32-bit UMP (1 word)
static inline void ump_send_32(uint32_t w0) {
    tud_midi2_ump_write(&w0, 1);
}

// -- Utility Messages (MT=0x0, 32-bit) --

static inline void ump_jr_timestamp(uint16_t timestamp) {
    // Word 0: [MT(0x0) | Group(0) | Status(0x0020) | Timestamp(16-bit)]
    ump_send_32(UMP_MT_UTILITY | 0x00200000 | (uint32_t)timestamp);
}

// -- MIDI 2.0 Channel Voice: Note On (MT=0x4, 64-bit) --
// Word 0: [MT(4):Group(4):Status(4):Channel(4):NoteNumber(8):AttrType(8)]
// Word 1: [Velocity(16):Attribute(16)]
static inline void ump_note_on(uint8_t group, uint8_t channel,
                                    uint8_t pitch, uint16_t velocity,
                                    uint8_t attr_type, uint16_t attr_val) {
    uint32_t w0 = UMP_MT_MIDI2_CV | ((uint32_t)(group & 0x0F) << 24)
                | UMP_STATUS_NOTE_ON | ((uint32_t)(channel & 0x0F) << 16)
                | ((uint32_t)(pitch & 0x7F) << 8)
                | (uint32_t)(attr_type & 0xFF);
    uint32_t w1 = ((uint32_t)(velocity & 0xFFFF) << 16)
                | (uint32_t)(attr_val & 0xFFFF);
    ump_send_64(w0, w1);
}

// -- MIDI 2.0 Channel Voice: Note Off (MT=0x4, 64-bit) --
static inline void ump_note_off(uint8_t group, uint8_t channel,
                                    uint8_t pitch, uint16_t velocity,
                                    uint8_t attr_type, uint16_t attr_val) {
    uint32_t w0 = UMP_MT_MIDI2_CV | ((uint32_t)(group & 0x0F) << 24)
                | UMP_STATUS_NOTE_OFF | ((uint32_t)(channel & 0x0F) << 16)
                | ((uint32_t)(pitch & 0x7F) << 8)
                | (uint32_t)(attr_type & 0xFF);
    uint32_t w1 = ((uint32_t)(velocity & 0xFFFF) << 16)
                | (uint32_t)(attr_val & 0xFFFF);
    ump_send_64(w0, w1);
}

// -- MIDI 2.0 Channel Voice: Control Change (MT=0x4, 64-bit) --
// Word 0: [MT(4):Group(4):Status(0xB):Channel(4):Index(8):Reserved(8)]
// Word 1: [Data(32)] -- full 32-bit CC resolution (vs 7-bit MIDI 1.0)
static inline void ump_cc(uint8_t group, uint8_t channel,
                            uint8_t index, uint32_t value) {
    uint32_t w0 = UMP_MT_MIDI2_CV | ((uint32_t)(group & 0x0F) << 24)
                | UMP_STATUS_CC | ((uint32_t)(channel & 0x0F) << 16)
                | ((uint32_t)(index & 0x7F) << 8);
    ump_send_64(w0, value);
}

// -- MIDI 2.0 Channel Voice: Program Change (MT=0x4, 64-bit) --
// Word 0: [MT(4):Group(4):Status(0xC):Channel(4):Reserved(8):OptionFlags(8)]
// Word 1: [Program(8):Reserved(8):BankMSB(8):BankLSB(8)]
// OptionFlags bit 0 = Bank Valid
static inline void ump_program_change(uint8_t group, uint8_t channel,
                                        uint8_t program, bool bank_valid,
                                        uint8_t bank_msb, uint8_t bank_lsb) {
    uint8_t flags = bank_valid ? 0x01 : 0x00;
    uint32_t w0 = UMP_MT_MIDI2_CV | ((uint32_t)(group & 0x0F) << 24)
                | UMP_STATUS_PROGRAM | ((uint32_t)(channel & 0x0F) << 16)
                | (uint32_t)flags;
    uint32_t w1 = ((uint32_t)program << 24)
                | ((uint32_t)bank_msb << 8)
                | (uint32_t)bank_lsb;
    ump_send_64(w0, w1);
}

// -- MIDI 2.0 Channel Voice: Pitch Bend (MT=0x4, 64-bit) --
// Word 0: [MT(4):Group(4):Status(0xE):Channel(4):Reserved(16)]
// Word 1: [PitchBend(32)] -- full 32-bit (vs 14-bit MIDI 1.0!)
//   0x80000000 = center, 0x00000000 = min, 0xFFFFFFFF = max
static inline void ump_pitch_bend(uint8_t group, uint8_t channel, uint32_t value) {
    uint32_t w0 = UMP_MT_MIDI2_CV | ((uint32_t)(group & 0x0F) << 24)
                | UMP_STATUS_PITCH_BEND | ((uint32_t)(channel & 0x0F) << 16);
    ump_send_64(w0, value);
}

// -- MIDI 2.0 Channel Voice: Channel Pressure / Aftertouch (MT=0x4, 64-bit) --
// Word 0: [MT(4):Group(4):Status(0xD):Channel(4):Reserved(16)]
// Word 1: [Pressure(32)] -- full 32-bit (vs 7-bit MIDI 1.0)
static inline void ump_channel_pressure(uint8_t group, uint8_t channel, uint32_t pressure) {
    uint32_t w0 = UMP_MT_MIDI2_CV | ((uint32_t)(group & 0x0F) << 24)
                | UMP_STATUS_CHAN_PRESSURE | ((uint32_t)(channel & 0x0F) << 16);
    ump_send_64(w0, pressure);
}

// -- MIDI 2.0 Channel Voice: Poly Pressure / Per-Note Aftertouch --
// Word 0: [MT(4):Group(4):Status(0xA):Channel(4):NoteNumber(8):Reserved(8)]
// Word 1: [Pressure(32)]
static inline void ump_poly_pressure(uint8_t group, uint8_t channel,
                                        uint8_t pitch, uint32_t pressure) {
    uint32_t w0 = UMP_MT_MIDI2_CV | ((uint32_t)(group & 0x0F) << 24)
                | UMP_STATUS_POLY_PRESSURE | ((uint32_t)(channel & 0x0F) << 16)
                | ((uint32_t)(pitch & 0x7F) << 8);
    ump_send_64(w0, pressure);
}

// -- MIDI 2.0 Channel Voice: Per-Note Management (MT=0x4, 64-bit) --
// Exclusive to MIDI 2.0: controls per-note behavior
// Word 0: [MT(4):Group(4):Status(0xF):Channel(4):NoteNumber(8):Flags(8)]
// Word 1: Reserved
// Flags bit 1 = Reset (S), bit 0 = Detach (D)
static inline void ump_per_note_mgmt(uint8_t group, uint8_t channel,
                                        uint8_t pitch, bool detach,
                                        bool reset) {
    uint8_t flags = (reset ? 0x02 : 0x00) | (detach ? 0x01 : 0x00);
    uint32_t w0 = UMP_MT_MIDI2_CV | ((uint32_t)(group & 0x0F) << 24)
                | UMP_STATUS_PN_MGMT | ((uint32_t)(channel & 0x0F) << 16)
                | ((uint32_t)(pitch & 0x7F) << 8)
                | (uint32_t)flags;
    ump_send_64(w0, 0x00000000);
}

//--------------------------------------------------------------------+
// MIDI 1.0 Channel Voice Builders (UMP MT 0x2, 32-bit)
//--------------------------------------------------------------------+
// Used on Alt 1 when negotiated protocol is MIDI 1.0.
// Word layout: [MT(0x2) | Group(4b) | Status(8b) | Data1(8b) | Data2(8b)]
//   Status nibbles: 0x8=NoteOff, 0x9=NoteOn, 0xA=PolyPress, 0xB=CC,
//                   0xC=ProgChg, 0xD=ChanPress, 0xE=PitchBend.

static inline void ump_midi1_send(uint8_t group, uint8_t status,
                                    uint8_t data1, uint8_t data2) {
    uint32_t w = UMP_MT_MIDI1_CV
                | ((uint32_t)(group & 0x0F) << 24)
                | ((uint32_t)status << 16)
                | ((uint32_t)data1 << 8)
                | (uint32_t)data2;
    ump_send_32(w);
}

static inline void ump_midi1_note_on(uint8_t group, uint8_t channel,
                                        uint8_t note, uint8_t vel7) {
    ump_midi1_send(group, 0x90 | (channel & 0x0F), note & 0x7F, vel7 & 0x7F);
}

static inline void ump_midi1_note_off(uint8_t group, uint8_t channel,
                                        uint8_t note, uint8_t vel7) {
    ump_midi1_send(group, 0x80 | (channel & 0x0F), note & 0x7F, vel7 & 0x7F);
}

static inline void ump_midi1_cc(uint8_t group, uint8_t channel,
                                    uint8_t cc, uint8_t val7) {
    ump_midi1_send(group, 0xB0 | (channel & 0x0F), cc & 0x7F, val7 & 0x7F);
}

static inline void ump_midi1_program(uint8_t group, uint8_t channel,
                                        uint8_t program) {
    ump_midi1_send(group, 0xC0 | (channel & 0x0F), program & 0x7F, 0);
}

static inline void ump_midi1_pitch_bend(uint8_t group, uint8_t channel,
                                            uint16_t value14) {
    // 14-bit pitch bend: LSB first, then MSB. Center = 0x2000.
    ump_midi1_send(group, 0xE0 | (channel & 0x0F),
                    (uint8_t)(value14 & 0x7F),
                    (uint8_t)((value14 >> 7) & 0x7F));
}

static inline void ump_midi1_channel_pressure(uint8_t group, uint8_t channel,
                                                uint8_t val7) {
    ump_midi1_send(group, 0xD0 | (channel & 0x0F), val7 & 0x7F, 0);
}

static inline void ump_midi1_poly_pressure(uint8_t group, uint8_t channel,
                                                uint8_t note, uint8_t val7) {
    ump_midi1_send(group, 0xA0 | (channel & 0x0F), note & 0x7F, val7 & 0x7F);
}

//--------------------------------------------------------------------+
// USB-MIDI 1.0 32-bit Event Packet Builders (Alt 0 transport)
//--------------------------------------------------------------------+
// Used on Alt 0 (USB-MIDI 1.0). Each packet is 4 raw bytes:
//   [(Cable << 4) | CIN] [Status] [Data1] [Data2]
// CIN = Code Index Number. See USB-MIDI 1.0 spec Section 4.

static inline void midi1_pkt_send(uint8_t cable, uint8_t cin,
                                    uint8_t status, uint8_t data1,
                                    uint8_t data2) {
    uint8_t packet[4] = {
        (uint8_t)(((cable & 0x0F) << 4) | (cin & 0x0F)),
        status, data1, data2
    };
    (void) tud_midi2_packet_write(packet, 1);
}

static inline void midi1_pkt_note_on(uint8_t cable, uint8_t channel,
                                       uint8_t note, uint8_t vel7) {
    midi1_pkt_send(cable, 0x9, 0x90 | (channel & 0x0F),
                    note & 0x7F, vel7 & 0x7F);
}

static inline void midi1_pkt_note_off(uint8_t cable, uint8_t channel,
                                        uint8_t note, uint8_t vel7) {
    midi1_pkt_send(cable, 0x8, 0x80 | (channel & 0x0F),
                    note & 0x7F, vel7 & 0x7F);
}

static inline void midi1_pkt_cc(uint8_t cable, uint8_t channel,
                                  uint8_t cc, uint8_t val7) {
    midi1_pkt_send(cable, 0xB, 0xB0 | (channel & 0x0F),
                    cc & 0x7F, val7 & 0x7F);
}

static inline void midi1_pkt_program(uint8_t cable, uint8_t channel,
                                       uint8_t program) {
    midi1_pkt_send(cable, 0xC, 0xC0 | (channel & 0x0F),
                    program & 0x7F, 0);
}

static inline void midi1_pkt_pitch_bend(uint8_t cable, uint8_t channel,
                                          uint16_t value14) {
    midi1_pkt_send(cable, 0xE, 0xE0 | (channel & 0x0F),
                    (uint8_t)(value14 & 0x7F),
                    (uint8_t)((value14 >> 7) & 0x7F));
}

static inline void midi1_pkt_channel_pressure(uint8_t cable, uint8_t channel,
                                                uint8_t val7) {
    midi1_pkt_send(cable, 0xD, 0xD0 | (channel & 0x0F), val7 & 0x7F, 0);
}

static inline void midi1_pkt_poly_pressure(uint8_t cable, uint8_t channel,
                                            uint8_t note, uint8_t val7) {
    midi1_pkt_send(cable, 0xA, 0xA0 | (channel & 0x0F),
                    note & 0x7F, val7 & 0x7F);
}

//--------------------------------------------------------------------+
// Scaling Helpers (MIDI 2.0 ↔ MIDI 1.0)
//--------------------------------------------------------------------+
static inline uint8_t  scale_vel16_to_vel7(uint16_t v16)  { return (uint8_t)(v16 >> 9); }
static inline uint8_t  scale_val32_to_val7(uint32_t v32)  { return (uint8_t)(v32 >> 25); }
static inline uint16_t scale_val32_to_val16(uint32_t v32) { return (uint16_t)(v32 >> 16); }
static inline uint16_t scale_pb32_to_pb14(uint32_t pb32)  { return (uint16_t)(pb32 >> 18); }

//--------------------------------------------------------------------+
// Dispatch Layer - Transport + Protocol Fallback
//--------------------------------------------------------------------+
// Follows the same idea as the UAC examples (`tud_descriptor_configuration_cb`
// returning UAC1 or UAC2 based on bus speed): pick the path that matches the
// state the host put us in. Here the decision is made per message because
// MIDI 2.0 advertises both alts in a single config descriptor; the host
// selects via SetInterface and UMP Stream protocol negotiation.

static inline void send_note_on(uint8_t grp, uint8_t ch, uint8_t note, uint16_t vel16) {
    uint8_t alt = tud_midi2_alt_setting();
    if (alt == 0) {
        midi1_pkt_note_on(grp, ch, note, scale_vel16_to_vel7(vel16));
    } else if (tud_midi2_protocol() == MIDI_PROTOCOL_MIDI1) {
        ump_midi1_note_on(grp, ch, note, scale_vel16_to_vel7(vel16));
    } else {
        ump_note_on(grp, ch, note, vel16, UMP_ATTR_NONE, 0);
    }
}

static inline void send_note_off(uint8_t grp, uint8_t ch, uint8_t note, uint16_t vel16) {
    uint8_t alt = tud_midi2_alt_setting();
    if (alt == 0) {
        midi1_pkt_note_off(grp, ch, note, scale_vel16_to_vel7(vel16));
    } else if (tud_midi2_protocol() == MIDI_PROTOCOL_MIDI1) {
        ump_midi1_note_off(grp, ch, note, scale_vel16_to_vel7(vel16));
    } else {
        ump_note_off(grp, ch, note, vel16, UMP_ATTR_NONE, 0);
    }
}

static inline void send_cc(uint8_t grp, uint8_t ch, uint8_t cc, uint32_t val32) {
    uint8_t alt = tud_midi2_alt_setting();
    if (alt == 0) {
        // send lsb on cc+32 if in 0-31 range
        if (cc < 32) {
            midi1_pkt_cc(grp, ch, cc, scale_val32_to_val7(val32));
            midi1_pkt_cc(grp, ch, cc+32, scale_val32_to_val7(val32 << 8));
        }
        else {
            midi1_pkt_cc(grp, ch, cc, scale_val32_to_val7(val32));
        }
    } else if (tud_midi2_protocol() == MIDI_PROTOCOL_MIDI1) {
        // send lsb on cc+32 if in 0-31 range
        if (cc < 32) {
            ump_midi1_cc(grp, ch, cc, scale_val32_to_val7(val32));
            ump_midi1_cc(grp, ch, cc+32, scale_val32_to_val7(val32 << 8));
        }
        else {
            ump_midi1_cc(grp, ch, cc, scale_val32_to_val7(val32));
        }
    } else {
        ump_cc(grp, ch, cc, val32);
    }
}

static inline void send_program_change(uint8_t grp, uint8_t ch, uint8_t program,
                                    bool with_bank, uint8_t bank_msb,
                                    uint8_t bank_lsb) {
    uint8_t alt = tud_midi2_alt_setting();
    if (alt == 0) {
        if (with_bank) {
        midi1_pkt_cc(grp, ch, 0x00, bank_msb);
        midi1_pkt_cc(grp, ch, 0x20, bank_lsb);
        }
        midi1_pkt_program(grp, ch, program);
    } 
    else if (tud_midi2_protocol() == MIDI_PROTOCOL_MIDI1) {
        if (with_bank) {
        ump_midi1_cc(grp, ch, 0x00, bank_msb);
        ump_midi1_cc(grp, ch, 0x20, bank_lsb);
        }
        ump_midi1_program(grp, ch, program);
    } 
    else {
        ump_program_change(grp, ch, program, with_bank, bank_msb, bank_lsb);
    }
}

static inline void send_pitch_bend(uint8_t grp, uint8_t ch, uint32_t pb32) {
    uint8_t alt = tud_midi2_alt_setting();
    if (alt == 0) {
        midi1_pkt_pitch_bend(grp, ch, scale_pb32_to_pb14(pb32));
    } 
    else if (tud_midi2_protocol() == MIDI_PROTOCOL_MIDI1) {
        ump_midi1_pitch_bend(grp, ch, scale_pb32_to_pb14(pb32));
    } 
    else {
        ump_pitch_bend(grp, ch, pb32);
    }
}

static inline void send_channel_pressure(uint8_t grp, uint8_t ch, uint32_t val32) {
    uint8_t alt = tud_midi2_alt_setting();
    if (alt == 0) {
        midi1_pkt_channel_pressure(grp, ch, scale_val32_to_val7(val32));
    } else if (tud_midi2_protocol() == MIDI_PROTOCOL_MIDI1) {
        ump_midi1_channel_pressure(grp, ch, scale_val32_to_val7(val32));
    } else {
        ump_channel_pressure(grp, ch, val32);
    }
}

static inline void send_poly_pressure(uint8_t grp, uint8_t ch, uint8_t note,
                                uint32_t val32) {
  uint8_t alt = tud_midi2_alt_setting();
  if (alt == 0) {
    midi1_pkt_poly_pressure(grp, ch, note, scale_val32_to_val7(val32));
  } else if (tud_midi2_protocol() == MIDI_PROTOCOL_MIDI1) {
    ump_midi1_poly_pressure(grp, ch, note, scale_val32_to_val7(val32));
  } else {
    ump_poly_pressure(grp, ch, note, val32);
  }
}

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

//--------------------------------------------------------------------+
// MIDI 2.0 Device Callbacks (override weak stubs from middleware)
//--------------------------------------------------------------------+

void tud_midi2_rx_cb(uint8_t itf) {
    // Drain the RX FIFO in a loop until empty. Leaving words in the FIFO
    // across callbacks can prevent subsequent bulk OUT transfers from landing.
    uint32_t words[8];
    uint32_t n;
    while ((n = tud_midi2_n_ump_read(itf, words, TU_ARRAY_SIZE(words))) > 0) {
        (void) n;
    }
}

// Reset midi state and re-send setup when host switches alt setting or
// renegotiates the UMP Stream protocol.
void tud_midi2_set_itf_cb(uint8_t itf, uint8_t alt) {
    (void)itf;
    printf("[ALT] Host selected alt=%u\r\n", (unsigned)alt);
    // resend setup/initialization
    init_midi();
}

// static inline uint32_t cents_to_pitch_bend(int16_t cents) {
//     if (cents == 0) return 0x80000000;
//     // Scale: 200 cents = full range (0x7FFFFFFF deviation from center)
//     int32_t offset = (int32_t)(((int64_t)cents * 0x7FFFFFFF) / 200);
//     return (uint32_t)((int32_t)0x80000000 + offset);
// }

//--------------------------------------------------------------------+
// Midi process functions
//--------------------------------------------------------------------+

typedef enum {
    MIDI_MOD_WHEEL  = 0x1,  // Modulation Wheel
    MIDI_BREATH_CTRL = 0x2, // Breath Controller
    MIDI_FOOT_CTRL  = 0x4,  // Foot Controller
    MIDI_PORT_TIME  = 0x5,  // Portamento Time
    MIDI_CH_VOLUME  = 0x7,  // Channel Volume
    MIDI_PAN = 0xA,         // Pan
    MIDI_EXP_CTRL   = 0xB,  // Expression Controller
    MIDI_SUSTAIN_PEDAL = 0x40, // Sustain Pedal (on/off)
    MIDI_PORTAMENTO   = 0x41,  // Portamento (on/off)    
    MIDI_SOUND_CTRL_5 = 0x4A,  // Sound Controller 5 default: brightness (filter cutoff)
    MIDI_PORT_CTRL  = 0x54, // Portamento Control
    MIDI_MONO_ON  = 0x7E,   // Mono Mode On
    MIDI_POLY_ON  = 0x7F    // Poly Mode On
} midi_ctrlr_num_n;

char note_names[128][8] = {
    "C-1",  "C#-1", "D-1",  "D#-1", "E-1",  "F-1",  "F#-1", "G-1",
    "G#-1", "A-1",  "A#-1", "B-1",  "C0",   "C#0",  "D0",   "D#0",
    "E0",   "F0",   "F#0",  "G0",   "G#0",  "A0",   "A#0",  "B0",
    "C1",   "C#1",  "D1",   "D#1",  "E1",   "F1",   "F#1",  "G1",
    "G#1",  "A1",   "A#1",  "B1",   "C2",   "C#2",  "D2",   "D#2",
    "E2",   "F2",   "F#2",  "G2",   "G#2",  "A2",   "A#2",  "B2",
    "C3",   "C#3",  "D3",   "D#3",  "E3",   "F3",   "F#3",  "G3",
    "G#3",  "A3",   "A#3",  "B3",   "C4",   "C#4",  "D4",   "D#4",
    "E4",   "F4",   "F#4",  "G4",   "G#4",  "A4",   "A#4",  "B4",
    "C5",   "C#5",  "D5",   "D#5", "E5",    "F5",   "F#5",  "G5",
    "G#5",  "A5",   "A#5",  "B5",   "C6",   "C#6",  "D6",   "D#6",
    "E6",   "F6",   "F#6",  "G6",   "G#6",  "A6",   "A#6",  "B6",
    "C7",   "C#7",  "D7",   "D#7",  "E7",   "F7",   "F#7",  "G7",
    "G#7",  "A7",   "A#7",  "B7",   "C8",   "C#8",  "D8",   "D#8",
    "E8",   "F8",   "F#8",  "G8",   "G#8",  "A8",   "A#8",  "B8",
    "C9",   "C#9",  "D9",   "D#9",  "E9",   "F9",   "F#9",  "G9"
};

midi_state_t midi_state;
bool midi_state_change = false;

static inline midi_state_t get_default_midi_state() {
    return (midi_state_t) {
        .note_on         = false,
        .pitch           = 0,
        .velocity        = 0,
        .pitch_bend      = 0x80000000, // center
        .pressure        = (evi_config.pressure == CONST) ? evi_config.pres_default : 0,
        .portamento_on   = false,
        .portamento_time = (evi_config.portamento == CONST) ? evi_config.port_default : 0,
        .mod_wheel       = (evi_config.mod_wheel == CONST) ? evi_config.mw_default : 0,
        .breath_ctrl     =  (evi_config.breath_ctrl == CONST) ? evi_config.bc_default : 0,
        .sustain         = false,
        .filter          = (evi_config.filter == CONST) ? evi_config.fltr_default : 0,
        .foot_ctrl       = (evi_config.foot_ctrl == CONST) ? evi_config.fc_default : 0,
        .ch_volume       = (evi_config.ch_volume == CONST) ? evi_config.chv_default : 0,
        .exp_ctrl        = (evi_config.exp_ctrl == CONST) ? evi_config.ec_default : 0
    };
}

void init_midi(void) {
    // Get config vals
    uint8_t group = evi_config.group;
    uint8_t channel = evi_config.channel;
    uint8_t program = evi_config.program;
    uint8_t bank_msb = (evi_config.bank & 0xFF00) >> 8;
    uint8_t bank_lsb = evi_config.bank & 0xFF;
    // initialize/reset state
    midi_state_t default_state = get_default_midi_state();
    memcpy(&midi_state, &default_state, sizeof(midi_state_t));

    // JR Timestamp is UMP-only (Utility MT 0x0); skipped on Alt 0 transport.
    if (tud_midi2_alt_setting() == 1) {
        uint32_t now = time_us_32();
        ump_jr_timestamp((uint16_t)(now >> 5)); // shift to be in line with 32us resolution of midi2 spec
    }
    // send relevant config info
    send_program_change(group, channel, program, true, bank_msb, bank_lsb);                   // Init group, channel, program, bank
    send_pitch_bend(group, channel, midi_state.pitch_bend);                                   // Center pan
    send_channel_pressure(group, channel, midi_state.pressure);                               // Pressure
    send_cc(group, channel, MIDI_MOD_WHEEL, midi_state.mod_wheel);                            // Modulation
    send_cc(group, channel, MIDI_BREATH_CTRL, midi_state.breath_ctrl);                        // Breath controller
    send_cc(group, channel, MIDI_FOOT_CTRL, midi_state.foot_ctrl);                            // Foot controller
    send_cc(group, channel, MIDI_PORTAMENTO, (midi_state.portamento_on) ? (uint32_t) -1 : 0); // Portamento init as off
    send_cc(group, channel, MIDI_PORT_TIME, midi_state.portamento_time);                      // Portamento time
    send_cc(group, channel, MIDI_CH_VOLUME, midi_state.ch_volume);                            // Volume
    send_cc(group, channel, MIDI_PAN, 0x80000000);                                            // Pan center
    send_cc(group, channel, MIDI_EXP_CTRL, midi_state.exp_ctrl);                              // Expression
    send_cc(group, channel, MIDI_SUSTAIN_PEDAL,( midi_state.sustain) ? (uint32_t) -1 : 0);    // Sustain off
    send_cc(group, channel, MIDI_SOUND_CTRL_5, midi_state.filter);                            // Filter cutoff  
    send_cc(group, channel, MIDI_MONO_ON, (strcmp(evi_config.mono_poly_mode,"mono")==0));     // mono mode
    send_cc(group, channel, MIDI_POLY_ON, (strcmp(evi_config.mono_poly_mode,"poly")==0));     // poly mode

    // Per-Note Management is MIDI 2.0 exclusive (MT 0x4 status 0xF).
    // Skipped when the active path falls back to MIDI 1.0 in any form.
    if (tud_midi2_alt_setting() == 1 && tud_midi2_protocol() == MIDI_PROTOCOL_MIDI2) {
        ump_per_note_mgmt(group, channel, midi_state.pitch, false, true);
    }
}

static inline midi_state_t input2midi(midi_input_event_t input) {
    midi_state_t midi_in;
    midi_in.pitch = input.note;
    // shift to 16 bit range
    uint16_t vel;
    switch (evi_config.velocity) {   
        case NO_MAPPING:
            vel = 0;
        case CONST:
            vel = evi_config.vel_default;
            break;
        case BREATH_CTRL:
            vel = scale_val32_to_val16(input.breath_sens_val);
            break;
        case BITE_CTRL:
            vel = scale_val32_to_val16(input.bite_sens_val);
            break;
        case EXTRA_CTRL:
            vel = scale_val32_to_val16(input.extra_ctrl_sens_val);
            break;
        default:
            vel = 0;
            break;
    }
    // init w/ current state
    midi_in.note_on = midi_state.note_on;
    // turn off iff below off threshold
    if (midi_in.note_on) {
        // default case
        if (evi_config.note_on_th >= evi_config.note_off_th) {
            if (vel < evi_config.note_off_th) {
                midi_in.note_on = false;
            }
        }
        // special case if on threshold is below off threshold - must pass off threshold to enable hysteresis
        else {
            uint32_t off_th;
            if (midi_state.velocity > evi_config.note_off_th) {
                off_th = evi_config.note_off_th;
            }
            else {
                off_th = evi_config.note_on_th;
            }
            if (vel < off_th) {
                midi_in.note_on = false;
            }
        }
    }
    // turn on iff above on threshold
    else {
        // default case
        if (evi_config.note_on_th >= evi_config.note_off_th) {
            if (vel > evi_config.note_on_th) {
                midi_in.note_on = true;
            }
        }
        // special case if on threshold is below off threshold - must pass on threshold to enable hysteresis
        else {
            uint32_t on_th;
            if (midi_state.velocity < evi_config.note_on_th) {
                on_th = evi_config.note_on_th;
            }
            else {
                on_th = evi_config.note_off_th;
            }
            if (vel > on_th) {
                midi_in.note_on = true;
            }
        }
    }
    
    if (midi_in.note_on && midi_state.note_on) {
        if (midi_in.pitch != midi_state.pitch) {
            midi_in.velocity =  vel;
        }
        else {
            midi_in.velocity = midi_state.velocity;
        }
    }
    else {
        midi_in.velocity = vel;
    }
    // pitch bend from vibrato and pitch bend sensors
    midi_in.pitch_bend = (((input.pitch_bend & 0xFFFF) << 16) | (input.vibrato & 0xFFFF));
    // pressure mapping from config
    switch (evi_config.pressure) {
        case CONST:
            midi_in.pressure = evi_config.pres_default;
            break;
        case BREATH_CTRL:
            midi_in.pressure = input.breath_sens_val;
            break;
        case BITE_CTRL:
            midi_in.pressure = input.bite_sens_val;
            break;
        case EXTRA_CTRL:
            midi_in.pressure = input.extra_ctrl_sens_val;
            break;
        default:
            midi_in.pressure = 0;
            break;
    }
    // portamento mapping from config
    switch (evi_config.portamento) {
        case CONST:
            midi_in.portamento_time = evi_config.port_default;
            break;
        case BREATH_CTRL:
            midi_in.portamento_time = input.breath_sens_val;
            break;
        case BITE_CTRL:
            midi_in.portamento_time = input.bite_sens_val;
            break;
        case EXTRA_CTRL:
            midi_in.portamento_time = input.extra_ctrl_sens_val;
            break;
        default:
            midi_in.portamento_time = 0;
            break;
    }
    // init w/ current state
    midi_in.portamento_on = midi_state.portamento_on;
    // turn off iff below off threshold
    if (midi_in.portamento_on) {
        // default case
        if (evi_config.port_on_th >= evi_config.port_off_th) {
            if (midi_in.portamento_time < evi_config.port_off_th) {
                midi_in.portamento_on = false;
            }
        }
        // special case if on threshold is below off threshold - must pass off threshold to enable hysteresis
        else {
            uint32_t off_th;
            if (midi_state.portamento_time > evi_config.port_off_th) {
                off_th = evi_config.port_off_th;
            }
            else {
                off_th = evi_config.port_on_th;
            }
            if (midi_in.portamento_time < off_th) {
                midi_in.portamento_on = false;
            }
        }
    }
    // turn on iff above on threshold
    else {
        // default case
        if (evi_config.port_on_th >= evi_config.port_off_th) {
            if (midi_in.portamento_time > evi_config.port_on_th) {
                midi_in.portamento_on = true;
            }
        }
        // special case if on threshold is below off threshold - must pass on threshold to enable hysteresis
        else {
            uint32_t on_th;
            if (midi_state.portamento_time < evi_config.port_on_th) {
                on_th = evi_config.port_on_th;
            }
            else {
                on_th = evi_config.port_off_th;
            }
            if (midi_in.portamento_time > on_th) {
                midi_in.portamento_on = true;
            }
        }
    }
    
    // modulation wheel mapping from config
    switch (evi_config.mod_wheel) {
        case CONST:
            midi_in.mod_wheel = evi_config.mw_default;
            break;
        case BREATH_CTRL:
            midi_in.mod_wheel = input.breath_sens_val;
            break;
        case BITE_CTRL:
            midi_in.mod_wheel = input.bite_sens_val;
            break;
        case EXTRA_CTRL:
            midi_in.mod_wheel = input.extra_ctrl_sens_val;
            break;
        default:
            midi_in.mod_wheel = 0;
            break;
    }
    // breath controller mapping from config
    switch (evi_config.breath_ctrl) {
        case CONST:
            midi_in.breath_ctrl = evi_config.bc_default;
            break;
        case BREATH_CTRL:
            midi_in.breath_ctrl = input.breath_sens_val;
            break;
        case BITE_CTRL:
            midi_in.breath_ctrl = input.bite_sens_val;
            break;
        case EXTRA_CTRL:
            midi_in.breath_ctrl = input.extra_ctrl_sens_val;
            break;
        default:
            midi_in.breath_ctrl = 0;
            break;
    }
    // sustain mapping from config
    switch (evi_config.sustain) {
        case BREATH_CTRL:
            midi_in.sustain = (input.breath_sens_val > evi_config.sus_th);
            break;
        case BITE_CTRL:
            midi_in.sustain = (input.bite_sens_val > evi_config.sus_th);
            break;
        case EXTRA_CTRL:
            midi_in.sustain = (input.extra_ctrl_sens_val > evi_config.sus_th);
            break;
        default:
            midi_in.sustain = 0;
            break;
    }
    // if sustain is on correct note on flag
    if (!midi_in.note_on && midi_state.note_on && midi_in.sustain) {
        midi_in.note_on = true;
    }
    // filter cutoff mapping from config
    switch (evi_config.filter) {
        case CONST:
            midi_in.filter = evi_config.fltr_default;
            break;
        case BREATH_CTRL:
            midi_in.filter = input.breath_sens_val;
            break;
        case BITE_CTRL:
            midi_in.filter = input.bite_sens_val;
            break;
        case EXTRA_CTRL:
            midi_in.filter = input.extra_ctrl_sens_val;
            break;
        default:
            midi_in.filter = 0;
            break;
    }
    // foot controller mapping from config
    switch (evi_config.foot_ctrl) {
        case CONST:
            midi_in.foot_ctrl = evi_config.fc_default;
            break;
        case BREATH_CTRL:
            midi_in.foot_ctrl = input.breath_sens_val;
            break;
        case BITE_CTRL:
            midi_in.foot_ctrl = input.bite_sens_val;
            break;
        case EXTRA_CTRL:
            midi_in.foot_ctrl = input.extra_ctrl_sens_val;
            break;
        default:
            midi_in.foot_ctrl = 0;
            break;
    }
    // channel volume mapping from config
    switch (evi_config.ch_volume) {
        case CONST:
            midi_in.ch_volume = evi_config.chv_default;
            break;
        case BREATH_CTRL:
            midi_in.ch_volume = input.breath_sens_val;
            break;
        case BITE_CTRL:
            midi_in.ch_volume = input.bite_sens_val;
            break;
        case EXTRA_CTRL:
            midi_in.ch_volume = input.extra_ctrl_sens_val;
            break;
        default:
            midi_in.ch_volume = 0;
            break;
    }
    // expression controller mapping from config
    switch (evi_config.exp_ctrl) {
        case CONST:
            midi_in.exp_ctrl = evi_config.ec_default;
            break;
        case BREATH_CTRL:
            midi_in.exp_ctrl = input.breath_sens_val;
            break;
        case BITE_CTRL:
            midi_in.exp_ctrl = input.bite_sens_val;
            break;
        case EXTRA_CTRL:
            midi_in.exp_ctrl = input.extra_ctrl_sens_val;
            break;
        default:
            midi_in.exp_ctrl = 0;
            break;
    }
    return midi_in;
}

void midi_process(midi_input_event_t input) {
    // safeguard - check that midi2 endpoint is connected
    if (tud_midi2_mounted()) {
        uint8_t group = evi_config.group;
        uint8_t channel = evi_config.channel;
        // clear rx fifo
        tud_midi2_rx_cb(ITF_NUM_MIDI2);
        // convert inputs
        midi_state_t input_midi = input2midi(input);
        midi_state_change = false;
        // note-on
        if ((input_midi.note_on && !midi_state.note_on)) {
            send_note_on(group,channel,input_midi.pitch,input_midi.velocity);
            midi_state_change = true;
        }
        else if (input_midi.note_on && midi_state.note_on) {
            if (input_midi.pitch != midi_state.pitch) {
                int mono_poly = (strcmp(evi_config.mono_poly_mode,"mono")==0) ? 0 : 1;
                if (!input_midi.sustain || (mono_poly == 0)) {
                    send_note_off(group,channel,midi_state.pitch,midi_state.velocity);
                    midi_state_change = true;
                }
                send_note_on(group,channel,input_midi.pitch,input_midi.velocity);
                midi_state_change = true;
            }
        }
        else if (!input_midi.note_on && midi_state.note_on) {
            send_note_off(group,channel,midi_state.pitch,midi_state.velocity);
            midi_state_change = true;
        }
        // pitch bend
        if (input_midi.pitch_bend != midi_state.pitch_bend) {
            send_pitch_bend(group,channel,input_midi.pitch_bend);
            midi_state_change = true;
        }
        // pressure
        if (evi_config.pressure && (input_midi.pressure != midi_state.pressure)) {
            send_channel_pressure(group,channel,input_midi.pressure);
            midi_state_change = true;
        }
        // portamento
        if (evi_config.portamento) {
            if (input_midi.portamento_on) {
                if (!midi_state.portamento_on) {
                    send_cc(group,channel,MIDI_PORTAMENTO,(uint32_t) -1);
                    send_cc(group,channel,MIDI_PORT_TIME,input_midi.portamento_time);
                    midi_state_change = true;
                }
                else if (input_midi.portamento_time != midi_state.portamento_time) {
                    send_cc(group,channel,MIDI_PORT_TIME,input_midi.portamento_time);
                    midi_state_change = true;
                }
            }
            else if (midi_state.portamento_on) {
                send_cc(group,channel,MIDI_PORTAMENTO,0);
                midi_state_change = true;
            }
        }
        // modulation wheel
        if (evi_config.mod_wheel && (input_midi.mod_wheel != midi_state.mod_wheel)) {
            send_cc(group,channel,MIDI_MOD_WHEEL,input_midi.mod_wheel);
            midi_state_change = true;
        }
        // breath controller
        if (evi_config.breath_ctrl && (input_midi.breath_ctrl != midi_state.breath_ctrl)) {
            send_cc(group,channel,MIDI_BREATH_CTRL,input_midi.breath_ctrl);
            midi_state_change = true;
        }
        // sustain
        if (evi_config.breath_ctrl && (input_midi.sustain != midi_state.sustain)) {
            send_cc(group,channel,MIDI_SUSTAIN_PEDAL,input_midi.sustain);
            midi_state_change = true;
        }
        // filter cutoff
        if (evi_config.filter && (input_midi.filter != midi_state.filter)) {
            send_cc(group,channel,MIDI_SOUND_CTRL_5,input_midi.filter);
            midi_state_change = true;
        }
        // foot controller
        if (evi_config.foot_ctrl && (input_midi.foot_ctrl != midi_state.foot_ctrl)) {
            send_cc(group,channel,MIDI_FOOT_CTRL,input_midi.foot_ctrl);
            midi_state_change = true;
        }
        // channel volume
        if (evi_config.ch_volume && (input_midi.ch_volume != midi_state.ch_volume)) {
            send_cc(group,channel,MIDI_CH_VOLUME,input_midi.ch_volume);
            midi_state_change = true;
        }
        // expression controller
        if (evi_config.exp_ctrl && (input_midi.exp_ctrl != midi_state.exp_ctrl)) {
            send_cc(group,channel,MIDI_EXP_CTRL,input_midi.exp_ctrl);
            midi_state_change = true;
        }
        // Update the midi state
        memcpy(&midi_state,&input_midi,sizeof(midi_state_t));
    }
}