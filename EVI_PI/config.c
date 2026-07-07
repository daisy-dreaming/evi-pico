#include "config.h"

// 64KB filesystem size
#ifndef FS_SIZE
    #define FS_SIZE (64 * 1024) 
#endif

#ifdef PICO_CYW43_SUPPORTED
    #include "pico/btstack_flash_bank.h"
    #define FLASH_OFFSET (PICO_FLASH_BANK_STORAGE_OFFSET - FS_SIZE)
#else
    #define FLASH_OFFSET (PICO_FLASH_SIZE_BYTES - FS_SIZE)
#endif

// default values
#define DEFAULT_CONNECTION_TYPE 0 // 0 = usb (default), 1 = bluetooth
#define DEFAULT_MONO_MODE true
#define DEFAULT_POLY_MODE false

#define DEFAULT_BREATH_CTRL_FN 0x02
#define DEFAULT_BITE_CTRL_FN   0x41
#define DEFAULT_EXTRA_CTRL_FN  0x01

#define DEFAULT_NOTE_ON_TH  0x0100
#define DEFAULT_NOTE_OFF_TH 0x0200

#define CAL_CURVE_SIZE 5

static const float default_breath_curve_in[CAL_CURVE_SIZE] = {
    0, 0.8, 1.6, 2.5, 3.3
};
static const uint16_t default_breath_curve_out[CAL_CURVE_SIZE] = {
    0x0000, 0x0800, 0x2000, 0x8000, 0xFFFF
};
static const float default_bite_curve_in[CAL_CURVE_SIZE] = {
    0, 0.8, 1.6, 2.5, 3.3
};
static const uint16_t default_bite_curve_out[CAL_CURVE_SIZE] = {
    0x0000, 0x0800, 0x2000, 0x8000, 0xFFFF
};
static const uint32_t default_extra_ctrl_curve_in[CAL_CURVE_SIZE] = {
    0x000000, 0x080000, 0x200000, 0x800000, 0xFFFFFF // 24-bit
};
static const uint32_t default_extra_ctrl_curve_out[CAL_CURVE_SIZE] = {
    0x00000000, 0x08000000, 0x20000000, 0x80000000, 0xFFFFFFFF
};

struct evi_config_t * evi_config;

static struct lfs_config *lfs_cfg;
static lfs_t lfs;

// lfs initialization/config
lfs_file_t file;

void init_lfs(void) {
    lfs_cfg = pico_lfs_init(FLASH_OFFSET, FS_SIZE);
    if (!lfs_cfg)
        panic("out of memory");

    /* Format new FS if needed */
    int err = lfs_mount(&lfs, lfs_cfg);
    if (err != LFS_ERR_OK) {
        /* Initialize new filesystem */
        err = lfs_format(&lfs, lfs_cfg);
        if (err != LFS_ERR_OK)
        panic("failed to format filesystem");
        err = lfs_mount(&lfs, lfs_cfg);
        if (err != LFS_ERR_OK)
        panic("failed to mount new filesystem");
    }
}

static inline void init_default_config(struct evi_config_t * config) {
    if (DEFAULT_CONNECTION_TYPE==0) {
        strcpy(config->connection,"usb");
    }
    else if (DEFAULT_CONNECTION_TYPE == 1) {
        strcpy(config->connection,"bluetooth");
    }
    config->mono_mode      = DEFAULT_MONO_MODE;
    config->poly_mode      = DEFAULT_POLY_MODE;
    config->breath_ctrl_fn = DEFAULT_BREATH_CTRL_FN;
    config->bite_ctrl_fn   = DEFAULT_BITE_CTRL_FN;
    config->extra_ctrl_fn  = DEFAULT_EXTRA_CTRL_FN;
    config->note_on_th     = DEFAULT_NOTE_ON_TH;
    config->note_off_th    = DEFAULT_NOTE_OFF_TH;
    for (int i=0; i<CAL_CURVE_SIZE; i++) {
        config->breath_curve_in[i] = default_breath_curve_in[i];
        config->breath_curve_out[i] = default_breath_curve_out[i];
        config->bite_curve_in[i]  = default_bite_curve_in[i];
        config->bite_curve_out[i] = default_bite_curve_out[i];
        config->extra_ctrl_curve_in[i]  = default_extra_ctrl_curve_in[i];
        config->extra_ctrl_curve_out[i] = default_extra_ctrl_curve_out[i];
    }
}


void read_config_file(struct evi_config_t * config) {

}

void update_config(struct evi_config_t * config, struct evi_config_t new_config) {

}

void write_config_file(struct evi_config_t * config) {

}

