#ifndef CONFIG_H
#define CONFIG_H

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "pico_lfs.h"
#include "minIni.h"

#define 

#define CAL_CURVE_SIZE 5
typedef struct evi_config_t {
    char connection[20];
    bool mono_mode;
    bool poly_mode;
    uint8_t breath_ctrl_fn;
    uint8_t bite_ctrl_fn;
    uint8_t extra_ctrl_fn;
    uint16_t note_on_th;
    uint16_t note_off_th;
    float breath_curve_in[CAL_CURVE_SIZE];
    uint16_t breath_curve_out[CAL_CURVE_SIZE];
    float bite_curve_in[CAL_CURVE_SIZE];
    uint16_t bite_curve_out[CAL_CURVE_SIZE];
    uint32_t extra_ctrl_curve_in[CAL_CURVE_SIZE];
    uint32_t extra_ctrl_curve_out[CAL_CURVE_SIZE];
};

struct evi_config_t * evi_config;
struct lfs_config *lfs_cfg;
lfs_t *lfs;
lfs_file_t *config_file;

void init_lfs(void);

int read_config_file(struct evi_config_t * config);
void update_config(struct evi_config_t * config, struct evi_config_t new_config);
void write_config_file(struct evi_config_t * config);

#endif // CONFIG_H