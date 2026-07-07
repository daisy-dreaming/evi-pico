#include "EVI_Pi.h"
// #include <stdio.h>
// #include <math.h>

// #include "pico/stdlib.h"
// #include "pico/cyw43_arch.h"
#include "pico/time.h"
#include "hardware/structs/systick.h"

// #include "hardware/pio.h"
// #include "hardware/i2c.h"
#include "hardware/adc.h"

#include "bsp/board_api.h"
#include "tusb.h"

#include "octave_shift_reg_in.pio.h"
#include "octave_shift_reg_out.pio.h"

// globals




int main()
{
    // stdio init for logging (printf) and input (getchar)
    stdio_init_all();
    // adc init
    adc_init();
    // usb init
    board_init();
    

    

    // PIO initialization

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

    // I2C initialization
    // placeholder for later
    // will use i2c touch sensor array for keys and other sensors
    
    // initialize adc pin
    // uint adc_pin = 26;
    // const float conversion_factor = 3.3f / (1 << 12); // 12-bit ADC, assume 3.3V max
    // adc_gpio_init(adc_pin);
    // adc_select_input(adc_pin - 26);
    // uint16_t adc_value;
    // float adc_voltage;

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
