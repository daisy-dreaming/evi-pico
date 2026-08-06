#include "config.h"

// default values
#define DEFAULT_CONNECTION_TYPE 0 // 0 = usb (default), 1 = bluetooth
#define DEFAULT_T_DEGLITCH_MS 40
#define DEFAULT_T_BUTTON_CLICK_MS 100
#define DEFAULT_GROUP 0
#define DEFAULT_CHANNEL 0
#define DEFAULT_PROGRAM 0
#define DEFAULT_BANK 0
#define DEFAULT_MONO_POLY_MODE 0  // 0 = mono, 1 = poly
#define DEFAULT_VELOCITY_MAPPING 2
#define DEFAULT_PORTAMENTO_MAPPING 3
#define DEFAULT_SUSTAIN_MAPPING 4
#define DEFAULT_CH_VOLUME_MAPPING 1
#define DEFAULT_CH_VOLUME 100
#define NOT_ACTIVE -1
// #define DEFAULT_BREATH_CTRL_FN 0x02
// #define DEFAULT_BITE_CTRL_FN   0x41
// #define DEFAULT_EXTRA_CTRL_FN  0x01
#define DEFAULT_NOTE_ON_TH  0x0100
#define DEFAULT_NOTE_OFF_TH 0x0200

evi_config_t *evi_config;

// lfs/config initialization
struct lfs_config *lfs_cfg;
lfs_t lfs;
lfs_file_t *config_file;
static bool lfs_is_mounted = false;

static char *dir_path = "/config";
static char *file_path = "/config/EVI_Pi.cfg";

const char mapping_names[5][32] = {"None", "Constant", "Breath Sensor", "Bite Sensor", "Lip/Embouchure Sensor"};

void init_lfs(void) {
    lfs_cfg = pico_lfs_init(FLASH_OFFSET, FS_SIZE);
    if (!lfs_cfg) {
        panic("out of memory");
    }

    /* Initialize filesystem */
    int err = lfs_mount(&lfs, lfs_cfg);
    if (err == LFS_ERR_OK) {
        lfs_is_mounted = true;
    }
    else {
        /* Format new FS if needed */
        err = lfs_format(&lfs, lfs_cfg);
        if (err != LFS_ERR_OK) {
            panic("failed to format filesystem");
        }
        err = lfs_mount(&lfs, lfs_cfg);
        if (err == LFS_ERR_OK) {
            lfs_is_mounted = true;
        }
        else {
            panic("failed to mount new filesystem");
        }
    }
}

// Returns true if the file or directory exists
static inline bool path_exists(const char *path) {
    struct lfs_info info;
    // lfs_stat returns 0 on success, or a negative error code on failure
    int err = lfs_stat(&lfs, path, &info);
    if (err == LFS_ERR_NOENT) {
        return false; // File distinctly does not exist
    } else if (err < 0) {
        printf("An error occurred: %d\n", err);
        return false; // Handle other errors (e.g., IO errors) as non-existent or exceptional
    }
    return true; // File exists
}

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

static inline void init_default_config(evi_config_t * config) {
    char * connection_type = (DEFAULT_CONNECTION_TYPE) ? "bluetooth" : "usb";
    strcpy(config->connection,connection_type);
    config->t_deglitch_ms = DEFAULT_T_DEGLITCH_MS;
    config->t_button_click_ms = DEFAULT_T_BUTTON_CLICK_MS;
    config->group = DEFAULT_GROUP;
    config->channel = DEFAULT_CHANNEL;
    config->program = DEFAULT_PROGRAM;
    config->bank = DEFAULT_BANK;
    char * mono_poly_mode = (DEFAULT_MONO_POLY_MODE) ? "poly" : "mono";
    strcpy(config->mono_poly_mode,mono_poly_mode);
    config->breath_ctrl  = NO_MAPPING;
    config->bc_default   = NOT_ACTIVE;
    config->velocity     = BREATH_CTRL;
    config->vel_default  = NOT_ACTIVE;
    config->pressure     = NO_MAPPING;
    config->pres_default = NOT_ACTIVE;
    config->portamento   = BITE_CTRL;
    config->port_default = NOT_ACTIVE;
    config->sustain      = EXTRA_CTRL;
    config->sus_th       = 0x00001000;
    config->mod_wheel    = NO_MAPPING;
    config->mw_default   = NOT_ACTIVE;
    config->filter       = NO_MAPPING;
    config->fltr_default = NOT_ACTIVE;
    config->foot_ctrl    = NO_MAPPING;
    config->fc_default   = NOT_ACTIVE;
    config->ch_volume    = CONST;
    config->chv_default  = DEFAULT_CH_VOLUME;
    config->exp_ctrl     = NO_MAPPING;
    config->ec_default   = NOT_ACTIVE;
    config->note_on_th   = DEFAULT_NOTE_ON_TH;
    config->note_off_th  = DEFAULT_NOTE_OFF_TH;
    for (int i=0; i<CAL_CURVE_SIZE; i++) {
        config->breath_curve_in[i] = default_breath_curve_in[i];
        config->breath_curve_out[i] = default_breath_curve_out[i];
        config->bite_curve_in[i]  = default_bite_curve_in[i];
        config->bite_curve_out[i] = default_bite_curve_out[i];
        config->extra_ctrl_curve_in[i]  = default_extra_ctrl_curve_in[i];
        config->extra_ctrl_curve_out[i] = default_extra_ctrl_curve_out[i];
    }
}

static inline int parse_config(const char *Section, const char *Key, const char *Value,evi_config_t *config) {
    char *endptr;
    // Check sections
    // Device
    if (strcmp(Section,"Device")==0) {
        // Check keys
        if (strcmp(Key,"connection")==0) {
            strcpy(config->connection,Value);
        }
        if (strcmp(Key,"t_deglitch_ms")==0) {
            config->t_deglitch_ms = strtol(Value,&endptr,0);
        }
        if (strcmp(Key,"t_button_click_ms")==0) {
            config->t_button_click_ms = strtol(Value,&endptr,0);
        }
    }
    // MIDI
    else if (strcmp(Section,"MIDI")==0) {
        if (strcmp(Key,"group")==0) {
            config->group = strtol(Value,&endptr,0);
        }
        else if (strcmp(Key,"channel")==0) {
            config->channel = strtol(Value,&endptr,0);
        }
        else if (strcmp(Key,"program")==0) {
            config->program = strtol(Value,&endptr,0);
        }
        else if (strcmp(Key,"bank")==0) {
            config->bank = strtol(Value,&endptr,0);
        }
        else if(strcmp(Key,"mono_poly_mode")==0) {
            strcpy(config->mono_poly_mode,Value);
        }
    }
    else if (strcmp(Section,"Mappings")==0) {
        // breath controller
        if (strcmp(Key,"breath_ctrl")==0)
            config->breath_ctrl = strtol(Value,&endptr,0);
        else if (strcmp(Key,"bc_default")==0)
            config->bc_default = strtol(Value,&endptr,0);
        // velocity
        else if (strcmp(Key,"velocity")==0)
            config->velocity = strtol(Value,&endptr,0);
        else if (strcmp(Key,"vel_default")==0)
            config->vel_default = strtol(Value,&endptr,0);
        // pressure
        else if (strcmp(Key,"pressure")==0)
            config->pressure = strtol(Value,&endptr,0);
        else if (strcmp(Key,"pres_default")==0)
            config->pres_default = strtol(Value,&endptr,0);
        // portamento
        else if (strcmp(Key,"portamento")==0)
            config->portamento = strtol(Value,&endptr,0);
        else if (strcmp(Key,"port_default")==0)
            config->port_default = strtol(Value,&endptr,0);
        // sustain
        else if (strcmp(Key,"sustain")==0)
            config->sustain = strtol(Value,&endptr,0);
        else if (strcmp(Key,"sus_th")==0)
            config->sus_th = strtol(Value,&endptr,0);
        // modulation wheel
        else if (strcmp(Key,"mod_wheel")==0)
            config->mod_wheel = strtol(Value,&endptr,0);
        else if (strcmp(Key,"mw_default")==0)
            config->mw_default = strtol(Value,&endptr,0);
        // filter cutoff
        else if (strcmp(Key,"filter")==0)
            config->filter = strtol(Value,&endptr,0);
        else if (strcmp(Key,"fltr_default")==0)
            config->fltr_default = strtol(Value,&endptr,0);
        // foot controller
        else if (strcmp(Key,"foot_ctrl")==0)
            config->foot_ctrl = strtol(Value,&endptr,0);
        else if (strcmp(Key,"fc_default")==0)
            config->fc_default = strtol(Value,&endptr,0);
        // channel volume
        else if (strcmp(Key,"ch_volume")==0)
            config->ch_volume = strtol(Value,&endptr,0);
        else if (strcmp(Key,"chv_default")==0)
            config->chv_default = strtol(Value,&endptr,0);
        // expression controller
        else if (strcmp(Key,"exp_ctrl")==0)
            config->exp_ctrl = strtol(Value,&endptr,0);
        else if (strcmp(Key,"ec_default")==0)
            config->ec_default = strtol(Value,&endptr,0);
    }
    // Calibration
    else if (strcmp(Section,"Calibration")==0) {
        if (strcmp(Key,"note_on_threshold")==0)
            config->note_on_th = strtol(Value,&endptr,0);
        else if (strcmp(Key,"note_off_threshold")==0)
            config->note_off_th = strtol(Value,&endptr,0);
        else if (strcmp(Key,"breath_curve_in")==0)
        {
            char val_buffer[128];
            strncpy(val_buffer, Value, sizeof(val_buffer) - 1);
            val_buffer[sizeof(val_buffer) - 1] = '\0';
            char *tok = strtok(val_buffer,",");
            for (int i=0; i < CAL_CURVE_SIZE; i++) {
                if (tok!=NULL) {
                    config->breath_curve_in[i] = strtof(tok,&endptr);
                    tok = strtok(NULL,",");
                }
                else break;
            }
        }
        else if (strcmp(Key,"breath_curve_out")==0)
        {
            char val_buffer[128];
            strncpy(val_buffer, Value, sizeof(val_buffer) - 1);
            val_buffer[sizeof(val_buffer) - 1] = '\0';
            char *tok = strtok(val_buffer,",");
            for (int i=0; i < CAL_CURVE_SIZE; i++) {
                if (tok!=NULL) {
                    config->breath_curve_out[i] = strtol(tok,&endptr,0);
                    tok = strtok(NULL,",");
                }
                else break;
            }
        }
        else if (strcmp(Key,"bite_curve_in")==0)
        {
            char val_buffer[128];
            strncpy(val_buffer, Value, sizeof(val_buffer) - 1);
            val_buffer[sizeof(val_buffer) - 1] = '\0';
            char *tok = strtok(val_buffer,",");
            for (int i=0; i < CAL_CURVE_SIZE; i++) {
                if (tok!=NULL) {
                    config->bite_curve_in[i] = strtof(tok,&endptr);
                    tok = strtok(NULL,",");
                }
                else break;
            }
        }
        else if (strcmp(Key,"bite_curve_out")==0)
        {
            char val_buffer[128];
            strncpy(val_buffer, Value, sizeof(val_buffer) - 1);
            val_buffer[sizeof(val_buffer) - 1] = '\0';
            char *tok = strtok(val_buffer,",");
            for (int i=0; i < CAL_CURVE_SIZE; i++) {
                if (tok!=NULL) {
                    config->bite_curve_out[i] = strtol(tok,&endptr,0);
                    tok = strtok(NULL,",");
                }
                else
                    break;
            }
        }
        else if (strcmp(Key,"extra_ctrl_curve_in")==0)
        {
            char val_buffer[128];
            strncpy(val_buffer, Value, sizeof(val_buffer) - 1);
            val_buffer[sizeof(val_buffer) - 1] = '\0';
            char *tok = strtok(val_buffer,",");
            for (int i=0; i < CAL_CURVE_SIZE; i++) {
                if (tok!=NULL) {
                    config->extra_ctrl_curve_in[i] = strtol(tok,&endptr,0);
                    tok = strtok(NULL,",");
                }
                else
                    break;
            }
        }
        else if (strcmp(Key,"extra_ctrl_curve_out")==0)
        {
            char val_buffer[128];
            strncpy(val_buffer, Value, sizeof(val_buffer) - 1);
            val_buffer[sizeof(val_buffer) - 1] = '\0';
            char *tok = strtok(val_buffer,",");
            for (int i=0; i < CAL_CURVE_SIZE; i++) {
                if (tok!=NULL) {
                    config->extra_ctrl_curve_out[i] = strtol(tok,&endptr,0);
                    tok = strtok(NULL,",");
                }
                else
                    break;
            }
        }
    }
    return 1; // always return 1 for now, not sure what errors might pop up that should return 0 to break ini read loop
}

static inline void read_config_file(evi_config_t *config) {
    // Check if directory and file config exists
    INI_CALLBACK callback_ptr;
    callback_ptr = (INI_CALLBACK) &parse_config;
    if (path_exists(file_path)) {
        int err = ini_browse(callback_ptr,config,file_path);
        if (!err) {
            printf("Parsing config file failed. Resetting to defaults.");
            init_default_config(config);
            write_config_file(config);
        }
    }
    // Use defaults if no config file
    else {
        printf("Config file not found. Using defaults.");
        if (!path_exists(dir_path)) {
            // Create directory
            lfs_mkdir(&lfs,dir_path);
        }
        init_default_config(config);
        write_config_file(config);
    }
}

int init_config(evi_config_t *config) {
    if (lfs_is_mounted) {
        read_config_file(config);
        return 1;
    }
    else {
        printf("lfs not initialized, attempting re-initialization to use defaults\n");
        init_lfs();
        // use read_config_file since it has structure to write path directories already
        read_config_file(config);
        return -1;
    }
}

void update_config(evi_config_t *config, evi_config_t new_config) {
    // Check which values are different, only update corresponding settings
    // connection type - check if usb connected before configuring as usb connection
    bool usb_power = cyw43_arch_gpio_get(CYW43_WL_GPIO_VBUS_PIN);
    if (!usb_power && strcmp(new_config.connection,"usb")) {
        strcpy(new_config.connection,"bluetooth");
    }
    if (config->connection!=new_config.connection) {
        strcpy(config->connection,new_config.connection);
        ini_puts("Device", "connection", config->connection, file_path);
    }
    if (config->t_deglitch_ms!=new_config.t_deglitch_ms) {
        config->t_deglitch_ms = new_config.t_deglitch_ms;
        ini_putl("Device", "t_deglitch_ms", config->t_deglitch_ms, file_path);
    }
    if (config->t_button_click_ms!=new_config.t_button_click_ms) {
        config->t_button_click_ms = new_config.t_button_click_ms;
        ini_putl("Device", "t_button_click_ms", config->t_button_click_ms, file_path);
    }
    if (config->group!=new_config.group) {
        config->group = new_config.group;
        ini_putl("MIDI", "group", config->group, file_path);
    }
    if (config->channel!=new_config.channel) {
        config->channel = new_config.channel;
        ini_putl("MIDI", "channel", config->channel, file_path);
    }
    if (config->program!=new_config.program) {
        config->program = new_config.program;
        ini_putl("MIDI", "program", config->program, file_path);
    }
    if (config->bank!=new_config.bank) {
        config->bank = new_config.bank;
        ini_putl("MIDI", "bank", config->bank, file_path);
    }
    // mono/poly mode
    if (config->mono_poly_mode!=new_config.mono_poly_mode) {
        strcpy(config->mono_poly_mode,new_config.mono_poly_mode);
        ini_puts("MIDI", "mono_poly_mode", config->mono_poly_mode, file_path);
    }
    if (config->breath_ctrl!=new_config.breath_ctrl) {
        config->breath_ctrl = new_config.breath_ctrl;
        ini_putl("Mappings","breath_ctrl",config->breath_ctrl,file_path);
    }
    if (config->bc_default!=new_config.bc_default) {
        config->bc_default = new_config.bc_default;
        ini_putl("Mappings","bc_default",config->bc_default,file_path);
    }
    if (config->velocity!=new_config.velocity) {
        config->velocity = new_config.velocity;
        ini_putl("Mappings","velocity",config->velocity,file_path);
    }
    if (config->vel_default!=new_config.vel_default) {
        config->vel_default = new_config.vel_default;
        ini_putl("Mappings","vel_default",config->vel_default,file_path);
    }
    if (config->pressure!=new_config.pressure) {
        config->pressure = new_config.pressure;
        ini_putl("Mappings","pressure",config->pressure,file_path);
    }
    if (config->pres_default!=new_config.pres_default) {
        config->pres_default = new_config.pres_default;
        ini_putl("Mappings","pres_default",config->pres_default,file_path);
    }
    if (config->portamento!=new_config.portamento) {
        config->portamento = new_config.portamento;
        ini_putl("Mappings","portamento",config->portamento,file_path);
    }
    if (config->port_default!=new_config.port_default) {
        config->port_default = new_config.port_default;
        ini_putl("Mappings","port_default",config->port_default,file_path);
    }
    if (config->sustain!=new_config.sustain) {
        config->sustain = new_config.sustain;
        ini_putl("Mappings","sustain",config->sustain,file_path);
    }
    if (config->sus_th!=new_config.sus_th) {
        config->sus_th = new_config.sus_th;
        ini_putl("Mappings","sus_th",config->sus_th,file_path);
    }
    if (config->mod_wheel!=new_config.mod_wheel) {
        config->mod_wheel = new_config.mod_wheel;
        ini_putl("Mappings","mod_wheel",config->mod_wheel,file_path);
    }
    if (config->mw_default!=new_config.mw_default) {
        config->mw_default = new_config.mw_default;
        ini_putl("Mappings","mw_default",config->mw_default,file_path);
    }
    if (config->filter!=new_config.filter) {
        config->filter = new_config.filter;
        ini_putl("Mappings","filter",config->filter,file_path);
    }
    if (config->fltr_default!=new_config.fltr_default) {
        config->fltr_default = new_config.fltr_default;
        ini_putl("Mappings","fltr_default",config->fltr_default,file_path);
    }
    // note on threshold
    if (config->note_on_th!=new_config.note_on_th) {
        config->note_on_th = new_config.note_on_th;
        ini_putl("Calibration", "note_on_threshold", config->note_on_th, file_path);
    }
    // note off threshold
    if (config->note_off_th!=new_config.note_off_th) {
        config->note_off_th = new_config.note_off_th;
        ini_putl("Calibration", "note_off_threshold", config->note_off_th, file_path);
    }
    // breath curve inputs (x)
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
        for (int i=1;i<CAL_CURVE_SIZE;i++) {
            offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%.1f",config->breath_curve_in[i]);
        }
        ini_puts("Calibration","breath_curve_in",tmp,file_path);
    }
    // breath curve outputs (y)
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
        for (int i=1;i<CAL_CURVE_SIZE;i++) {
            offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%d",config->breath_curve_out[i]);
        }
        ini_puts("Calibration","breath_curve_out",tmp,file_path);
    }
    // bite curve inputs (x)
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
        for (int i=1;i<CAL_CURVE_SIZE;i++) {
            offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%.1f",config->bite_curve_in[i]);
        }
        ini_puts("Calibration","bite_curve_in",tmp,file_path);
    }
    // bite curve outputs (y)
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
        for (int i=1;i<CAL_CURVE_SIZE;i++) {
            offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%d",config->bite_curve_out[i]);
        }
        ini_puts("Calibration","bite_curve_out",tmp,file_path);
    }
    // extra controller curve inputs (x)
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
        for (int i=1;i<CAL_CURVE_SIZE;i++) {
            offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%d",config->extra_ctrl_curve_in[i]);
        }
        ini_puts("Calibration","extra_ctrl_curve_in",tmp,file_path);
    }
    // extra controller curve outputs (y)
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
        for (int i=1;i<CAL_CURVE_SIZE;i++) {
            offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%d",config->extra_ctrl_curve_out[i]);
        }
        ini_puts("Calibration","extra_ctrl_curve_out",tmp,file_path);
    }
}

void write_config_file(evi_config_t *config) {
    /* For writing entire file at once */
    ini_puts("Device", "connection", config->connection, file_path);
    ini_putl("Device", "t_deglitch_ms", config->t_deglitch_ms, file_path);
    ini_putl("Device", "t_button_click_ms", config->t_button_click_ms, file_path);
    ini_putl("MIDI", "group", config->group, file_path);
    ini_putl("MIDI", "channel", config->channel, file_path);
    ini_putl("MIDI", "program", config->program, file_path);
    ini_putl("MIDI", "bank", config->bank, file_path);
    ini_puts("MIDI", "mono_poly_mode", config->mono_poly_mode, file_path);
    ini_putl("Mappings", "breath_ctrl", config->breath_ctrl, file_path);
    ini_putl("Mappings", "bc_default", config->bc_default, file_path);
    ini_putl("Mappings", "velocity", config->velocity, file_path);
    ini_putl("Mappings", "vel_default", config->vel_default, file_path);
    ini_putl("Mappings", "pressure", config->pressure, file_path);
    ini_putl("Mappings", "pres_default", config->pres_default, file_path);
    ini_putl("Mappings", "portamento", config->portamento, file_path);
    ini_putl("Mappings", "port_default", config->port_default, file_path);
    ini_putl("Mappings", "sustain", config->sustain, file_path);
    ini_putl("Mappings", "sus_th", config->sus_th, file_path);
    ini_putl("Mappings", "mod_wheel", config->mod_wheel, file_path);
    ini_putl("Mappings", "mw_default", config->mw_default, file_path);
    ini_putl("Mappings", "filter", config->filter, file_path);
    ini_putl("Mappings", "fltr_default", config->fltr_default, file_path);
    ini_putl("Mappings", "foot_ctrl", config->foot_ctrl, file_path);
    ini_putl("Mappings", "fc_default", config->fc_default, file_path);
    ini_putl("Mappings", "ch_volume", config->ch_volume, file_path);
    ini_putl("Mappings", "chv_default", config->chv_default, file_path);
    ini_putl("Mappings", "exp_ctrl", config->exp_ctrl, file_path);
    ini_putl("Mappings", "ec_default", config->ec_default, file_path);
    ini_putl("Calibration", "note_on_threshold", config->note_on_th, file_path);
    ini_putl("Calibration", "note_off_threshold", config->note_off_th, file_path);
    // calibration curves
    // breath curve in
    char tmp[128];
    int offset = snprintf(tmp,sizeof(tmp),"%d",config->breath_curve_in[0]);
    for (int i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%.1f",config->breath_curve_in[i]);
    }
    ini_puts("Calibration","breath_curve_in",tmp,file_path);
    // breath curve out
    tmp[0]='\0';
    offset = snprintf(tmp,sizeof(tmp),"%d",config->breath_curve_out[0]);
    for (int i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%d",config->breath_curve_out[i]);
    }
    ini_puts("Calibration","breath_curve_out",tmp,file_path);
    // bite curve in
    tmp[0]='\0';
    offset = snprintf(tmp,sizeof(tmp),"%d",config->bite_curve_in[0]);
    for (int i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%.1f",config->bite_curve_in[i]);
    }
    ini_puts("Calibration","bite_curve_in",tmp,file_path);
    // bite curve out
    tmp[0]='\0';
    offset = snprintf(tmp,sizeof(tmp),"%d",config->bite_curve_out[0]);
    for (int i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%d",config->bite_curve_out[i]);
    }
    ini_puts("Calibration","bite_curve_out",tmp,file_path);
    // extra ctrl curve in
    tmp[0]='\0';
    offset = snprintf(tmp,sizeof(tmp),"%d",config->extra_ctrl_curve_in[0]);
    for (int i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%d",config->extra_ctrl_curve_in[i]);
    }
    ini_puts("Calibration","extra_ctrl_curve_in",tmp,file_path);
    // extra ctrl curve out
    tmp[0]='\0';
    offset = snprintf(tmp,sizeof(tmp),"%d",config->extra_ctrl_curve_out[0]);
    for (int i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%d",config->extra_ctrl_curve_out[i]);
    }
    ini_puts("Calibration","extra_ctrl_curve_out",tmp,file_path);
}

