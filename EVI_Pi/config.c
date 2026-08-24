#include "config.h"

// default values
#define DEFAULT_CONNECTION_TYPE "usb"
#define DEFAULT_T_DEGLITCH_MS 50
#define DEFAULT_T_BUTTON_CLICK_MS 100
#define DEFAULT_GROUP 0
#define DEFAULT_CHANNEL 0
#define DEFAULT_PROGRAM 0
#define DEFAULT_BANK 0
#define DEFAULT_MONO_POLY_MODE "mono"  // 0 = mono, 1 = poly
#define DEFAULT_VELOCITY_MAPPING 2
#define DEFAULT_PORTAMENTO_MAPPING 3
#define DEFAULT_SUSTAIN_MAPPING 4
#define DEFAULT_CH_VOLUME_MAPPING 1
#define DEFAULT_CH_VOLUME 100
#define NOT_ACTIVE -1
// #define DEFAULT_BREATH_CTRL_FN 0x02
// #define DEFAULT_BITE_CTRL_FN   0x41
// #define DEFAULT_EXTRA_CTRL_FN  0x01
#define DEFAULT_NOTE_ON_TH  0x0200
#define DEFAULT_NOTE_OFF_TH 0x0100

evi_config_t evi_config;

// lfs/config initialization
struct lfs_config *lfs_cfg;
lfs_t lfs;
static bool lfs_is_mounted = false;

char dir_path[8] = "/config";
char file_path[24] = "/config/EVI_Pi.cfg";

const char mapping_names[5][24] = {"None", "Constant", "Breath Sensor", "Bite Sensor", "Lip/Embouchure Sensor"};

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
    0, 0.8, 1.65, 2.5, 3.3
};
static const uint32_t default_breath_curve_out[CAL_CURVE_SIZE] = {
    0x00000000, 0x40000000, 0x80000000, 0xC0000000, 0xFFFFFFFF
};
static const float default_bite_curve_in[CAL_CURVE_SIZE] = {
    0, 0.8, 1.65, 2.5, 3.3
};
static const uint32_t default_bite_curve_out[CAL_CURVE_SIZE] = {
    0x00000000, 0x40000000, 0x80000000, 0xC0000000, 0xFFFFFFFF
};
static const uint32_t default_extra_ctrl_curve_in[CAL_CURVE_SIZE] = {
    0x000000, 0x400000, 0x800000, 0xC00000, 0xFFFFFF // 24-bit
};
static const uint32_t default_extra_ctrl_curve_out[CAL_CURVE_SIZE] = {
    0x00000000, 0x40000000, 0x80000000, 0xC0000000, 0xFFFFFFFF
};

void init_default_config(evi_config_t * config) {
    strcpy(config->connection,DEFAULT_CONNECTION_TYPE);
    config->t_deglitch_ms = DEFAULT_T_DEGLITCH_MS;
    config->t_button_click_ms = DEFAULT_T_BUTTON_CLICK_MS;
    config->group = DEFAULT_GROUP;
    config->channel = DEFAULT_CHANNEL;
    config->program = DEFAULT_PROGRAM;
    config->bank = DEFAULT_BANK;
    strcpy(config->mono_poly_mode,DEFAULT_MONO_POLY_MODE);
    config->breath_ctrl  = NO_MAPPING;
    config->bc_default   = NOT_ACTIVE;
    config->velocity     = BREATH_CTRL;
    config->vel_default  = NOT_ACTIVE;
    config->pressure     = NO_MAPPING;
    config->pres_default = NOT_ACTIVE;
    config->portamento   = BITE_CTRL;
    config->port_on_th   = 0x00010000;
    config->port_off_th  = 0x00010000;
    config->port_default = NOT_ACTIVE;
    config->sustain      = EXTRA_CTRL;
    config->sus_th       = 0x00010000;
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

static inline int parse_config(const char *Section, const char *Key, const char *Value, evi_config_t *config) {
    char *endptr;
    // Check sections
    // Device
    if (strcmp(Section,"Device")==0) {
        // Check keys
        if (strcmp(Key,"connection")==0) {
            strcpy(config->connection,Value);
            return 1;
        }
        if (strcmp(Key,"t_deglitch_ms")==0) {
            config->t_deglitch_ms = strtol(Value,&endptr,0);
            return 1;
        }
        if (strcmp(Key,"t_button_click_ms")==0) {
            config->t_button_click_ms = strtol(Value,&endptr,0);
            return 1;
        }
    }
    // MIDI
    else if (strcmp(Section,"MIDI")==0) {
        if (strcmp(Key,"group")==0) {
            config->group = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"channel")==0) {
            config->channel = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"program")==0) {
            config->program = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"bank")==0) {
            config->bank = strtol(Value,&endptr,0);
            return 1;
        }
        else if(strcmp(Key,"mono_poly_mode")==0) {
            strcpy(config->mono_poly_mode,Value);
            return 1;
        }
    }
    else if (strcmp(Section,"Mappings")==0) {
        // breath controller
        if (strcmp(Key,"breath_ctrl")==0) {
            config->breath_ctrl = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"bc_default")==0) {
            config->bc_default = strtol(Value,&endptr,0);
            return 1;
        }
        // velocity
        else if (strcmp(Key,"velocity")==0) {
            config->velocity = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"vel_default")==0) {
            config->vel_default = strtol(Value,&endptr,0);
            return 1;
        }
        // pressure
        else if (strcmp(Key,"pressure")==0) {
            config->pressure = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"pres_default")==0) {
            config->pres_default = strtol(Value,&endptr,0);
            return 1;
        }
        // portamento
        else if (strcmp(Key,"portamento")==0) {
            config->portamento = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"port_on_th")==0) {
            config->port_on_th = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"port_off_th")==0) {
            config->port_off_th = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"port_default")==0) {
            config->port_default = strtol(Value,&endptr,0);
            return 1;
        }
        // sustain
        else if (strcmp(Key,"sustain")==0) {
            config->sustain = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"sus_th")==0) {
            config->sus_th = strtol(Value,&endptr,0);
            return 1;
        }
        // modulation wheel
        else if (strcmp(Key,"mod_wheel")==0) {
            config->mod_wheel = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"mw_default")==0) {
            config->mw_default = strtol(Value,&endptr,0);
            return 1;
        }
        // filter cutoff
        else if (strcmp(Key,"filter")==0) {
            config->filter = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"fltr_default")==0) {
            config->fltr_default = strtol(Value,&endptr,0);
            return 1;
        }
        // foot controller
        else if (strcmp(Key,"foot_ctrl")==0) {
            config->foot_ctrl = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"fc_default")==0) {
            config->fc_default = strtol(Value,&endptr,0);
            return 1;
        }
        // channel volume
        else if (strcmp(Key,"ch_volume")==0) {
            config->ch_volume = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"chv_default")==0) {
            config->chv_default = strtol(Value,&endptr,0);
            return 1;
        }
        // expression controller
        else if (strcmp(Key,"exp_ctrl")==0) {
            config->exp_ctrl = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"ec_default")==0) {
            config->ec_default = strtol(Value,&endptr,0);
            return 1;
        }
    }
    // Calibration
    else if (strcmp(Section,"Calibration")==0) {
        if (strcmp(Key,"note_on_threshold")==0) {
            config->note_on_th = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"note_off_threshold")==0) {
            config->note_off_th = strtol(Value,&endptr,0);
            return 1;
        }
        else if (strcmp(Key,"breath_curve_in")==0) {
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
            return 1;
        }
        else if (strcmp(Key,"breath_curve_out")==0) {
            char val_buffer[128];
            strncpy(val_buffer, Value, sizeof(val_buffer) - 1);
            val_buffer[sizeof(val_buffer) - 1] = '\0';
            char *tok = strtok(val_buffer,",");
            for (int i=0; i < CAL_CURVE_SIZE; i++) {
                if (tok!=NULL) {
                    config->breath_curve_out[i] = strtoul(tok,&endptr,0);
                    tok = strtok(NULL,",");
                }
                else break;
            }
            return 1;
        }
        else if (strcmp(Key,"bite_curve_in")==0) {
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
            return 1;
        }
        else if (strcmp(Key,"bite_curve_out")==0) {
            char val_buffer[128];
            strncpy(val_buffer, Value, sizeof(val_buffer) - 1);
            val_buffer[sizeof(val_buffer) - 1] = '\0';
            char *tok = strtok(val_buffer,",");
            for (int i=0; i < CAL_CURVE_SIZE; i++) {
                if (tok!=NULL) {
                    config->bite_curve_out[i] = strtoul(tok,&endptr,0);
                    tok = strtok(NULL,",");
                }
                else
                    break;
            }
            return 1;
        }
        else if (strcmp(Key,"extra_ctrl_curve_in")==0) {
            char val_buffer[128];
            strncpy(val_buffer, Value, sizeof(val_buffer) - 1);
            val_buffer[sizeof(val_buffer) - 1] = '\0';
            char *tok = strtok(val_buffer,",");
            for (int i=0; i < CAL_CURVE_SIZE; i++) {
                if (tok!=NULL) {
                    config->extra_ctrl_curve_in[i] = strtoul(tok,&endptr,0);
                    tok = strtok(NULL,",");
                }
                else
                    break;
            }
            return 1;
        }
        else if (strcmp(Key,"extra_ctrl_curve_out")==0) {
            char val_buffer[128];
            strncpy(val_buffer, Value, sizeof(val_buffer) - 1);
            val_buffer[sizeof(val_buffer) - 1] = '\0';
            char *tok = strtok(val_buffer,",");
            for (int i=0; i < CAL_CURVE_SIZE; i++) {
                if (tok!=NULL) {
                    config->extra_ctrl_curve_out[i] = strtoul(tok,&endptr,0);
                    tok = strtok(NULL,",");
                }
                else
                    break;
            }
            return 1;
        }
    }
    else {
        return 0; // return 0 if no hits to stop
    }
}

void read_config_file(evi_config_t *config) {
    // Check if directory and file config exists
    if (path_exists(file_path)) {
        INI_CALLBACK callback_ptr;
        callback_ptr = (INI_CALLBACK) &parse_config;
        int err = ini_browse(callback_ptr,config,file_path);
        if (!err) {
            printf("Parsing config file failed. Resetting to defaults.");
            init_default_config(config);
            write_config_file(*config);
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
        write_config_file(*config);
    }
}

void write_config_file(evi_config_t config) {
    // Check that directory exists
    if (!path_exists(dir_path)) {
        lfs_mkdir(&lfs,dir_path);
        // Create empty file
        lfs_file_t config_file;
        lfs_file_open(&lfs,&config_file,file_path,LFS_O_WRONLY | LFS_O_CREAT);
        lfs_file_write(&lfs,&config_file,'\0',1);
        lfs_file_close(&lfs,&config_file);
    }
    /* For writing entire file at once */
    int err;
    err = ini_puts("Device", "connection", config.connection, file_path);
    if (!err) {
        printf("Failed to write connection to config file\n");
    }
    err = ini_putl("Device", "t_deglitch_ms", config.t_deglitch_ms, file_path);
    if (!err) {
        printf("Failed to write deglitch time to config file\n");
    }
    err = ini_putl("Device", "t_button_click_ms", config.t_button_click_ms, file_path);
    if (!err) {
        printf("Failed to write button-click time to config file\n");
    }
    err = ini_putl("MIDI", "group", config.group, file_path);
    if (!err) {
        printf("Failed to write group to config file\n");
    }
    err = ini_putl("MIDI", "channel", config.channel, file_path);
    if (!err) {
        printf("Failed to write channel to config file\n");
    }
    err = ini_putl("MIDI", "program", config.program, file_path);
    if (!err) {
        printf("Failed to write program to config file\n");
    }
    err = ini_putl("MIDI", "bank", config.bank, file_path);
    if (!err) {
        printf("Failed to write bank to config file\n");
    }
    err = ini_puts("MIDI", "mono_poly_mode", config.mono_poly_mode, file_path);
    if (!err) {
        printf("Failed to write mono/poly mode to config file\n");
    }
    err = ini_putl("Mappings", "breath_ctrl", config.breath_ctrl, file_path);
    if (!err) {
        printf("Failed to write breath controller mapping to config file\n");
    }
    err = ini_putl("Mappings", "bc_default", config.bc_default, file_path);
    if (!err) {
        printf("Failed to write breath controller default to config file\n");
    }
    err = ini_putl("Mappings", "velocity", config.velocity, file_path);
    if (!err) {
        printf("Failed to write velocity mapping to config file\n");
    }
    err = ini_putl("Mappings", "vel_default", config.vel_default, file_path);
    if (!err) {
        printf("Failed to write velocity default to config file\n");
    }
    err = ini_putl("Mappings", "pressure", config.pressure, file_path);
    if (!err) {
        printf("Failed to write pressure mapping to config file\n");
    }
    err = ini_putl("Mappings", "pres_default", config.pres_default, file_path);
    if (!err) {
        printf("Failed to write pressure default to config file\n");
    }
    err = ini_putl("Mappings", "portamento", config.portamento, file_path);
    if (!err) {
        printf("Failed to write portamento mapping to config file\n");
    }
    err = ini_putl("Mappings", "port_on_th", config.port_default, file_path);
    if (!err) {
        printf("Failed to write portamento on threshold to config file\n");
    }
    err = ini_putl("Mappings", "port_off_th", config.port_default, file_path);
    if (!err) {
        printf("Failed to write portamento off threshold to config file\n");
    }
    err = ini_putl("Mappings", "port_default", config.port_default, file_path);
    if (!err) {
        printf("Failed to write portamento default to config file\n");
    }
    err = ini_putl("Mappings", "sustain", config.sustain, file_path);
    if (!err) {
        printf("Failed to write sustain mapping to config file\n");
    }
    err = ini_putl("Mappings", "sus_th", config.sus_th, file_path);
    if (!err) {
        printf("Failed to write sustain threshold to config file\n");
    }
    err = ini_putl("Mappings", "mod_wheel", config.mod_wheel, file_path);
    if (!err) {
        printf("Failed to write modulation wheel mapping to config file\n");
    }
    err = ini_putl("Mappings", "mw_default", config.mw_default, file_path);
    if (!err) {
        printf("Failed to write mod wheel default to config file\n");
    }
    err = ini_putl("Mappings", "filter", config.filter, file_path);
    if (!err) {
        printf("Failed to write filter cutoff mapping to config file\n");
    }
    err = ini_putl("Mappings", "fltr_default", config.fltr_default, file_path);
    if (!err) {
        printf("Failed to write filter cutoff default to config file\n");
    }
    err = ini_putl("Mappings", "foot_ctrl", config.foot_ctrl, file_path);
    if (!err) {
        printf("Failed to write foot controller mapping to config file\n");
    }
    err = ini_putl("Mappings", "fc_default", config.fc_default, file_path);
    if (!err) {
        printf("Failed to write foot controller default to config file\n");
    }
    err = ini_putl("Mappings", "ch_volume", config.ch_volume, file_path);
    if (!err) {
        printf("Failed to write channel volume mapping to config file\n");
    }
    err = ini_putl("Mappings", "chv_default", config.chv_default, file_path);
    if (!err) {
        printf("Failed to write channel volume default to config file\n");
    }
    err = ini_putl("Mappings", "exp_ctrl", config.exp_ctrl, file_path);
    if (!err) {
        printf("Failed to write expression controller mapping to config file\n");
    }
    err = ini_putl("Mappings", "ec_default", config.ec_default, file_path);
    if (!err) {
        printf("Failed to write expression controller default to config file\n");
    }
    err = ini_putl("Calibration", "note_on_threshold", config.note_on_th, file_path);
    if (!err) {
        printf("Failed to write note-on threshold to config file\n");
    }
    err = ini_putl("Calibration", "note_off_threshold", config.note_off_th, file_path);
    if (!err) {
        printf("Failed to write note-off threshold to config file\n");
    }
    // calibration curves
    // breath curve in
    char tmp[128];
    int offset = snprintf(tmp,sizeof(tmp),"%0.3f",config.breath_curve_in[0]);
    for (int i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%0.3f",config.breath_curve_in[i]);
    }
    err = ini_puts("Calibration","breath_curve_in",tmp,file_path);
    if (!err) {
        printf("Failed to write note-off threshold to config file\n");
    }
    // breath curve out
    tmp[0]='\0';
    offset = snprintf(tmp,sizeof(tmp),"0x%08X",config.breath_curve_out[0]);
    for (int i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",0x%08X",config.breath_curve_out[i]);
    }
    err = ini_puts("Calibration","breath_curve_out",tmp,file_path);
    if (!err) {
        printf("Failed to write note-off threshold to config file\n");
    }
    // bite curve in
    tmp[0]='\0';
    offset = snprintf(tmp,sizeof(tmp),"%0.3f",config.bite_curve_in[0]);
    for (int i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",%0.3f",config.bite_curve_in[i]);
    }
    err = ini_puts("Calibration","bite_curve_in",tmp,file_path);
    if (!err) {
        printf("Failed to write note-off threshold to config file\n");
    }
    // bite curve out
    tmp[0]='\0';
    offset = snprintf(tmp,sizeof(tmp),"0x%08X",config.bite_curve_out[0]);
    for (int i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",0x%08X",config.bite_curve_out[i]);
    }
    err = ini_puts("Calibration","bite_curve_out",tmp,file_path);
    if (!err) {
        printf("Failed to write note-off threshold to config file\n");
    }
    // extra ctrl curve in
    tmp[0]='\0';
    offset = snprintf(tmp,sizeof(tmp),"0x%06X",config.extra_ctrl_curve_in[0]);
    for (int i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",0x%06X",config.extra_ctrl_curve_in[i]);
    }
    err = ini_puts("Calibration","extra_ctrl_curve_in",tmp,file_path);
    if (!err) {
        printf("Failed to write note-off threshold to config file\n");
    }
    // extra ctrl curve out
    tmp[0]='\0';
    offset = snprintf(tmp,sizeof(tmp),"0x%08X",config.extra_ctrl_curve_out[0]);
    for (int i=1;i<CAL_CURVE_SIZE;i++) {
        offset += snprintf(tmp + offset,sizeof(tmp)-offset,",0x%08X",config.extra_ctrl_curve_out[i]);
    }
    err = ini_puts("Calibration","extra_ctrl_curve_out",tmp,file_path);
    if (!err) {
        printf("Failed to write note-off threshold to config file\n");
    }
}

void reset_config_file(void) {
    int err = lfs_format(&lfs,lfs_cfg);
    if (err<0) {
        printf("Error formatting LFS\n");
    }
    err = lfs_mount(&lfs,lfs_cfg);
    if (err<0) {
        printf("Error mounting LFS\n");
    }
    lfs_mkdir(&lfs,dir_path);
    init_default_config(&evi_config);
    write_config_file(evi_config);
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
    int err = 0;
    printf("Updating config...\n");
    bool usb_power = cyw43_arch_gpio_get(CYW43_WL_GPIO_VBUS_PIN);
    printf("Usb power detect: %d\n", usb_power);
    if (!usb_power && strcmp(new_config.connection, "usb")) {
        strcpy(new_config.connection, "bluetooth");
    }
    printf("%s connection selected\n", new_config.connection);
    if (config->connection != new_config.connection) {
        strcpy(config->connection, new_config.connection);
        led_blink_double(100);
        err = ini_puts("Device", "connection", config->connection, file_path);
        led_blink_triple(100);
        if (err) {
            printf("Connection written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("%d ms deglitch time set\n", new_config.t_deglitch_ms);
    if (config->t_deglitch_ms != new_config.t_deglitch_ms) {
        config->t_deglitch_ms = new_config.t_deglitch_ms;
        err = ini_putl("Device", "t_deglitch_ms", config->t_deglitch_ms, file_path);
        if (err) {
            printf("Deglitch time written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("%d ms button click time set\n", new_config.t_button_click_ms);
    if (config->t_button_click_ms != new_config.t_button_click_ms) {
        config->t_button_click_ms = new_config.t_button_click_ms;
        err = ini_putl("Device", "t_button_click_ms", config->t_button_click_ms, file_path);
        if (err) {
            printf("Button click time written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("%d group set\n", new_config.group);
    if (config->group != new_config.group) {
        config->group = new_config.group;
        err = ini_putl("MIDI", "group", config->group, file_path);
        if (err) {
            printf("Group written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("%d channel set\n", new_config.channel);
    if (config->channel != new_config.channel) {
        config->channel = new_config.channel;
        err = ini_putl("MIDI", "channel", config->channel, file_path);
        if (err) {
            printf("Channel written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("%d program set\n", new_config.program);
    if (config->program != new_config.program) {
        config->program = new_config.program;
        err = ini_putl("MIDI", "program", config->program, file_path);
        if (err) {
            printf("Program written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("%d bank set\n", new_config.bank);
    if (config->bank != new_config.bank) {
        config->bank = new_config.bank;
        err = ini_putl("MIDI", "bank", config->bank, file_path);
        if (err) {
            printf("Bank written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("%s mode selected\n", new_config.mono_poly_mode);
    if (config->mono_poly_mode != new_config.mono_poly_mode) {
        strcpy(config->mono_poly_mode, new_config.mono_poly_mode);
        err = ini_puts("MIDI", "mono_poly_mode", config->mono_poly_mode, file_path);
        if (err) {
            printf("%s mode written to flash\n", new_config.mono_poly_mode);
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Breath controller mapping: %s set\n", mapping_names[new_config.breath_ctrl]);
    if (config->breath_ctrl != new_config.breath_ctrl) {
        config->breath_ctrl = new_config.breath_ctrl;
        err = ini_putl("Mappings", "breath_ctrl", config->breath_ctrl, file_path);
        if (err) {
            printf("Breath controller mapping written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Breath controller default: %d set\n", new_config.bc_default);
    if (config->bc_default != new_config.bc_default) {
        config->bc_default = new_config.bc_default;
        err = ini_putl("Mappings", "bc_default", config->bc_default, file_path);
        if (err) {
            printf("Breath controller default written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Velocity mapping: %s set\n", mapping_names[new_config.velocity]);
    if (config->velocity != new_config.velocity) {
        config->velocity = new_config.velocity;
        err = ini_putl("Mappings", "velocity", config->velocity, file_path);
        if (err) {
            printf("Velocity mapping written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Velocity default: %d set\n", new_config.vel_default);
    if (config->vel_default != new_config.vel_default) {
        config->vel_default = new_config.vel_default;
        err = ini_putl("Mappings", "vel_default", config->vel_default, file_path);
        if (err) {
            printf("Velocity default written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Pressure mapping: %s set\n", mapping_names[new_config.pressure]);
    if (config->pressure != new_config.pressure) {
        config->pressure = new_config.pressure;
        err = ini_putl("Mappings", "pressure", config->pressure, file_path);
        if (err) {
            printf("Pressure mapping written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Pressure default: %d set\n", new_config.pres_default);
    if (config->pres_default != new_config.pres_default) {
        config->pres_default = new_config.pres_default;
        err = ini_putl("Mappings", "pres_default", config->pres_default, file_path);
        if (err) {
            printf("Pressure default written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Portamento mapping: %s set\n", mapping_names[new_config.portamento]);
    if (config->portamento != new_config.portamento) {
        config->portamento = new_config.portamento;
        err = ini_putl("Mappings", "portamento", config->portamento, file_path);
        if (err) {
            printf("Portamento mapping written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Portamento on threshold: %d set\n", new_config.port_on_th);
    if (config->port_on_th != new_config.port_on_th) {
        config->port_on_th = new_config.port_on_th;
        err = ini_putl("Mappings", "port_on_th", config->port_on_th, file_path);
        if (err) {
            printf("Portamento on threshold written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Portamento off threshold: %d set\n", new_config.port_off_th);
    if (config->port_off_th != new_config.port_off_th) {
        config->port_off_th = new_config.port_off_th;
        err = ini_putl("Mappings", "port_off_th", config->port_off_th, file_path);
        if (err) {
            printf("Portamento off threshold written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Portamento default: %d set\n", new_config.port_default);
    if (config->port_default != new_config.port_default) {
        config->port_default = new_config.port_default;
        err = ini_putl("Mappings", "port_default", config->port_default, file_path);
        if (err) {
            printf("Portamento default written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Sustain mapping: %s set\n", mapping_names[new_config.sustain]);
    if (config->sustain != new_config.sustain) {
        config->sustain = new_config.sustain;
        err = ini_putl("Mappings", "sustain", config->sustain, file_path);
        if (err) {
            printf("Sustain mapping written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Sustain threshold: %d set\n", new_config.sus_th);
    if (config->sus_th != new_config.sus_th) {
        config->sus_th = new_config.sus_th;
        err = ini_putl("Mappings", "sus_th", config->sus_th, file_path);
        if (err) {
            printf("Sustain threshold written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Mod wheel mapping: %s set\n", mapping_names[new_config.mod_wheel]);
    if (config->mod_wheel != new_config.mod_wheel) {
        config->mod_wheel = new_config.mod_wheel;
        err = ini_putl("Mappings", "mod_wheel", config->mod_wheel, file_path);
        if (err) {
            printf("Mod wheel mapping written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Mod wheel default: %d set\n", new_config.mw_default);
    if (config->mw_default != new_config.mw_default) {
        config->mw_default = new_config.mw_default;
        err = ini_putl("Mappings", "mw_default", config->mw_default, file_path);
        if (err) {
            printf("Mod wheel default written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Filter mapping: %s set\n", mapping_names[new_config.filter]);
    if (config->filter != new_config.filter) {
        config->filter = new_config.filter;
        err = ini_putl("Mappings", "filter", config->filter, file_path);
        if (err) {
            printf("Filter mapping written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Filter default: %d set\n", new_config.fltr_default);
    if (config->fltr_default != new_config.fltr_default) {
        config->fltr_default = new_config.fltr_default;
        err = ini_putl("Mappings", "fltr_default", config->fltr_default, file_path);
        if (err) {
            printf("Filter default written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Foot controller mapping: %s set\n", mapping_names[new_config.foot_ctrl]);
    if (config->foot_ctrl != new_config.foot_ctrl) {
        config->foot_ctrl = new_config.foot_ctrl;
        err = ini_putl("Mappings", "foot_ctrl", config->foot_ctrl, file_path);
        if (err) {
            printf("Foot controller mapping written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Foot controller default: %d set\n", new_config.fc_default);
    if (config->fc_default != new_config.fc_default) {
        config->fc_default = new_config.fc_default;
        err = ini_putl("Mappings", "fc_default", config->fc_default, file_path);
        if (err) {
            printf("Foot controller default written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Channel volume mapping: %s set\n", mapping_names[new_config.ch_volume]);
    if (config->ch_volume != new_config.ch_volume) {
        config->ch_volume = new_config.ch_volume;
        err = ini_putl("Mappings", "ch_volume", config->ch_volume, file_path);
        if (err) {
            printf("Channel volume mapping written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Channel volume default: %d set\n", new_config.chv_default);
    if (config->chv_default != new_config.chv_default) {
        config->chv_default = new_config.chv_default;
        err = ini_putl("Mappings", "chv_default", config->chv_default, file_path);
        if (err) {
            printf("Channel volume default written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Expression controller mapping: %s set\n", mapping_names[new_config.exp_ctrl]);
    if (config->exp_ctrl != new_config.exp_ctrl) {
        config->exp_ctrl = new_config.exp_ctrl;
        err = ini_putl("Mappings", "exp_ctrl", config->exp_ctrl, file_path);
        if (err) {
            printf("Expression controller mapping written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Expression controller default: %d set\n", new_config.ec_default);
    if (config->ec_default != new_config.ec_default) {
        config->ec_default = new_config.ec_default;
        err = ini_putl("Mappings", "ec_default", config->ec_default, file_path);
        if (err) {
            printf("Expression controller default written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Note on threshold: %d set\n", new_config.note_on_th);
    if (config->note_on_th != new_config.note_on_th) {
        config->note_on_th = new_config.note_on_th;
        err = ini_putl("Calibration", "note_on_threshold", config->note_on_th, file_path);
        if (err) {
            printf("Note on threshold written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Note off threshold: %d set\n", new_config.note_off_th);
    if (config->note_off_th != new_config.note_off_th) {
        config->note_off_th = new_config.note_off_th;
        err = ini_putl("Calibration", "note_off_threshold", config->note_off_th, file_path);
        if (err) {
            printf("Note off threshold written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Breath sensor input curve set\n");
    bool update = false;
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        if (config->breath_curve_in[i] != new_config.breath_curve_in[i]) {
            config->breath_curve_in[i] = new_config.breath_curve_in[i];
            update = true;
        }
    }
    if (update) {
        char tmp[128];
        int offset = snprintf(tmp, sizeof(tmp), "%0.3f", config->breath_curve_in[0]);
        for (int i = 1; i < CAL_CURVE_SIZE; i++) {
            offset += snprintf(tmp + offset, sizeof(tmp) - offset, ",%0.3f", config->breath_curve_in[i]);
        }
        err = ini_puts("Calibration", "breath_curve_in", tmp, file_path);
        if (err) {
            printf("Breath sensor input curve written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Breath sensor output curve set\n");
    update = false;
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        if (config->breath_curve_out[i] != new_config.breath_curve_out[i]) {
            config->breath_curve_out[i] = new_config.breath_curve_out[i];
            update = true;
        }
    }
    if (update) {
        char tmp[128];
        int offset = snprintf(tmp, sizeof(tmp), "0x%08X", config->breath_curve_out[0]);
        for (int i = 1; i < CAL_CURVE_SIZE; i++) {
            offset += snprintf(tmp + offset, sizeof(tmp) - offset, ",0x%08X", config->breath_curve_out[i]);
        }
        err = ini_puts("Calibration", "breath_curve_out", tmp, file_path);
        if (err) {
            printf("Breath sensor output curve written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Bite sensor input curve set\n");
    update = false;
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        if (config->bite_curve_in[i] != new_config.bite_curve_in[i]) {
            config->bite_curve_in[i] = new_config.bite_curve_in[i];
            update = true;
        }
    }
    if (update) {
        char tmp[128];
        int offset = snprintf(tmp, sizeof(tmp), "%0.3f", config->bite_curve_in[0]);
        for (int i = 1; i < CAL_CURVE_SIZE; i++) {
            offset += snprintf(tmp + offset, sizeof(tmp) - offset, ",%0.3f", config->bite_curve_in[i]);
        }
        err = ini_puts("Calibration", "bite_curve_in", tmp, file_path);
        if (err) {
            printf("Breath sensor input curve written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Bite sensor output curve set\n");
    update = false;
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        if (config->bite_curve_out[i] != new_config.bite_curve_out[i]) {
            config->bite_curve_out[i] = new_config.bite_curve_out[i];
            update = true;
        }
    }
    if (update) {
        char tmp[128];
        int offset = snprintf(tmp, sizeof(tmp), "0x%08X", config->bite_curve_out[0]);
        for (int i = 1; i < CAL_CURVE_SIZE; i++) {
            offset += snprintf(tmp + offset, sizeof(tmp) - offset, ",0x%08X", config->bite_curve_out[i]);
        }
        err = ini_puts("Calibration", "bite_curve_out", tmp, file_path);
        if (err) {
            printf("Bite sensor output curve written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Lip/embouchure sensor input curve set\n");
    update = false;
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        if (config->extra_ctrl_curve_in[i] != new_config.extra_ctrl_curve_in[i]) {
            config->extra_ctrl_curve_in[i] = new_config.extra_ctrl_curve_in[i];
            update = true;
        }
    }
    if (update) {
        char tmp[128];
        int offset = snprintf(tmp, sizeof(tmp), "0x%06X", config->extra_ctrl_curve_in[0]);
        for (int i = 1; i < CAL_CURVE_SIZE; i++) {
            offset += snprintf(tmp + offset, sizeof(tmp) - offset, ",0x%06X", config->extra_ctrl_curve_in[i]);
        }
        err = ini_puts("Calibration", "extra_ctrl_curve_in", tmp, file_path);
        if (err) {
            printf("Lip/embouchure sensor input curve written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
    printf("Lip/embouchure sensor output curve set\n");
    update = false;
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        if (config->extra_ctrl_curve_out[i] != new_config.extra_ctrl_curve_out[i]) {
            config->extra_ctrl_curve_out[i] = new_config.extra_ctrl_curve_out[i];
            update = true;
        }
    }
    if (update) {
        char tmp[128];
        int offset = snprintf(tmp, sizeof(tmp), "0x%08X", config->extra_ctrl_curve_out[0]);
        for (int i = 1; i < CAL_CURVE_SIZE; i++) {
            offset += snprintf(tmp + offset, sizeof(tmp) - offset, ",0x%08X", config->extra_ctrl_curve_out[i]);
        }
        err = ini_puts("Calibration", "extra_ctrl_curve_out", tmp, file_path);
        if (err) {
            printf("Lip/embouchure sensor output curve written to flash\n");
        } else {
            printf("Failed to write to flash\n");
        }
    }
}



