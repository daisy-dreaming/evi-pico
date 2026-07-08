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

struct lfs_config *lfs_cfg;
lfs_t *lfs;

static char *dir_path = "/config";
static char *file_path = "/config/EVI_Pi.conf";

// lfs initialization/config
lfs_file_t *config_file;

// Returns true if the file or directory exists
static inline bool path_exists(const char *path) {
    struct lfs_info info;
    // lfs_stat returns 0 on success, or a negative error code on failure
    int err = lfs_stat(lfs, path, &info);
    if (err == LFS_ERR_NOENT) {
        return false; // File distinctly does not exist
    } else if (err < 0) {
        printf("An error occurred: %d\n", err);
        return false; // Handle other errors (e.g., IO errors) as non-existent or exceptional
    }
    return true; // File exists
}

void init_lfs(void) {
    lfs_cfg = pico_lfs_init(FLASH_OFFSET, FS_SIZE);
    if (!lfs_cfg)
        panic("out of memory");

    /* Format new FS if needed */
    int err = lfs_mount(lfs, lfs_cfg);
    if (err != LFS_ERR_OK) {
        /* Initialize new filesystem */
        err = lfs_format(lfs, lfs_cfg);
        if (err != LFS_ERR_OK)
        panic("failed to format filesystem");
        err = lfs_mount(lfs, lfs_cfg);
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

static int ini_callback(const char *Section, const char *Key, const char *Value,struct evi_config_t *config) {
    // Check sections
    // Settings
    if (strcmp(Section,"Settings")==0) {
        // Check keys
        if (strcmp(key,"connection")==0) {
            strcpy(config->connection,Value)
        }
        else if(strcmp(key,"mono_mode")==0) {
            if ((strcmp(Value,"true")==0) || (strtol(Value)==1))
                config->mono_mode = 1;
            else if ((strcmp(Value,"false")==0) || (strtol(Value)==0))
                config->mono_mode = 0;
            else
                config->mono_mode = DEFAULT_MONO_MODE;
        }
        else if(strcmp(Value,"poly_mode")==0) {
            if ((strcmp(Value,"true")==0) || (strtol(Value)==1))
                config->poly_mode = 1;
            else if ((strcmp(Value,"false")==0) || (strtol(Value)==0))
                config->poly_mode = 0;
            else
                config->poly_mode = DEFAULT_POLY_MODE;
            // Check that only mono or poly is true
            if (config->mono_mode == config->poly_mode)
                config->mono_mode = !config->poly_mode;
        }
    }
    // MIDIMappings
    else if (strcmp(Section,"MIDIMappings")==0) {
        if (strcmp(Key,"breath_controller")==0)
            config->breath_ctrl_fn = strtol(Value);
        else if (strcmp(Key,"bite_controller")==0)
            config->bite_ctrl_fn = strtol(Value);
        else if (strcmp(Key,"extra_controller")==0)
            config->extra_ctrl_fn = strtol(Value);
    }
    // Calibration
    else if (strcmp(Section,"Calibration")==0) {
        if (strcmp(Key,"note_on_threshold")==0)
            config->note_on_th = strtol(Value);
        else if (strcmp(Key,"note_off_threshold")==0)
            config->note_off_th = strtol(Value);
        else if (strcmp(Key,"breath_curve_in"))
        {
            const char *tok = strtok(Value,",")
            for (int i=0; i < CAL_CURVE_SIZE; i++) {
                if (tok!=NULL)
                    config->breath_curve_in[i] = strtof(tok);
                    tok = strtok(NULL,",");
                else
                    break;
            }
        }
        else if (strcmp(Key,"breath_curve_out"))
        {
            const char *tok = strtok(Value,",")
            for (int i=0; i < CAL_CURVE_SIZE; i++) {
                if (tok!=NULL)
                    config->breath_curve_out[i] = strtol(tok);
                    tok = strtok(NULL,",");
                else
                    break;
            }
        }
        else if (strcmp(Key,"bite_curve_in"))
        {
            const char *tok = strtok(Value,",")
            for (int i=0; i < CAL_CURVE_SIZE; i++) {
                if (tok!=NULL)
                    config->bite_curve_in[i] = strtof(tok);
                    tok = strtok(NULL,",");
                else
                    break;
            }
        }
        else if (strcmp(Key,"bite_curve_out"))
        {
            const char *tok = strtok(Value,",")
            for (int i=0; i < CAL_CURVE_SIZE; i++) {
                if (tok!=NULL)
                    config->bite_curve_out[i] = strtol(tok);
                    tok = strtok(NULL,",");
                else
                    break;
            }
        }
        else if (strcmp(Key,"extra_ctrl_curve_in"))
        {
            const char *tok = strtok(Value,",")
            for (int i=0; i < CAL_CURVE_SIZE; i++) {
                if (tok!=NULL)
                    config.extra_ctrl_curve_in[i] = strtol(tok);
                    tok = strtok(NULL,",");
                else
                    break;
            }
        }
        else if (strcmp(Key,"extra_ctrl_curve_out"))
        {
            const char *tok = strtok(Value,",")
            for (int i=0; i < CAL_CURVE_SIZE; i++) {
                if (tok!=NULL)
                    config.extra_ctrl_curve_out[i] = strtol(tok);
                    tok = strtok(NULL,",");
                else
                    break;
            }
        }
    }
    return 1; // always return 1 for now, not sure what errors might pop up that should return 0 to break ini read loop
}

int init_config(struct evi_config_t *config) {
    // Check if directory and file config exists
    if (file_exists(file_path)) {
        int err = ini_browse(ini_callback,config,path);
        return err;
    }
    // Use defaults if no config file
    else {
        if (!file_exists(dir_path)) {
            // Create directory
            lfs_mkdir(lfs,dir_path);
        }
        init_default_config(config);
        write_config_file(config);
        return 0;
    }
}

void update_config(struct evi_config_t * config, struct evi_config_t new_config) {
    // Check which values are different, only update corresponding settings
    // connection type
    if (config->connection!=new_config.connection) {
        config->connection = new_config.connection;
        ini_puts("Settings", "connection", config->connection, file_path);
    }
    // mono_mode
    if (config->mono_mode!=new_config.mono_mode) {
        config->mono_mode = new_config.mono_mode;
        ini_puts("Settings", "mono_mode", (config->mono_mode)?"true":"false", file_path);
    }
    // poly_mode
    if (config->poly_mode!=new_config.poly_mode) {
        config->poly_mode = new_config.poly_mode;
        ini_puts("Settings", "poly_mode", (config->(poly_mode))?"true":"false", file_path);
    }
    // breath_ctrl_fn
    if (config->breath_ctrl_fn!=new_config.breath_ctrl_fn) {
        config->breath_ctrl_fn = new_config.breath_ctrl_fn;
        ini_putl("MIDIMappings", "breath_controller", config->breath_ctrl_fn, file_path);
    }
    // bite_ctrl_fn
    if (config->bite_ctrl_fn!=new_config.bite_ctrl_fn) {
        config->bite_ctrl_fn = new_config.bite_ctrl_fn;
        ini_putl("MIDIMappings", "bite_controller", config->bite_ctrl_fn, file_path);
    }
    // extra_ctrl_fn
    if (config->extra_ctrl_fn!=new_config.extra_ctrl_fn) {
        config->extra_ctrl_fn = new_config.extra_ctrl_fn;
        ini_putl("MIDIMappings", "extra_controller", config->extra_ctrl_fn, file_path);
    }
    // note_on_th
    if (config->note_on_th!=new_config.note_on_th) {
        config->note_on_th = new_config.note_on_th;
        ini_putl("Calibration", "note_on_threshold", config->note_on_th, file_path);
    }
    // note_off_th
    if (config->note_off_th!=new_config.note_off_th) {
        config->note_off_th = new_config.note_off_th;
        ini_putl("Calibration", "note_off_threshold", config->note_off_th, file_path);
    }
    // breath_curve_in
    bool update = false;
    for (int i=0; i < CAL_CURVE_SIZE; i++) {
        if (config->breath_curve_in[i]!=new_config.breath_curve_in[i])
        {
            config->breath_curve_in[i] = new_config.breath_curve_in[i];
            update = true;
        }
    }
    if (update) {
        char tmp[128];
        int offset = snprintf(tmp,sizeof(tmp),"%d",config->breath_curve_in[0]);
        for (i=1;i<CAL_CURVE_SIZE;i++) {
            offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%.1f",config->breath_curve_in[i]);
        }
        ini_puts("Calibration","breath_curve_in",tmp,file_path);
    }
    // breath_curve_out
    update = false;
    for (int i=0; i < CAL_CURVE_SIZE; i++) {
        if (config->breath_curve_out[i]!=new_config.breath_curve_out[i])
        {
            config->breath_curve_out[i] = new_config.breath_curve_out[i];
            update = true;
        }
    }
    if (update) {
        char tmp[128];
        int offset = snprintf(tmp,sizeof(tmp),"%d",config->breath_curve_out[0]);
        for (i=1;i<CAL_CURVE_SIZE;i++) {
            offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%d",config->breath_curve_out[i]);
        }
        ini_puts("Calibration","breath_curve_out",tmp,file_path);
    }
    // bite_curve_in
    update = false;
    for (int i=0; i < CAL_CURVE_SIZE; i++) {
        if (config->bite_curve_in[i]!=new_config.bite_curve_in[i])
        {
            config->bite_curve_in[i] = new_config.bite_curve_in[i];
            update = true;
        }
    }
    if (update) {
        char tmp[128];
        int offset = snprintf(tmp,sizeof(tmp),"%d",config->bite_curve_in[0]);
        for (i=1;i<CAL_CURVE_SIZE;i++) {
            offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%.1f",config->bite_curve_in[i]);
        }
        ini_puts("Calibration","bite_curve_in",tmp,file_path);
    }
    // bite_curve_out
    update = false;
    for (int i=0; i < CAL_CURVE_SIZE; i++) {
        if (config->bite_curve_out[i]!=new_config.bite_curve_out[i])
        {
            config->bite_curve_out[i] = new_config.bite_curve_out[i];
            update = true;
        }
    }
    if (update) {
        char tmp[128];
        int offset = snprintf(tmp,sizeof(tmp),"%d",config->bite_curve_out[0]);
        for (i=1;i<CAL_CURVE_SIZE;i++) {
            offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%d",config->bite_curve_out[i]);
        }
        ini_puts("Calibration","bite_curve_out",tmp,file_path);
    }
    // extra_ctrl_curve_in
    update = false;
    for (int i=0; i < CAL_CURVE_SIZE; i++) {
        if (config->extra_ctrl_curve_in[i]!=new_config.extra_ctrl_curve_in[i])
        {
            config->extra_ctrl_curve_in[i] = new_config.extra_ctrl_curve_in[i];
            update = true;
        }
    }
    if (update) {
        char tmp[128];
        int offset = snprintf(tmp,sizeof(tmp),"%d",config->extra_ctrl_curve_in[0]);
        for (i=1;i<CAL_CURVE_SIZE;i++) {
            offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%d",config->extra_ctrl_curve_in[i]);
        }
        ini_puts("Calibration","extra_ctrl_curve_in",tmp,file_path);
    }
    // extra_ctrl_curve_out
    update = false;
    for (int i=0; i < CAL_CURVE_SIZE; i++) {
        if (config->extra_ctrl_curve_out[i]!=new_config.extra_ctrl_curve_out[i])
        {
            config->extra_ctrl_curve_out[i] = new_config.extra_ctrl_curve_out[i];
            update = true;
        }
    }
    if (update) {
        char tmp[128];
        int offset = snprintf(tmp,sizeof(tmp),"%d",config->extra_ctrl_curve_out[0]);
        for (i=1;i<CAL_CURVE_SIZE;i++) {
            offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%d",config->extra_ctrl_curve_out[i]);
        }
        ini_puts("Calibration","extra_ctrl_curve_out",tmp,file_path);
    }
}

void write_config_file(struct evi_config_t * config) {
    /* For writing entire file at once */
    ini_puts("Settings", "connection", config->connection, file_path);
    ini_puts("Settings", "mono_mode", (config->mono_mode)?"true":"false", file_path);
    ini_puts("Settings", "poly_mode", (config->(poly_mode))?"true":"false", file_path);
    ini_putl("MIDIMappings", "breath_controller", config->breath_ctrl_fn, file_path);
    ini_putl("MIDIMappings", "bite_controller", config->bite_ctrl_fn, file_path);
    ini_putl("MIDIMappings", "extra_controller", config->extra_ctrl_fn, file_path);
    ini_putl("Calibration", "note_on_threshold", config->note_on_th, file_path);
    ini_putl("Calibration", "note_off_threshold", config->note_off_th, file_path);
    // calibration curves
    // breath curve in
    char tmp[128];
    int offset = snprintf(tmp,sizeof(tmp),"%d",config->breath_curve_in[0]);
    for (i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%.1f",config->breath_curve_in[i]);
    }
    ini_puts("Calibration","breath_curve_in",tmp,file_path);
    // breath curve out
    tmp[0]='\0';
    offset = snprintf(tmp,sizeof(tmp),"%d",config->breath_curve_out[0]);
    for (i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%d",config->breath_curve_out[i]);
    }
    ini_puts("Calibration","breath_curve_out",tmp,file_path);
    // bite curve in
    tmp[0]='\0';
    offset = snprintf(tmp,sizeof(tmp),"%d",config->bite_curve_in[0]);
    for (i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%.1f",config->bite_curve_in[i]);
    }
    ini_puts("Calibration","bite_curve_in",tmp,file_path);
    // bite curve out
    tmp[0]='\0';
    offset = snprintf(tmp,sizeof(tmp),"%d",config->bite_curve_out[0]);
    for (i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%d",config->bite_curve_out[i]);
    }
    ini_puts("Calibration","bite_curve_out",tmp,file_path);
    // extra ctrl curve in
    tmp[0]='\0';
    offset = snprintf(tmp,sizeof(tmp),"%d",config->extra_ctrl_curve_in[0]);
    for (i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%d",config->extra_ctrl_curve_in[i]);
    }
    ini_puts("Calibration","extra_ctrl_curve_in",tmp,file_path);
    // extra ctrl curve out
    tmp[0]='\0';
    offset = snprintf(tmp,sizeof(tmp),"%d",config->extra_ctrl_curve_out[0]);
    for (i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%d",config->extra_ctrl_curve_out[i]);
    }
    ini_puts("Calibration","extra_ctrl_curve_out",tmp,file_path);
}

