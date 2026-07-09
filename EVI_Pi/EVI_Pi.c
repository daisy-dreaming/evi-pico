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


    // I2C initialization
    // placeholder for later
    // will use i2c touch sensor array for keys and other sensors
    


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
        read_inputs_process(0x07);

        i2c_cnt++;
        i2c_cnt %= 0b10000000;
        sleep_ms(100);
    }

    // This will free resources and unload our program
    pio_remove_program_and_unclaim_sm(&octave_shift_reg_in_program, pio_in, sm_in, offset_in);
    pio_remove_program_and_unclaim_sm(&octave_shift_reg_out_program, pio_out, sm_out, offset_out);
    
    lfs_unmount(&lfs);
    pico_lfs_destroy(lfs_cfg);
}
