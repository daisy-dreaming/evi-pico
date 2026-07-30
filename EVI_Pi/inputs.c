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

// initialize adc pins
uint breath_sensor_adc_pin = 26;
uint bite_sensor_adc_pin = 27;
float conversion_factor = 3.3f / ((1<<12) - 1); // 12-bit ADC, assume 3.3V max

absolute_time_t button_timeout = 0;

static inline float read_adc(int pin) {
    adc_select_input(pin - BASE_ADC_PIN);
    return (float) adc_read() * conversion_factor;
}
static inline uint32_t interpf2i(float input,float cal_curve_in[CAL_CURVE_SIZE], uint32_t cal_curve_out[CAL_CURVE_SIZE]) {
    int sect;
    // find what points the input is between
    for (int i=0; i < (CAL_CURVE_SIZE-1); i++) {
        if ((input >= cal_curve_in[i]) && (input <= cal_curve_in[i+1])) {
            sect = i;
            break;
        }
    }
    float b = (cal_curve_out[sect+1] - cal_curve_out[sect]) / (cal_curve_in[sect+1] - cal_curve_in[sect]);
    // linear interpolation between points b(x-x0) + y0
    return (uint32_t) (b*(input - cal_curve_in[sect]) + cal_curve_out[sect]);
}
static inline uint32_t interpi2i(uint32_t input, uint32_t cal_curve_in[CAL_CURVE_SIZE], uint32_t cal_curve_out[CAL_CURVE_SIZE]) {
    int sect;
    // find what points the input is between
    for (int i=0; i < (CAL_CURVE_SIZE-1); i++) {
        if ((input >= cal_curve_in[i]) && (input <= cal_curve_in[i+1])) {
            sect = i;
            break;
        }
    }
    float b = (float) (cal_curve_out[sect+1] - cal_curve_out[sect]) / (float) (cal_curve_in[sect+1] - cal_curve_in[sect]);
    // linear interpolation between points b(x-x0) + y0
    return (uint32_t) (b*(input - cal_curve_in[sect]) + cal_curve_out[sect]);
}

// PIO clk freq
float clk_div = 1.0f; //(float)BASE_FREQ / 10000.0f; // set clock to 10kHz for testing
uint8_t n = 5; // read 5 times 4-clear fifo, 1 more to read next data byte

void init_pios(void) {
    // Input shift reg
    bool success = pio_claim_free_sm_and_add_program_for_gpio_range(&octave_shift_reg_in_program, &pio_in, &sm_in, &offset_in, clk_out_pin, 3, true);
    hard_assert(success);
    octave_shift_reg_in_program_init(pio_in, sm_in, offset_in, clk_out_pin, clk_div);
    printf("Loaded program at %d\n", offset_in);
    // Output shift reg
    success = pio_claim_free_sm_and_add_program_for_gpio_range(&octave_shift_reg_out_program, &pio_out, &sm_out, &offset_out, clk_in_pin, 8, true);
    hard_assert(success);
    octave_shift_reg_out_program_init(pio_out, sm_out, offset_out, clk_in_pin, clk_div);
    printf("Loaded program at %d\n", offset_out);
}
void deinit_pios(void) {
    pio_remove_program_and_unclaim_sm(&octave_shift_reg_in_program, pio_in, sm_in, offset_in);
    pio_remove_program_and_unclaim_sm(&octave_shift_reg_out_program, pio_out, sm_out, offset_out);
}

void init_adc_gpios(void) {
    adc_gpio_init(breath_sensor_adc_pin);
    adc_gpio_init(bite_sensor_adc_pin);
}

menu_input_fifo_t menu_inputs;

bool menu_inputs_isempty(void) {
    return (menu_inputs.size==0);
}
bool menu_inputs_isfull(void) {
    return (menu_inputs.size==MENU_INPUT_QUEUE_SIZE);
}
static inline menu_input_event_t menu_inputs_peek_head(void) {
    return menu_inputs.fifo[menu_inputs.head];
}
static inline menu_input_event_t menu_inputs_peek_tail(void) {
    return menu_inputs.fifo[menu_inputs.tail];
}
static inline void menu_inputs_queue(menu_input_event_t event) {
    if (menu_inputs_isfull()) {
        printf("Menu inputs FIFO overflow\n");
    }
    else {
        menu_inputs.tail = (menu_inputs.tail+1) % MENU_INPUT_QUEUE_SIZE;
        menu_inputs.fifo[menu_inputs.tail] = event;
        menu_inputs.size++;
    }
}
static inline menu_input_event_t menu_inputs_dequeue(void) {
    menu_input_event_t event = {0};
    if (menu_inputs_isempty()) {
        printf("Menu inputs FIFO underflow\n");
    }
    else {
        event = menu_inputs.fifo[menu_inputs.head];
        menu_inputs.head = ((menu_inputs.head - 1)==0) ? (MENU_INPUT_QUEUE_SIZE-1) : menu_inputs.head-1;
        menu_inputs.size--;
    }
    return event;
}
static inline menu_input_event_t read_menu_inputs(menu_input_event_t loopback) {
    return loopback;
}

menu_input_event_t get_menu_input(void) {
    return menu_inputs_dequeue();
}

void init_menu_inputs(void) {
    menu_inputs.size = 0;
    menu_inputs.head = 0;
    menu_inputs.tail = -1;
    button_timeout = make_timeout_time_ms(0);
}

void deinit_menu_inputs(void) {
    while (!menu_inputs_isempty())
    {
        menu_inputs_dequeue();
    }
}

void menu_inputs_process(void) {
    // get inputs
    menu_input_event_t event = read_menu_inputs((menu_input_event_t){0});
    menu_input_event_t last = menu_inputs_peek_tail();
    // only queue inputs if they have changed or wheel still spinning
    if ((time_reached(button_timeout) && (event.wheel!=0 || event.up || event.down || event.left || event.right || (event.center && !last.center))) || (event.wheel!=last.wheel || event.up != last.up || event.down!=last.down || event.left!=last.left || event.right!=last.right || event.center!=last.center)) {
        menu_inputs_queue(event);
        button_timeout = make_timeout_time_ms(evi_config->t_button_click_ms);
    }
}

static const uint8_t note_seq[] = {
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
static inline uint32_t decode_keys_arithm(uint8_t input) {
    // implement logic arithmetically per bit
    uint8_t out = 11;
    // Based off EVI fingering chart
    // K1
    out -= 2*(input & 0b00000001);
    // K2
    out -= 1*((input & 0b00000010)>>1);
    // K3
    out -= 3*((input & 0b00000100)>>2);
    // K4
    out -= 5*((input & 0b00001000)>>3);
    // K5
    out += 2*((input & 0b00010000)>>4);
    // K6
    out += 1*((input & 0b00100000)>>5);
    // K7
    out += 4*((input & 0b01000000)>>6);
    return out;
}
static inline uint32_t decode_keys_lut(uint8_t input) {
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
        default: return 11; // default to middle C
    }
}
static inline uint8_t read_octave_shift_reg(PIO pio, uint sm, uint8_t n_reads) {
    // reads n times to clear fifo and returns most recent value
    uint8_t data_in_arr[n_reads];
    for (int i = 0; i < n_reads; i++) {
            data_in_arr[i] = pio_sm_get_blocking(pio, sm);
        }
    return data_in_arr[n_reads - 1]; // Return the most recent value
}
static inline uint32_t read_i2c(uint8_t i2c_addr, uint8_t reg_addr, uint32_t data) {
    // Implement I2C read logic here
    return data; // Placeholder return value
}
static inline uint32_t read_breath_sensor(uint32_t loopback_val) {
    float V_in = read_adc(breath_sensor_adc_pin);
    return interpf2i(V_in,evi_config->breath_curve_in,evi_config->breath_curve_out);
}
static inline uint32_t read_bite_sensor(uint32_t loopback_val) {
    float V_in = read_adc(bite_sensor_adc_pin);
    return interpf2i(V_in,evi_config->bite_curve_in,evi_config->bite_curve_out);
}
static inline uint32_t read_extra_controller(uint32_t loopback_val) {
    uint32_t C_in = read_i2c(I2C_ADDR_TS,REG_ADDR_TS,0x00);
    return interpi2i(C_in,evi_config->extra_ctrl_curve_in,evi_config->extra_ctrl_curve_out);
}
static inline uint32_t read_vibrato_sensor(uint32_t loopback_val) {
    // read capaciance to digital converter over I2C
    // scale and offset to 0-127 for midi values
    return loopback_val; // Placeholder return value
}
static inline uint32_t read_pitch_bend_sensor(uint32_t loopback_val) {
    // read capaciance to digital converter over I2C
    // scale and offset to 0-127 for midi values
    return loopback_val; // Placeholder return value
}
static inline uint32_t get_note(uint16_t loopback_val) {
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
    // printf("Octave input: 0x%01X, decoded: 0x%01X\n", d_oct_in, n_oct);
    uint32_t n_keys = decode_keys_lut(d_keys_in);
    // const char * note = note_names[n_keys];
    uint32_t n_note = n_keys + 12*n_oct + BASE_NOTE; // shift octave to be above
    // printf("octave input: 0b%03b, val: %d keys input: 0b%07b, val: %d\n", d_oct_in, n_oct, d_keys_in, n_keys);
    // printf("note: %s%d, val: %d\n",note,n_oct + 1 + (n_keys+1)/12,n_note);
    return n_note;
}
midi_input_event_t read_midi_inputs_process(uint32_t loopback_val) {
    midi_input_event_t inputs;
    // read octave and keys, decode to midi note value
    inputs.note = get_note(loopback_val);
    // velocity, histeresis for note on/off
    inputs.breath_ctrl_val = read_breath_sensor(0x08000);
    inputs.bite_ctrl_val = read_bite_sensor(0x01000);
    inputs.extra_ctrl_val = read_extra_controller(0x0);
    inputs.vibrato = read_vibrato_sensor(0);
    inputs.pitch_bend = read_pitch_bend_sensor(0);
    inputs.timestamp = (uint16_t) (time_us_64() >> 5); // shift to be 32us resolution for usb midi2.0 standard
    return inputs;
}