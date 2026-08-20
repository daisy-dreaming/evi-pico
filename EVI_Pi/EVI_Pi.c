#include "EVI_Pi.h"

// globals
const uint8_t note_seq[]  = {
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

static void cdc_task(void);

int main() {
    // hardware/board setup
    board_init();
    cyw43_arch_init();
    // GPIO init
    // PIO init
    init_pios();
    // I2C init
    // placeholder for later
    // will use i2c touch sensor array for keys and other sensors
    // adc init
    init_adc_gpios();
    // blink indicator
    init_led();

    // tinyusb stack
    tusb_rhport_init_t dev_init = {.role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_AUTO};
    tusb_init(BOARD_TUD_RHPORT,&dev_init);
    board_init_after_tusb(); // usb dependent board
    // stdio (printf)
    stdio_init_all();

    // Wait up to 3 seconds for a USB terminal connection
    absolute_time_t startup_timeout = make_timeout_time_ms(3000);
    while (!tud_midi2_mounted() && !time_reached(startup_timeout)) {
        // send midi init data in a loop to try to get it to show up
        tud_task();
        led_blink_process();
        sleep_ms(1);
    }

    // lfs and config init
    init_lfs();
    int err = init_config(&evi_config);
    if (err == -1) {
        printf("lfs not initialized, using defaults\n");
    }
    else {
        printf("config initialized successfully\n");
    }
    // menu input fifo, menu stack initialization
    init_menu();
    // init_menu_inputs();

    absolute_time_t deglitch_timeout = 0;
    bool deglitch_reset = 1;

    init_midi();
    led_blink_single(100);
    midi_input_event_t midi_input_data;
    uint8_t note_idx = 0;
    while (!menu_isempty()) {
        tud_task();
        // cdc_task();
        // menu_inputs_process();
        menu_process();
        midi_input_data = read_midi_inputs_process(note_seq[note_idx]);
        if (deglitch_reset && (midi_input_data.note != midi_state.pitch)) {
            deglitch_timeout = make_timeout_time_ms(evi_config.t_deglitch_ms);
            deglitch_reset = 0;
        }
        if (time_reached(deglitch_timeout)) {
            note_idx = (note_idx + 1) % 128;
            midi_process(midi_input_data);
            deglitch_reset = 1;
        }
        led_blink_process();
    }

    deinit_menu();
    // deinit_menu_inputs();
    deinit_pios();
    lfs_unmount(&lfs);
    pico_lfs_destroy(lfs_cfg);
}

//--------------------------------------------------------------------+
// USB CDC
//--------------------------------------------------------------------+
static void cdc_task(void) {
    static char buf[CFG_TUD_CDC_RX_BUFSIZE];
    for (int i = 0; i < CFG_TUD_CDC_RX_BUFSIZE; i++) {
        buf[i] = '\0';
    }
    if (tud_cdc_connected()) {
        if (tud_cdc_available()) {
            // int count = 0;
            // char c = getchar_timeout_us(1);
            // if (c != PICO_ERROR_TIMEOUT) {
            //     for (int i=0; i < (CFG_TUD_CDC_RX_BUFSIZE - 1); i++) {
            //         if (c != PICO_ERROR_TIMEOUT) {
            //             buf[i] = c;
            //             count++;
            //             if (c == '\n') {
            //                 buf[i] = '\n';
            //                 buf[i+1] = '\0';
            //                 break;
            //             }
            //         }
            //         else {
            //             break;
            //         }
            //         c = getchar_timeout_us(1);
            //     }
            // }
            
            uint32_t count = tud_cdc_read(buf,sizeof(buf));
            buf[count] = '\0'; // null terminate the string
            // echo serial port
            if (count > 0) {
                printf(buf);
                printf("%d\n",count);
            }
        }
    }
}