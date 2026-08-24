#ifndef CONFIG_H
#define CONFIG_H

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "pico/sync.h"
#include "pico_lfs.h"
#include "minIni.h"
#include "outputs.h"

// 64KB filesystem size
#ifndef FS_SIZE
    #define FS_SIZE (32 * FLASH_SECTOR_SIZE)
#endif

#ifdef PICO_CYW43_SUPPORTED
    #include "pico/btstack_flash_bank.h"
    #define FLASH_OFFSET (PICO_FLASH_BANK_STORAGE_OFFSET - FS_SIZE)
#else
    #define FLASH_OFFSET (PICO_FLASH_SIZE_BYTES - FS_SIZE)
#endif

#define CAL_CURVE_SIZE 5

typedef enum {
    NO_MAPPING = 0,
    CONST,
    BREATH_CTRL,
    BITE_CTRL,
    EXTRA_CTRL
} controllers_n;

typedef struct EVIConfig {
    char connection[16];
    uint16_t t_deglitch_ms;
    uint16_t t_button_click_ms;
    uint8_t group;
    uint8_t channel;
    uint8_t program;
    uint16_t bank;
    char mono_poly_mode[16];

    uint8_t  breath_ctrl;
    uint32_t bc_default;
    uint8_t  velocity;
    uint16_t vel_default;
    uint8_t  pressure;
    uint32_t pres_default;
    uint8_t  portamento;
    uint32_t port_on_th;
    uint32_t port_off_th;
    uint32_t port_default;
    uint8_t  sustain;
    uint32_t sus_th;
    uint8_t  mod_wheel;
    uint32_t mw_default;
    uint8_t  filter;
    uint32_t fltr_default;
    uint8_t  foot_ctrl;
    uint32_t fc_default;
    uint8_t  ch_volume;
    uint32_t chv_default;
    uint8_t  exp_ctrl;
    uint32_t ec_default;

    uint16_t note_on_th;
    uint16_t note_off_th;
    float breath_curve_in[CAL_CURVE_SIZE];
    uint32_t breath_curve_out[CAL_CURVE_SIZE];
    float bite_curve_in[CAL_CURVE_SIZE];
    uint32_t bite_curve_out[CAL_CURVE_SIZE];
    uint32_t extra_ctrl_curve_in[CAL_CURVE_SIZE];
    uint32_t extra_ctrl_curve_out[CAL_CURVE_SIZE];
} evi_config_t;

extern evi_config_t evi_config;
extern struct lfs_config *lfs_cfg;
extern lfs_t lfs;
extern lfs_file_t *config_file;
extern char dir_path[8];
extern char file_path[24];

extern const char mapping_names[5][24];

void init_lfs(void);
void read_config_file(evi_config_t *config);
void write_config_file(evi_config_t config);
void reset_config_file(void);
void update_config(evi_config_t *config, evi_config_t new_config);
void init_default_config(evi_config_t *config);
int init_config(evi_config_t *config);

#endif // CONFIG_H