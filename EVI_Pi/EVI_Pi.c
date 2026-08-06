#include "EVI_Pi.h"

// globals


static void cdc_task(void);

int main() {
    board_init(); // hardware/board setup
    // tinyusb stack
    tusb_rhport_init_t dev_init = {.role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_AUTO};
    tusb_init(BOARD_TUD_RHPORT,&dev_init);
    board_init_after_tusb(); // usb dependent board
    // stdio (printf)
    stdio_init_all();

    // GPIO init
    // blink indicator
    init_led();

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
    int err = init_config(evi_config);
    if (err == -1) {
        printf("lfs not initialized, using defaults\n");
    }
    else {
        printf("config initialized successfully\n");
    }
    // PIO init
    init_pios();
    // I2C init
    // placeholder for later
    // will use i2c touch sensor array for keys and other sensors
    // adc init
    init_adc_gpios();
    // menu input fifo, menu stack initialization
    init_menu();
    // init_menu_inputs();

    absolute_time_t deglitch_timeout = 0;
    bool deglitch_reset = 1;

    init_midi();
    led_blink_single(100);
    midi_input_event_t midi_input_data;
    uint8_t note_idx = 0;
    while (true) {
        tud_task();
        // cdc_task();
        // menu_inputs_process();
        menu_process();
        midi_input_data = read_midi_inputs_process(note_seq[note_idx]);
        if (deglitch_reset && (midi_input_data.note != midi_state->pitch)) {
            deglitch_timeout = make_timeout_time_ms(evi_config->t_deglitch_ms);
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

// Invoked when device is mounted
void tud_mount_cb(void) {
  blink_interval_ms = BLINK_MOUNTED;
}

// Invoked when device is unmounted
void tud_umount_cb(void) {
  blink_interval_ms = BLINK_NOT_MOUNTED;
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

