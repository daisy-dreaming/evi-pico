#include "EVI_Pi.h"

// globals

int main()
{
    // stdio init for logging (printf) and input (getchar)
    stdio_init_all();
    // adc init
    adc_init();
    // usb init
    board_init();
    // lfs and config init
    init_lfs();
    int err = init_config(evi_config);
    // PIO initialization
    init_pios();

    init_menu();
    init_menu_inputs();

    // I2C initialization
    // placeholder for later
    // will use i2c touch sensor array for keys and other sensors

    uint32_t note_data;
    absolute_time_t deglitch_timout = 0;
    bool deglitch_reset = 1;
    int t_sum;
    float delta_t = 0.0f;

    midi_input_event_t midi_input_data;

    while (!menu_isempty()) {
        menu_inputs_process();
        menu_process();
        midi_input_data = read_midi_inputs_process(0x0);
        if (deglitch_reset && (midi_input_data.note != midi_state->pitch)) {
            deglitch_timout = make_timeout_time_ms(evi_config->t_deglitch_ms);
            deglitch_reset = 0;
        }
        if (time_reached) {
            midi_process(midi_input_data);
            deglitch_reset = 1;
        }
    }

    deinit_menu();
    deinit_menu_inputs();
    deinit_pios();
    lfs_unmount(lfs);
    pico_lfs_destroy(lfs_cfg);
}
