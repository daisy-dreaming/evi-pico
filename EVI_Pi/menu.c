#include "menu.h"

#define STACK_DEPTH 64
#define USB_INTERFACE 1
#define LCD_INTERFACE 0
#define USB_BUFFER_SIZE 64
#define CAL_CURVE_RES 16

enum menu_id_n {
    MAIN_MENU = 0x000,

    DEVICE_MENU = 0x100,
    CONNECTION_ENTRY,
    DEGLITCH_TIME_ENTRY,
    BUTTON_CLICK_TIME_ENTRY,
    DEVICE_MENU_END,

    MIDI_MENU = 0x200,
    GROUP_ENTRY,
    CHANNEL_ENTRY,
    PROGRAM_ENTRY,
    BANK_ENTRY,
    MONO_POLY_MODE_ENTRY,
    MIDI_MENU_END,

    MAPPINGS_MENU = 0x300,
    BREATH_CTRL_ENTRY,
    BC_DEFAULT_ENTRY,
    VELOCITY_ENTRY,
    VEL_DEFAULT_ENTRY,
    PRESSURE_ENTRY,
    PRES_DEFAULT_ENTRY,
    PORTAMENTO_ENTRY,
    PORT_DEFAULT_ENTRY,
    SUSTAIN_ENTRY,
    SUS_TH_ENTRY,
    MOD_WHEEL_ENTRY,
    MW_DEFAULT_ENTRY,
    FILTER_ENTRY,
    FLTR_DEFAULT_ENTRY,
    FOOT_CTRL_ENTRY,
    FC_DEFAULT_ENTRY,
    CH_VOLUME_ENTRY,
    CHV_DEFAULT_ENTRY,
    EXP_CTRL_ENTRY,
    EC_DEFAULT_ENTRY,
    MAPPINGS_MENU_END,

    CALIBRATION_MENU       = 0x400,
    NOTE_ON_TH_ENTRY       = 0x410,
    NOTE_OFF_TH_ENTRY      = 0x420,
    BREATH_CURVE_ENTRY     = 0x430,
    BREATH_CURVE_ENTRY_END = BREATH_CURVE_ENTRY + 1 + 2*CAL_CURVE_SIZE,
    BITE_CURVE_ENTRY       = 0x440,
    BITE_CURVE_ENTRY_END   = BITE_CURVE_ENTRY + 1 + 2*CAL_CURVE_SIZE,
    EXTRA_CTRL_CURVE_ENTRY = 0x450,
    EXTRA_CTRL_CURVE_ENTRY_END = EXTRA_CTRL_CURVE_ENTRY + 1+ 2*CAL_CURVE_SIZE,
    CALIBRATION_MENU_END   = 0x460,

    SAVE_CONFIG_MENU = 0x500,
    RESET_ENTRY,
    SAVE_CONFIG_ENTRY,
    SAVE_CONFIG_MENU_END,

    LOGGING_MENU = 0x600,
    MIDI_STATE_LOG,
    CONFIG_LOG,
    LOGGING_MENU_END,

    MAIN_MENU_END = 0x700,

    SAVE_VALUE = 0x800,
    RESET_VALUE,
    EXIT = 0xFFFF
};

enum menu_button_n {
    ENTER = 0,
    UP,
    DOWN,
    LEFT,
    RIGHT
};

typedef void (*menu_fn)(uint64_t);

typedef struct MenuEntry
{
    uint16_t menu_id;
    uint64_t param;
    menu_fn data;
} menu_entry_t;

typedef struct MenuStack {
    menu_entry_t stack[STACK_DEPTH];
    int top;
} menu_stack_t;

menu_stack_t menu;
// int menu_state;
bool update_display = false;
bool menu_active = false;
evi_config_t config_buffer;

static inline void menu_push(menu_entry_t entry) {
    if (menu.top == (STACK_DEPTH-1)) {
        printf("Stack overflow\n");
        return;
    }
    else {
        menu.stack[++menu.top] = entry;
    }
}

static inline menu_entry_t menu_pop(void) {
    menu_entry_t entry;
    if (menu.top > -1) {
        entry = menu.stack[menu.top--];
    }
    else {
        printf("Stack underflow\n");
    }
    return entry;
}

static inline menu_entry_t menu_peek(void) {
    menu_entry_t entry;
    if (menu.top > -1) {
        entry = menu.stack[menu.top];
    }
    return entry;
}

bool menu_isfull(void) {
    return (menu.top == (STACK_DEPTH - 1));
}

bool menu_isempty(void) {
    return (menu.top == -1);
}

static inline int get_item(void) {
    return menu_peek().param;
}
static inline int get_menu_id(void) {
    return menu_peek().menu_id;
}
static inline void update_item(uint64_t val) {
    if (!menu_isempty()) {
        menu.stack[menu.top].param = val;
    }
}
static inline void update_menu_id(uint16_t val) {
    // be careful using this
    if (!menu_isempty()) {
        menu.stack[menu.top].menu_id = val;
    }
}

static inline void usb_read_line(char *buffer) {
    // init buffer as empty string as safe guard
    buffer[0] = '\0';
    if (tud_cdc_available()) {
        uint32_t count = tud_cdc_read(buffer,sizeof(buffer));
        buffer[count] = '\0'; // null terminate the string
    }
}
static inline bool is_entry(uint16_t menu_id) {
    return (((menu_id > DEVICE_MENU) && (menu_id < DEVICE_MENU_END)) || ((menu_id > MIDI_MENU) && (menu_id < MIDI_MENU_END)) || ((menu_id > MAPPINGS_MENU) && (menu_id < MAPPINGS_MENU_END)) || ((menu_id > CALIBRATION_MENU) && (menu_id < BREATH_CURVE_ENTRY)) || ((menu_id > BREATH_CURVE_ENTRY) && (menu_id < BREATH_CURVE_ENTRY_END)) || ((menu_id > BITE_CURVE_ENTRY) && (menu_id < BITE_CURVE_ENTRY_END)) || ((menu_id > EXTRA_CTRL_CURVE_ENTRY) && (menu_id < EXTRA_CTRL_CURVE_ENTRY_END)));
}
static inline bool is_curve_menu(uint16_t menu_id) {
    return ((menu_id == BREATH_CURVE_ENTRY) || (menu_id == BITE_CURVE_ENTRY) || (menu_id == EXTRA_CTRL_CURVE_ENTRY));
}
static inline int is_curve_entry(uint16_t menu_id) {
    if ((menu_id > BREATH_CURVE_ENTRY) && (menu_id < BREATH_CURVE_ENTRY_END)) {
        return BREATH_CURVE_ENTRY;
    }
    else if ((menu_id > BITE_CURVE_ENTRY) && (menu_id < BITE_CURVE_ENTRY_END)) {
        return BITE_CURVE_ENTRY;
    }
    else if ((menu_id > EXTRA_CTRL_CURVE_ENTRY) && (menu_id < EXTRA_CTRL_CURVE_ENTRY_END)) {
        return EXTRA_CTRL_CURVE_ENTRY;
    }
    else {
        return 0;
    }
}
static inline bool is_log(uint16_t menu_id) {
    return ((menu_id > LOGGING_MENU) && (menu_id < LOGGING_MENU_END));
}

static inline bool is_menu(uint16_t menu_id) {
    return ((menu_id==MAIN_MENU) || (menu_id==DEVICE_MENU) || (menu_id==MIDI_MENU) || (menu_id==MAPPINGS_MENU) || (menu_id==CALIBRATION_MENU) || is_curve_menu(menu_id) || (menu_id==SAVE_CONFIG_MENU) || (menu_id==SAVE_VALUE));
}
static inline void next_item(void) {
    int base;
    int current_menu = get_menu_id();
    int current_item = get_item();
    switch (current_menu) {
        case MAIN_MENU:
            if ((current_item + 0x100) == MAIN_MENU_END) {
                update_item(EXIT);
            }
            else if (current_item == EXIT) {
                update_item(MAIN_MENU + 0x100);
            }
            else {
                update_item(current_item + 0x100);
            }
            break;
    
        case DEVICE_MENU: 
            if ((current_item + 1) == DEVICE_MENU_END) {
                update_item(EXIT);
            }
            else if (current_item == EXIT) {
                update_item(DEVICE_MENU + 1);
            }
            else {
                update_item(current_item + 1);
            }
            break;
        case MIDI_MENU:
            if ((current_item + 1) == MIDI_MENU_END) {
                update_item(EXIT);
            }
            else if (current_item == EXIT) {
                update_item(MIDI_MENU + 1);
            }
            else {
                update_item(current_item + 1);
            }
            break;
        case MAPPINGS_MENU:
            if ((current_item + 1) == MAPPINGS_MENU_END) {
                update_item(EXIT);
            }
            else if (current_item == EXIT) {
                update_item(MAPPINGS_MENU + 1);
            }
            else {
                update_item(current_item + 1);
            }
            break;
        case CALIBRATION_MENU:
            if ((current_item + 0x10) == CALIBRATION_MENU_END) {
                update_item(EXIT);
            }
            else if (current_item == EXIT) {
                update_item(CALIBRATION_MENU + 0x10);
            }
            else {
                update_item(current_item + 0x10);
            }
            break;
        case SAVE_CONFIG_MENU:
            if (current_item == SAVE_CONFIG_ENTRY) {
                update_item(EXIT);
            }
            else if (current_item==EXIT){
                update_item(RESET_ENTRY);
            }
            else {
                current_item++;
                update_item(current_item);
            }
            break;
        case LOGGING_MENU:
            if ((current_item + 1) == LOGGING_MENU_END) {
                update_item(EXIT);
            }
            else if (current_item == EXIT) {
                update_item(LOGGING_MENU + 1);
            }
            else {
                update_item(current_item + 1);
            }
            break;
        case SAVE_VALUE:
            if (current_item == RESET_VALUE) {
                update_item(EXIT);
            }
            else if (current_item == EXIT) {
                update_item(SAVE_VALUE);
            }
            else {
                update_item(current_item + 1);
            }
            break;
        default:
            if (base = is_curve_menu(current_menu)) {
                if ((current_item + 2) == (base + 1 + 2*CAL_CURVE_SIZE)) {
                    update_item(EXIT);
                }
                else if (current_item == EXIT) {
                    update_item(base + 1);
                }
                else {
                    update_item(current_item + 2);
                }
            }
            break;
    }
}

static inline void prev_item(void) {
    int base;
    int current_menu = get_menu_id();
    int current_item = get_item();
    switch (current_menu) {
        case MAIN_MENU:
            if ((current_item - 0x100) == MAIN_MENU) {
                update_item(EXIT);
            }
            else if (current_item == EXIT) {
                update_item(MAIN_MENU_END - 0x100);
            }
            else {
                update_item(current_item - 0x100);
            }
            break;
        case DEVICE_MENU:
            if ((current_item - 1) == DEVICE_MENU) {
                update_item(EXIT);
            }
            else if (current_item == EXIT) {
                update_item(DEVICE_MENU_END - 1);
            }
            else {
                update_item(current_item - 1);
            }
            break;
        case MIDI_MENU:
            if ((current_item - 1) == MIDI_MENU) {
                update_item(EXIT);
            }
            else if (current_item == EXIT) {
                update_item(MIDI_MENU_END - 1);
            }
            else {
                update_item(current_item - 1);
            }
            break;
        case MAPPINGS_MENU:
            if ((current_item - 1) == MAPPINGS_MENU) {
                update_item(EXIT);
            }
            else if (current_item == EXIT) {
                update_item(MAPPINGS_MENU_END - 1);
            }
            else {
                update_item(current_item - 1);
            }
            break;
        case CALIBRATION_MENU:
            if ((current_item - 0x10) == CALIBRATION_MENU) {
                update_item(EXIT);
            }
            else if (current_item == EXIT) {
                update_item(CALIBRATION_MENU_END - 0x10);
            }
            else {
                update_item(current_item - 0x10);
            }
            break;
        case SAVE_CONFIG_MENU:
            if (current_item == EXIT) {
                update_item(SAVE_CONFIG_ENTRY);
            }
            else if (current_item == RESET_ENTRY){
                update_item(EXIT);
            }
            else {
                current_item--;
                update_item(current_item);
            }
            break;
        case LOGGING_MENU:
            if ((current_item - 1) == LOGGING_MENU) {
                update_item(EXIT);
            }
            else if (current_item == EXIT) {
                update_item(LOGGING_MENU_END - 1);
            }
            else {
                update_item(current_item - 1);
            }
            break;
        case SAVE_VALUE:
            if (current_item == SAVE_VALUE) {
                update_item(EXIT);
            }
            else if (current_item == EXIT) {
                update_item(RESET_VALUE);
            }
            else {
                update_item(current_item - 1);
            }
        default:
            if (base = is_curve_menu(current_menu)) {
                if (current_item == base + 1) {
                    update_item(EXIT);
                }
                else if (current_item == EXIT) {
                    update_item(base - 1 + 2*CAL_CURVE_SIZE);
                }
                else {
                    update_item(current_item - 2);
                }
            }
    }
}

static inline void increase_val(void) {
    int base;
    uint16_t current_menu = get_menu_id();
    uint64_t current_val = get_item();
    switch (current_menu) {
        uint32_t max_val;
        uint32_t inc;
        // Device
        case CONNECTION_ENTRY:
            max_val = 1;
            if (current_val + 1 <= max_val) {
                current_val++;
            }
            else {
                current_val=0;
            }
            update_item(current_val);
            break;
        case DEGLITCH_TIME_ENTRY:
            max_val = 200;
            inc = 10;
            if (current_val + inc <= max_val) {
                current_val++;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case BUTTON_CLICK_TIME_ENTRY:
            max_val = 500;
            inc = 10;
            if (current_val + inc <= max_val) {
                current_val+=inc;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        // MIDI
        case GROUP_ENTRY:
            max_val = 0xF;
            if (current_val + 1 <= max_val) {
                current_val++;
            }
            else {
                current_val=0;
            }
            update_item(current_val);
            break;
        case CHANNEL_ENTRY:
            max_val = 0xF;
            if (current_val + 1 <= max_val) {
                current_val++;
            }
            else {
                current_val=0;
            }
            update_item(current_val);
            break;
        // Mappings
        case BREATH_CTRL_ENTRY:
            max_val = 0x4;
            if (current_val + 1 <= max_val) {
                current_val++;
            }
            else {
                current_val=0;
            }
            update_item(current_val);
            break;
        case VELOCITY_ENTRY:
            max_val = 0x4;
            if (current_val + 1 <= max_val) {
                current_val++;
            }
            else {
                current_val=0;
            }
            update_item(current_val);
            break;
        case PRESSURE_ENTRY:
            max_val = 0x4;
            if (current_val + 1 <= max_val) {
                current_val++;
            }
            else {
                current_val=0;
            }
            update_item(current_val);
            break;
        case PORTAMENTO_ENTRY:
            max_val = 0x4;
            if (current_val + 1 <= max_val) {
                current_val++;
            }
            else {
                current_val=0;
            }
            update_item(current_val);
            break;
        case SUSTAIN_ENTRY:
            max_val = 0x4;
            if (current_val + 1 <= max_val) {
                current_val++;
            }
            else {
                current_val=0;
            }
            update_item(current_val);
            break;
        case MOD_WHEEL_ENTRY:
            max_val = 0x4;
            if (current_val + 1 <= max_val) {
                current_val++;
            }
            else {
                current_val=0;
            }
            update_item(current_val);
            break;
        case FILTER_ENTRY:
            max_val = 0x4;
            if (current_val + 1 <= max_val) {
                current_val++;
            }
            else {
                current_val=0;
            }
            update_item(current_val);
            break;
        case FOOT_CTRL_ENTRY:
            max_val = 0x4;
            if (current_val + 1 <= max_val) {
                current_val++;
            }
            else {
                current_val=0;
            }
            update_item(current_val);
            break;
        case CH_VOLUME_ENTRY:
            max_val = 0x4;
            if (current_val + 1 <= max_val) {
                current_val++;
            }
            else {
                current_val=0;
            }
            update_item(current_val);
            break;
        case EXP_CTRL_ENTRY:
            max_val = 0x4;
            if (current_val + 1 <= max_val) {
                current_val++;
            }
            else {
                current_val=0;
            }
            update_item(current_val);
            break;
        // default/constant values
        case BC_DEFAULT_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val + inc <= max_val) {
                current_val+=inc;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;

        case VEL_DEFAULT_ENTRY:
            max_val = (1<<16) - 1;
            inc = 0x0100;
            if (current_val + inc <= max_val) {
                current_val+=inc;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;

        case PRES_DEFAULT_ENTRY:
            max_val = (1ULL << 32) - 1;
            inc = 0x01000000;
            if (current_val + inc <= max_val) {
                current_val+=inc;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case PORT_DEFAULT_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val + inc <= max_val) {
                current_val+=inc;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case MW_DEFAULT_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val + inc <= max_val) {
                current_val+=inc;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case FLTR_DEFAULT_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val + inc <= max_val) {
                current_val+=inc;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case FC_DEFAULT_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val + inc <= max_val) {
                current_val+=inc;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case CHV_DEFAULT_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val + inc <= max_val) {
                current_val+=inc;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case EC_DEFAULT_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val + inc <= max_val) {
                current_val+=inc;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case SUS_TH_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val + inc <= max_val) {
                current_val+=inc;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case NOTE_ON_TH_ENTRY:
            max_val = (1<<16) - 1;
            inc = 0x0100;
            if (current_val + inc <= max_val) {
                current_val+=inc;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case NOTE_OFF_TH_ENTRY:
            max_val = (1<<16) - 1;
            inc = 0x0100;
            if (current_val + inc <= max_val) {
                current_val+=inc;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        default:
            if (base = is_curve_entry(current_menu)) {
                uint32_t max_val_x = ((base==BREATH_CURVE_ENTRY) || (base==BITE_CURVE_ENTRY)) ? (1<<16) - 1 : (1<<24) - 1;
                uint32_t max_val_y = (base==BREATH_CURVE_ENTRY) ? (1<<16) - 1 : (1ULL<<32) - 1;
                uint32_t inc_x = ((base==BREATH_CURVE_ENTRY) || (base==BITE_CURVE_ENTRY)) ? 0x0100 : 0x010000;
                uint64_t inc_y = (base==BREATH_CURVE_ENTRY) ? 0x0100 :0x01000000;
                if ((current_menu - base - 1) % 2 == 0) {
                    // x
                    int i_pt = (current_menu - base - 1) / 2;
                    int x_val = current_val & 0xFFFFFFFF;
                    if ((x_val + inc_x) <= (i_pt * max_val_x / CAL_CURVE_SIZE)) {
                        current_val += inc_x;
                    }
                    else {
                        // mask prev x val and set to max for its section
                        x_val = i_pt * max_val_x / CAL_CURVE_SIZE;
                        current_val = (current_val & 0xFFFFFFFF00000000) | x_val;
                    }
                    update_item(current_val);
                }
                else {
                    // y
                    int i_pt = (current_menu - base - 2) / 2;
                    int y_val = (current_val >> 32) & 0xFFFFFFFF;
                    if ((y_val + inc_y) <= max_val_y) {
                        current_val += (inc_y << 32);
                    }
                    else {
                        // mask prev y val and set to max
                        current_val = (current_val & 0x00000000FFFFFFFF) | ((uint64_t)max_val_y << 32);
                    }
                    update_item(current_val);
                }
            }
            break;
    }
}
static inline void decrease_val(void) {
    int base;
    uint16_t current_menu = get_menu_id();
    uint64_t current_val = get_item();
    switch (current_menu) {
        uint32_t max_val;
        uint32_t inc;
        // Device
        case CONNECTION_ENTRY:
            max_val = 1;
            if (current_val - 1 >= 0) {
                current_val--;
            }
            else {
                current_val = max_val;
            }
            update_item(current_val);
            break;
        case DEGLITCH_TIME_ENTRY:
            max_val = 200;
            inc = 10;
            if (current_val == max_val) {
                current_val = max_val - inc + 1;
            }
            else if (current_val - inc >= 0) {
                current_val -= inc;
            }
            else {
                current_val = 0;
            }
            update_item(current_val);
            break;
        case BUTTON_CLICK_TIME_ENTRY:
            max_val = 500;
            inc = 10;
            if (current_val == max_val) {
                current_val = max_val - inc + 1;
            }
            else if (current_val - inc >= 0) {
                current_val -= inc;
            }
            else {
                current_val = 0;
            }
            update_item(current_val);
            break;
        // MIDI
        case GROUP_ENTRY:
            max_val = 0xF;
            if (current_val - 1 >= 0) {
                current_val--;
            }
            else {
                current_val = max_val;
            }
            update_item(current_val);
            break;
        case CHANNEL_ENTRY:
            max_val = 0xF;
            if (current_val - 1 >= 0) {
                current_val--;
            }
            else {
                current_val = max_val;
            }
            update_item(current_val);
            break;
        // Mappings
        case BREATH_CTRL_ENTRY:
            max_val = 0x4;
            if (current_val - 1 >= 0) {
                current_val--;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case VELOCITY_ENTRY:
            max_val = 0x4;
            if (current_val - 1 >= 0) {
                current_val--;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case PRESSURE_ENTRY:
            max_val = 0x4;
            if (current_val - 1 >= 0) {
                current_val--;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case PORTAMENTO_ENTRY:
            max_val = 0x4;
            if (current_val - 1 >= 0) {
                current_val--;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case SUSTAIN_ENTRY:
            max_val = 0x4;
            if (current_val - 1 >= 0) {
                current_val--;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case MOD_WHEEL_ENTRY:
            max_val = 0x4;
            if (current_val - 1 >= 0) {
                current_val--;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case FILTER_ENTRY:
            max_val = 0x4;
            if (current_val - 1 >= 0) {
                current_val--;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case FOOT_CTRL_ENTRY:
            max_val = 0x4;
            if (current_val - 1 >= 0) {
                current_val--;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case CH_VOLUME_ENTRY:
            max_val = 0x4;
            if (current_val - 1 >= 0) {
                current_val--;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        case EXP_CTRL_ENTRY:
            max_val = 0x4;
            if (current_val - 1 >= 0) {
                current_val--;
            }
            else {
                current_val=max_val;
            }
            update_item(current_val);
            break;
        // default/constant values
        case BC_DEFAULT_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val == max_val) {
                current_val = max_val - inc + 1;
            }
            else if (current_val - inc >= 0) {
                current_val -= inc;
            }
            else {
                current_val = 0;
            }
            update_item(current_val);
            break;

        case VEL_DEFAULT_ENTRY:
            max_val = (1<<16) - 1;
            inc = 0x0100;
            if (current_val == max_val) {
                current_val = max_val - inc + 1;
            }
            else if (current_val - inc >= 0) {
                current_val -= inc;
            }
            else {
                current_val = 0;
            }
            update_item(current_val);
            break;

        case PRES_DEFAULT_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val == max_val) {
                current_val = max_val - inc + 1;
            }
            else if (current_val - inc >= 0) {
                current_val -= inc;
            }
            else {
                current_val = 0;
            }
            update_item(current_val);
            break;
        case PORT_DEFAULT_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val == max_val) {
                current_val = max_val - inc + 1;
            }
            else if (current_val - inc >= 0) {
                current_val -= inc;
            }
            else {
                current_val = 0;
            }
            update_item(current_val);
            break;
        case MW_DEFAULT_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val == max_val) {
                current_val = max_val - inc + 1;
            }
            else if (current_val - inc >= 0) {
                current_val -= inc;
            }
            else {
                current_val = 0;
            }
            update_item(current_val);
            break;
        case FLTR_DEFAULT_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val == max_val) {
                current_val = max_val - inc + 1;
            }
            else if (current_val - inc >= 0) {
                current_val -= inc;
            }
            else {
                current_val = 0;
            }
            update_item(current_val);
            break;
        case FC_DEFAULT_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val == max_val) {
                current_val = max_val - inc + 1;
            }
            else if (current_val - inc >= 0) {
                current_val -= inc;
            }
            else {
                current_val = 0;
            }
            update_item(current_val);
            break;
        case CHV_DEFAULT_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val == max_val) {
                current_val = max_val - inc + 1;
            }
            else if (current_val - inc >= 0) {
                current_val -= inc;
            }
            else {
                current_val = 0;
            }
            update_item(current_val);
            break;
        case EC_DEFAULT_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val == max_val) {
                current_val = max_val - inc + 1;
            }
            else if (current_val - inc >= 0) {
                current_val -= inc;
            }
            else {
                current_val = 0;
            }
            update_item(current_val);
            break;
        // thesholds
        case SUS_TH_ENTRY:
            max_val = (1ULL<<32) - 1;
            inc = 0x01000000;
            if (current_val == max_val) {
                current_val = max_val - inc + 1;
            }
            else if (current_val - inc >= 0) {
                current_val -= inc;
            }
            else {
                current_val = 0;
            }
            update_item(current_val);
            break;
        case NOTE_ON_TH_ENTRY:
            max_val = (1<<16) - 1;
            inc = 0x0100;
            if (current_val == max_val) {
                current_val = max_val - inc + 1;
            }
            else if (current_val - inc >= 0) {
                current_val -= inc;
            }
            else {
                current_val = 0;
            }
            update_item(current_val);
            break;
        case NOTE_OFF_TH_ENTRY:
            max_val = (1<<16) - 1;
            inc = 0x0100;
            if (current_val == max_val) {
                current_val = max_val - inc + 1;
            }
            else if (current_val - inc >= 0) {
                current_val -= inc;
            }
            else {
                current_val = 0;
            }
            update_item(current_val);
            break;
        default:
            // cal curves
            if (base = is_curve_entry(current_menu)) {
                uint32_t max_val_x = ((base==BREATH_CURVE_ENTRY) || (base==BITE_CURVE_ENTRY)) ? (1<<16) - 1 : (1<<24) - 1;
                uint32_t max_val_y = (base==BREATH_CURVE_ENTRY) ? (1<<16) - 1 : (1ULL<<32) - 1;
                uint32_t inc_x = ((base==BREATH_CURVE_ENTRY) || (base==BITE_CURVE_ENTRY)) ? 0x0100 : 0x010000;
                uint64_t inc_y = (base==BREATH_CURVE_ENTRY) ? 0x0100 :0x01000000;
                if ((current_menu - base - 1) % 2 == 0) {
                    // x
                    int i_pt = (current_menu - base - 1) / 2;
                    int x_val = current_val & 0xFFFFFFFF;
                    if (x_val == max_val_x) {
                        current_val = current_val - inc_x + 1;
                    }
                    else if ((x_val - inc_x) > ((i_pt-1) * max_val_x / CAL_CURVE_SIZE)) {
                        current_val -= inc_x;
                    }
                    else {
                        // mask prev x val and set to min for its section
                        x_val = (i_pt-1) * max_val_x / CAL_CURVE_SIZE + 1;
                        current_val = (current_val & 0xFFFFFFFF00000000) | x_val;
                    }
                    update_item(current_val);
                }
                else {
                    // y
                    int i_pt = (current_menu - base - 2) / 2;
                    int y_val = (current_val >> 32) & 0xFFFFFFFF;
                    if (y_val==max_val_y) {
                        // offset by 1 so there is no hysteresis
                        y_val = max_val_y - inc_y + 1;
                        current_val = (current_val & 0x00000000FFFFFFFF) | ((uint64_t) y_val << 32);
                    }
                    else if ((y_val - inc_y) >= 0) {
                        current_val -= (inc_y << 32);
                    }
                    else {
                        // mask prev y val and set to max
                        current_val = (current_val & 0x00000000FFFFFFFF) | ((uint64_t) max_val_y << 32);
                    }
                    update_item(current_val);
                }
            }
            break;
    }
}
static inline void save_value(uint64_t sel) {
    switch (sel) {
        case SAVE_VALUE:
            // Set value for prev entry
            menu_pop(); // save value entry
            menu_entry_t current_menu = menu_peek();
            current_menu.data(current_menu.param);
            menu_pop(); // prev entry
            break;
        case EXIT:
            // pop prev entry to avoid saving value to local config
            menu_pop();
            break;
        default:
            break;
    }
}
static inline void select_item(void) {
    menu_entry_t current_menu = menu_peek();
    if (is_menu(current_menu.menu_id) || is_log(current_menu.menu_id)) {
        current_menu.data(current_menu.param);
    }
    // ask to confirm value
    else if (is_entry(current_menu.menu_id)) {
        menu_entry_t entry;
        entry.menu_id = SAVE_VALUE;
        entry.param = SAVE_VALUE; // default to yes
        entry.data = (menu_fn)&save_value;
    }
    update_display = true;
}
static inline void connection_entry(uint64_t val) {
    if (val) {
        strcpy(config_buffer.connection, "bluetooth");
    }
    else {
        strcpy(config_buffer.connection, "usb");
    }
}
static inline void deglitch_time_entry(uint64_t val) {
    config_buffer.t_deglitch_ms = val;
}
static inline void button_click_time_entry(uint64_t val) {
    config_buffer.t_button_click_ms = val;
}
static inline void group_entry(uint64_t val) {
    config_buffer.group = val;
}
static inline void channel_entry(uint64_t val) {
    config_buffer.channel = val;
}
static inline void program_entry(uint64_t val) {
    config_buffer.program = val;
}
static inline void bank_entry(uint64_t val) {
    config_buffer.bank = val;
}
static inline void mono_poly_mode_entry(uint64_t val) {
    if (val) {
        strcpy(config_buffer.mono_poly_mode, "mono");
    }
    else {
        strcpy(config_buffer.mono_poly_mode, "poly");
    }
}
static inline void breath_ctrl_entry(uint64_t val) {
    config_buffer.breath_ctrl = val;
}
static inline void bc_default_entry(uint64_t val) {
    config_buffer.bc_default = val;
}
static inline void velocity_entry(uint64_t val) {
    config_buffer.velocity = val;
}
static inline void vel_default_entry(uint64_t val) {
    config_buffer.vel_default = val;
}
static inline void pressure_entry(uint64_t val) {
    config_buffer.pressure = val;
}
static inline void pres_default_entry(uint32_t val) {
    config_buffer.pres_default = val;
}
static inline void portamento_entry(uint64_t val) {
    config_buffer.portamento = val;
}
static inline void port_default_entry(uint32_t val) {
    config_buffer.port_default = val;
}
static inline void sustain_entry(uint64_t val) {
    config_buffer.sustain = val;
}
static inline void sus_th_entry(uint32_t val) {
    config_buffer.sus_th = val;
}
static inline void mod_wheel_entry(uint64_t val) {
    config_buffer.mod_wheel = val;
}
static inline void mw_default_entry(uint32_t val) {
    config_buffer.mw_default = val;
}
static inline void filter_entry(uint64_t val) {
    config_buffer.filter = val;
}
static inline void fltr_default_entry(uint32_t val) {
    config_buffer.fltr_default = val;
}
static inline void foot_ctrl_entry(uint64_t val) {
    config_buffer.foot_ctrl = val;
}
static inline void fc_default_entry(uint32_t val) {
    config_buffer.fc_default = val;
}
static inline void ch_volume_entry(uint64_t val) {
    config_buffer.ch_volume = val;
}
static inline void chv_default_entry(uint32_t val) {
    config_buffer.chv_default = val;
}
static inline void exp_ctrl_entry(uint64_t val) {
    config_buffer.exp_ctrl = val;
}
static inline void ec_default_entry(uint32_t val) {
    config_buffer.ec_default = val;
}
static inline void note_on_th_entry(uint64_t val) {
    config_buffer.note_on_th = val;
}
static inline void note_off_th_entry(uint64_t val) {
    config_buffer.note_off_th = val;
}
static inline float cal_curve_i2f(uint32_t val,const uint32_t resolution) {
    const uint32_t i_max = (1 << resolution) - 1;
    const float v_max = 3.3f;
    return val * v_max / i_max;
}
static inline uint32_t cal_curve_f2i(float val,const uint32_t resolution) {
    const uint32_t i_max = (1 << resolution) - 1;
    const float v_max = 3.3f;
    return (uint32_t) (val * i_max / v_max);
}
static inline void breath_curve_entry(uint64_t val) {
    int current_menu = get_menu_id();
    if (is_curve_menu(current_menu)) {
        if ((val > BREATH_CURVE_ENTRY) && (val < BREATH_CURVE_ENTRY_END)) {
            menu_entry_t entry;
            entry.menu_id = val;
            uint32_t x = cal_curve_f2i(evi_config->breath_curve_in[val/2],CAL_CURVE_RES);
            uint32_t y = evi_config->breath_curve_out[val/2 + 1];
            entry.param = ((uint64_t) y << 32) || x; // x = bits 31:0, y = bits 63:32
            entry.data = (menu_fn)&breath_curve_entry;
        }
        else if (val==EXIT) {
            menu_pop();
            return;
        }
    }
    else if (is_curve_entry(current_menu))
    {
        int i_pt = (current_menu - BREATH_CURVE_ENTRY - 1) / 2;
        uint32_t x = val & 0xFFFFFFFF;
        config_buffer.breath_curve_in[i_pt] = cal_curve_i2f(x,CAL_CURVE_RES);
        uint32_t y = (val >> 32) & 0xFFFFFFFF;
        config_buffer.breath_curve_out[i_pt] = y;
    }
}
static inline void bite_curve_entry(uint64_t val) {
    int current_menu = get_menu_id();
    if (is_curve_menu(current_menu)) {
        if ((val > BITE_CURVE_ENTRY) && (val < BITE_CURVE_ENTRY_END)) {
            menu_entry_t entry;
            entry.menu_id = val;
            uint32_t x = cal_curve_f2i(evi_config->bite_curve_in[val/2],CAL_CURVE_RES);
            uint32_t y = evi_config->bite_curve_out[val/2 + 1];
            entry.param = ((uint64_t) y << 32) || x; // x = bits 31:0, y = bits 63:32
            entry.data = (menu_fn)&bite_curve_entry;
            menu_push(entry);
        }
        else if (val==EXIT) {
            menu_pop();
            return;
        }
    }
    else if (is_curve_entry(current_menu))
    {
        int i_pt = (current_menu - BITE_CURVE_ENTRY - 1) / 2;
        uint32_t x = val & 0xFFFFFFFF;
        config_buffer.bite_curve_in[i_pt] = cal_curve_i2f(x,CAL_CURVE_RES);
        uint32_t y = (val >> 32) & 0xFFFFFFFF;
        config_buffer.bite_curve_out[i_pt] = y;
    }
}
static inline void extra_ctrl_curve_entry(uint64_t val) {
    int current_menu = get_menu_id();
    if (is_curve_menu(current_menu)) {
        if ((val > EXTRA_CTRL_CURVE_ENTRY) && (val < EXTRA_CTRL_CURVE_ENTRY_END)) {
            menu_entry_t entry;
            entry.menu_id = val;
            uint32_t x = cal_curve_f2i(evi_config->extra_ctrl_curve_in[val/2],CAL_CURVE_RES);
            uint32_t y = evi_config->extra_ctrl_curve_out[val/2 + 1];
            entry.param = ((uint64_t)y << 32) || x; // x = bits 31:0, y = bits 63:32
            entry.data = (menu_fn)&extra_ctrl_curve_entry;
            menu_push(entry);
        }
        else if (val==EXIT) {
            menu_pop();
            return;
        }
    }
    else if (is_curve_entry(current_menu))
    {
        int i_pt = (current_menu - EXTRA_CTRL_CURVE_ENTRY - 1) / 2;
        uint32_t x = val & 0xFFFFFFFF;
        config_buffer.extra_ctrl_curve_in[i_pt] = cal_curve_i2f(x,CAL_CURVE_RES);
        uint32_t y = (val >> 32) & 0xFFFFFFFF;
        config_buffer.extra_ctrl_curve_out[i_pt] = y;
    }
}

static inline void print_midi_state(void) {
    printf("MIDI state:\n");
    printf("  Note On: %d\n", midi_state->note_on);
    printf("  pitch: %s\n", note_names[midi_state->pitch]);
    printf("  velocity: %d\n", midi_state->velocity);
    printf("  pitch bend: %d\n", midi_state->pitch_bend);
    printf("  pressure: %d\n", midi_state->pressure);
    printf("  modulation wheel: %d\n", midi_state->mod_wheel);
    printf("  breath controller: %d\n", midi_state->breath_ctrl);
    printf("  sustain: %s\n", midi_state->sustain ? "on" : "off");
    printf("  filter cutoff: %d\n", midi_state->filter);
    printf("  foot controller: %d\n", midi_state->foot_ctrl);
    printf("  channel volume: %d\n", midi_state->ch_volume);
    printf("  expression controller: %d\n", midi_state->exp_ctrl);
}
static inline void print_config(void) {
    const char mapping_names[] = {"None", "Constant", "Breath Sensor", "Bite Sensor", "Lip/Embouchure Sensor"};
    printf("EVI Config file:\n");
    printf("  [Device]\n");
    printf("    Connection = %s\n", evi_config->connection);
    printf("    Deglitch time = %d ms\n", evi_config->t_deglitch_ms);
    printf("    Button click time = %d ms\n", evi_config->t_button_click_ms);
    printf("  [MIDI]\n");
    printf("    MIDI group = %d\n", evi_config->group);
    printf("    MIDI channel = %d\n", evi_config->channel);
    printf("    MIDI program = %d\n", evi_config->program);
    printf("    MIDI bank: %d\n", evi_config->bank);
    printf("    Mono/poly mode = %s\n", evi_config->mono_poly_mode);
    printf("  [Mappings]\n");
    printf("    Breath controller mapping = %s\n", mapping_names[evi_config->breath_ctrl]);
    printf("    Breath controller default value = %d\n", evi_config->bc_default);
    printf("    Velocity mapping = %s\n", mapping_names[evi_config->velocity]);
    printf("    Velocity default value = %d\n", evi_config->vel_default);
    printf("    Pressure mapping = %s\n", mapping_names[evi_config->pressure]);
    printf("    Pressure default value = %d\n", evi_config->pres_default);
    printf("    Portamento mapping = %s\n", mapping_names[evi_config->portamento]);
    printf("    Portamento default value = %d\n", evi_config->port_default);
    printf("    Sustain mapping = %s\n", mapping_names[evi_config->sustain]);
    printf("    Sustain threshold = %d\n", evi_config->sus_th);
    printf("    Modulation wheel mapping = %s\n", mapping_names[evi_config->mod_wheel]);
    printf("    Modulation wheel default value = %d\n", evi_config->mw_default);
    printf("    Filter cutoff mapping = %s\n", mapping_names[evi_config->filter]);
    printf("    Filter cutoff default value = %d\n", evi_config->fltr_default);
    printf("    Foot controller mapping = %s\n", mapping_names[evi_config->foot_ctrl]);
    printf("    Foot controller default value = %d\n", evi_config->fc_default);
    printf("    Channel volume mapping = %s\n", mapping_names[evi_config->ch_volume]);
    printf("    Channel volume default value = %d\n", evi_config->chv_default);
    printf("    Expression controller mapping = %s\n", mapping_names[evi_config->exp_ctrl]);
    printf("    Expression controller default value = %d\n", evi_config->ec_default);
    printf("  [Calibration]\n");
    printf("    Note on threshold = %d\n", evi_config->note_on_th);
    printf("    Note off threshold = %d\n", evi_config->note_off_th);
    printf("    Breath curve in = ");
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        printf("%f ", evi_config->breath_curve_in[i]);
    }
    printf("\n");
    printf("    Breath curve out = ");
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        printf("%d ", evi_config->breath_curve_out[i]);
    }
    printf("\n");
    printf("    Bite curve in = ");
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        printf("%f ", evi_config->bite_curve_in[i]);
    }
    printf("\n");
    printf("    Bite curve out = ");
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        printf("%d ", evi_config->bite_curve_out[i]);
    }
    printf("\n");
    printf("    Extra ctrl curve in = ");
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        printf("%d ", evi_config->extra_ctrl_curve_in[i]);
    }
    printf("\n");
    printf("    Extra ctrl curve out = ");
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        printf("%d ", evi_config->extra_ctrl_curve_out[i]);
    }
    printf("\n");
}

static inline void midi_state_log(uint64_t menu_select) {
    if (menu_select == EXIT) {
        menu_pop();
        return;
    }
    if (midi_state_change) {
        print_midi_state();
    }
}
static inline void config_log(uint64_t menu_select) {
    if (menu_select == EXIT) {
        menu_pop();
        return;
    }
    else {
        print_config();
    }
}

static inline void device_menu(uint64_t menu_select) {
    menu_entry_t entry;
    if (((menu_select >= DEVICE_MENU+1) && (menu_select < DEVICE_MENU_END)) || (menu_select == EXIT)) {
        switch (menu_select)
        {
            case CONNECTION_ENTRY:
                entry.menu_id = CONNECTION_ENTRY;
                int conn;
                if (strcmp(evi_config->connection,"usb")==0) {
                    conn = 0;
                }
                else if (strcmp(evi_config->connection,"bluetooth")==0) {
                    conn = 1;
                }
                else {
                    conn = 0;
                }
                entry.param = conn;
                entry.data = (menu_fn)&connection_entry;
                menu_push(entry);
                break;
            case DEGLITCH_TIME_ENTRY:
                entry.menu_id = DEGLITCH_TIME_ENTRY;
                entry.param = evi_config->t_deglitch_ms;
                entry.data = (menu_fn)&deglitch_time_entry;
                menu_push(entry);
                break;
            case BUTTON_CLICK_TIME_ENTRY:
                entry.menu_id = BUTTON_CLICK_TIME_ENTRY;
                entry.param = evi_config->t_button_click_ms;
                entry.data = (menu_fn)&button_click_time_entry;
                menu_push(entry);
                break;
            case EXIT:
                menu_pop();
                break;
            default:
                break;
        }
    }
    else {
        printf("Invalid selection\n");
    }
}
static inline void midi_menu(uint64_t menu_select) {
    menu_entry_t entry;
    if (((menu_select >= MIDI_MENU+1) && (menu_select < MIDI_MENU_END)) || (menu_select == EXIT)) {
        switch (menu_select)
        {
            case GROUP_ENTRY:
                entry.menu_id = GROUP_ENTRY;
                entry.param = evi_config->group;
                entry.data = (menu_fn)&group_entry;
                menu_push(entry);
                break;
            case CHANNEL_ENTRY:
                entry.menu_id = CHANNEL_ENTRY;
                entry.param = evi_config->channel;
                entry.data = (menu_fn)&channel_entry;
                menu_push(entry);
                break;
            case PROGRAM_ENTRY:
                entry.menu_id = PROGRAM_ENTRY;
                entry.param = evi_config->program;
                entry.data = (menu_fn)&program_entry;
                menu_push(entry);
                break;
            case BANK_ENTRY:
                entry.menu_id = BANK_ENTRY;
                entry.param = evi_config->bank;
                entry.data = (menu_fn)&bank_entry;
                menu_push(entry);
                break;
            case MONO_POLY_MODE_ENTRY:
                entry.menu_id = MONO_POLY_MODE_ENTRY;
                int mode;
                if (strcmp(evi_config->mono_poly_mode,"mono")==0) {
                    mode = 0;
                }
                else if (strcmp(evi_config->mono_poly_mode,"poly")==0) {
                    mode = 1;
                }
                else {
                    mode = 0;
                }
                entry.param = mode;
                entry.data = (menu_fn)&mono_poly_mode_entry;
                menu_push(entry);
                break;
            case EXIT:
                menu_pop();
                break;
            default:
                break;
        }
    }
    else {
        printf("Invalid selection\n");
    }
}
static inline void mappings_menu(uint64_t menu_select) {
    menu_entry_t entry;
    if (((menu_select >= MAPPINGS_MENU+1) && (menu_select < MAPPINGS_MENU_END)) || (menu_select == EXIT)) {
        switch (menu_select)
        {
            case BREATH_CTRL_ENTRY:
                entry.menu_id = BREATH_CTRL_ENTRY;
                entry.param = evi_config->breath_ctrl;
                entry.data = (menu_fn)&breath_ctrl_entry;
                menu_push(entry);
                break;
            case BC_DEFAULT_ENTRY:
                entry.menu_id = BC_DEFAULT_ENTRY;
                entry.param = evi_config->bc_default;
                entry.data = (menu_fn)&bc_default_entry;
                menu_push(entry);
                break;
            case VELOCITY_ENTRY:
                entry.menu_id = VELOCITY_ENTRY;
                entry.param = evi_config->velocity;
                entry.data = (menu_fn)&velocity_entry;
                menu_push(entry);
                break;
            case VEL_DEFAULT_ENTRY:
                entry.menu_id = VEL_DEFAULT_ENTRY;
                entry.param = evi_config->vel_default;
                entry.data = (menu_fn)&vel_default_entry;
                menu_push(entry);
                break;
            case PRESSURE_ENTRY:
                entry.menu_id = PRESSURE_ENTRY;
                entry.param = evi_config->pressure;
                entry.data = (menu_fn)&pressure_entry;
                menu_push(entry);
                break;
            case PRES_DEFAULT_ENTRY:
                entry.menu_id = PRES_DEFAULT_ENTRY;
                entry.param = evi_config->pres_default;
                entry.data = (menu_fn)&pres_default_entry;
                menu_push(entry);
                break;
            case PORTAMENTO_ENTRY:
                entry.menu_id = PORTAMENTO_ENTRY;
                entry.param = evi_config->portamento;
                entry.data = (menu_fn)&portamento_entry;
                menu_push(entry);
                break;
            case PORT_DEFAULT_ENTRY:
                entry.menu_id = PORT_DEFAULT_ENTRY;
                entry.param = evi_config->port_default;
                entry.data = (menu_fn)&port_default_entry;
                menu_push(entry);
                break;
            case SUSTAIN_ENTRY:
                entry.menu_id = SUSTAIN_ENTRY;
                entry.param = evi_config->sustain;
                entry.data = (menu_fn)&sustain_entry;
                menu_push(entry);
                break;
            case SUS_TH_ENTRY:
                entry.menu_id = SUS_TH_ENTRY;
                entry.param = evi_config->sus_th;
                entry.data = (menu_fn)&sus_th_entry;
                menu_push(entry);
                break;
            case MOD_WHEEL_ENTRY:
                entry.menu_id = MOD_WHEEL_ENTRY;
                entry.param = evi_config->mod_wheel;
                entry.data = (menu_fn)&mod_wheel_entry;
                menu_push(entry);
                break;
            case MW_DEFAULT_ENTRY:
                entry.menu_id = MW_DEFAULT_ENTRY;
                entry.param = evi_config->mw_default;
                entry.data = (menu_fn)&mw_default_entry;
                menu_push(entry);
                break;
            case FILTER_ENTRY:
                entry.menu_id = FILTER_ENTRY;
                entry.param = evi_config->filter;
                entry.data = (menu_fn)&filter_entry;
                menu_push(entry);
                break;
            case FLTR_DEFAULT_ENTRY:
                entry.menu_id = FLTR_DEFAULT_ENTRY;
                entry.param = evi_config->fltr_default;
                entry.data = (menu_fn)&fltr_default_entry;
                menu_push(entry);
                break;
            case FOOT_CTRL_ENTRY:
                entry.menu_id = FOOT_CTRL_ENTRY;
                entry.param = evi_config->foot_ctrl;
                entry.data = (menu_fn)&foot_ctrl_entry;
                menu_push(entry);
                break;
            case FC_DEFAULT_ENTRY:
                entry.menu_id = FC_DEFAULT_ENTRY;
                entry.param = evi_config->fc_default;
                entry.data = (menu_fn)&fc_default_entry;
                menu_push(entry);
                break;
            case CH_VOLUME_ENTRY:
                entry.menu_id = CH_VOLUME_ENTRY;
                entry.param = evi_config->ch_volume;
                entry.data = (menu_fn)&ch_volume_entry;
                menu_push(entry);
                break;
            case CHV_DEFAULT_ENTRY:
                entry.menu_id = CHV_DEFAULT_ENTRY;
                entry.param = evi_config->chv_default;
                entry.data = (menu_fn)&chv_default_entry;
                menu_push(entry);
                break;
            case EXP_CTRL_ENTRY:
                entry.menu_id = EXP_CTRL_ENTRY;
                entry.param = evi_config->exp_ctrl;
                entry.data = (menu_fn)&exp_ctrl_entry;
                menu_push(entry);
                break;
            case EC_DEFAULT_ENTRY:
                entry.menu_id = EC_DEFAULT_ENTRY;
                entry.param = evi_config->ec_default;
                entry.data = (menu_fn)&ec_default_entry;
                menu_push(entry);
                break;
            case EXIT:
                menu_pop();
                break;
            default:
                break;
        }
    }
    else {
        printf("Invalid selection\n");
    }
}
static inline void calibration_menu(uint64_t menu_select) {
    menu_entry_t entry;
    if ((menu_select >= CALIBRATION_MENU+1) && (menu_select < CALIBRATION_MENU_END)) {
        switch (menu_select)
        {
            case NOTE_ON_TH_ENTRY:
                entry.menu_id = NOTE_ON_TH_ENTRY;
                entry.param = evi_config->note_on_th;
                entry.data = (menu_fn)&note_on_th_entry;
                menu_push(entry);
                break;
            case NOTE_OFF_TH_ENTRY:
                entry.menu_id = NOTE_OFF_TH_ENTRY;
                entry.param = evi_config->note_off_th;
                entry.data = (menu_fn)&note_off_th_entry;
                menu_push(entry);
                break;
            case BREATH_CURVE_ENTRY:
                entry.menu_id = BREATH_CURVE_ENTRY;
                entry.param = BREATH_CURVE_ENTRY+1;
                entry.data = (menu_fn)&breath_curve_entry;
                menu_push(entry);
                break;
            case BITE_CURVE_ENTRY:
                entry.menu_id = BITE_CURVE_ENTRY;
                entry.param = BITE_CURVE_ENTRY+1;
                entry.data = (menu_fn)&bite_curve_entry;
                menu_push(entry);
                break;
            case EXTRA_CTRL_CURVE_ENTRY:
                entry.menu_id = EXTRA_CTRL_CURVE_ENTRY;
                entry.param = EXTRA_CTRL_CURVE_ENTRY+1;
                entry.data = (menu_fn)&extra_ctrl_curve_entry;
                menu_push(entry);
                break;
            case EXIT:
                menu_pop();
                break;
            default:
                break;
        }
    }
    else {
        printf("Invalid selection\n");
    }
}
static inline void save_config_menu(uint64_t menu_select) {
    switch (menu_select)
    {
    case SAVE_CONFIG_ENTRY:
        update_config(evi_config, config_buffer);
        break;
    case RESET_ENTRY:
        // throw out config and copy again from main config
        memcpy(&config_buffer,evi_config,sizeof(evi_config_t));
        break;
    case EXIT:
        menu_pop();   
        break; 
    default:
        printf("Invalid selection\n");
        break;
    }
}
static inline void logging_menu(uint64_t menu_select) {
    menu_entry_t entry;
    switch (menu_select) {
        case MIDI_STATE_LOG:
            entry.menu_id = MIDI_STATE_LOG;
            entry.param = MIDI_STATE_LOG;
            entry.data = (menu_fn)&midi_state_log;
            menu_push(entry);
            break;
        case CONFIG_LOG:
            entry.menu_id = CONFIG_LOG;
            entry.param = CONFIG_LOG;
            entry.data = (menu_fn)&config_log;
            menu_push(entry);
            break;
        case EXIT:
            menu_pop();
            break;
        default:
            break;
    }
}
static inline void main_menu(uint64_t menu_select) {
    menu_entry_t entry;
    switch (menu_select) {
        case DEVICE_MENU:
            entry.menu_id = DEVICE_MENU;
            entry.param = DEVICE_MENU + 0x100;
            entry.data = (menu_fn)&device_menu;
            menu_push(entry);
            break;
        case MIDI_MENU:
            entry.menu_id = MIDI_MENU;
            entry.param = MIDI_MENU + 1;
            entry.data = (menu_fn)&midi_menu;
            menu_push(entry);
            break;
        case MAPPINGS_MENU:
            entry.menu_id = MAPPINGS_MENU;
            entry.param = MAPPINGS_MENU + 1;
            entry.data = (menu_fn)&mappings_menu;
            menu_push(entry);
            break;
        case CALIBRATION_MENU:
            entry.menu_id = CALIBRATION_MENU;
            entry.param = CALIBRATION_MENU + 0x10;
            entry.data = (menu_fn)&calibration_menu;
            menu_push(entry);
            break;
        case SAVE_CONFIG_MENU:
            entry.menu_id = SAVE_CONFIG_MENU;
            entry.param = SAVE_CONFIG_MENU + 1;
            entry.data = (menu_fn)&save_config_menu;
            menu_push(entry);
            break;
        case LOGGING_MENU:
            entry.menu_id = LOGGING_MENU;
            entry.param = LOGGING_MENU + 1;
            entry.data = (menu_fn)&logging_menu;
            menu_push(entry);
            break;
        case EXIT:
            menu_pop();
            break;
        default:
            printf("Invalid selection\n");
            break;
    }
}

void init_menu(void) {
    menu.top = -1;
    memcpy(&config_buffer, evi_config, sizeof(config_buffer));
    menu_entry_t entry = {.menu_id = MAIN_MENU, .param = 0, .data = (menu_fn)&main_menu};
    menu_push(entry);
}

void deinit_menu(void) {
    while (!menu_isempty())
    {
        menu_pop();
    }
}

static inline int get_usb_selection(char *buffer, int *err) {
    char *endptr;
    *err = 0;
    int sel = strtol(buffer,&endptr,0);
    // no valid data or empty string
    if (endptr==buffer) {
        *err = -1;
    }
    // some data read
    else if (endptr > buffer)
    {
        // some remaining string
        if ((*endptr!='\0') && (*endptr!='\n') && (*endptr!='\r') && (strlen(endptr) < USB_BUFFER_SIZE)) {
            printf("Invalid trailing letters ignored: %s\n", endptr);
            *err = 0;
        }
        else {
            *err = 1;
        }
    }
    return sel;
}
static inline uint64_t get_usb_val(char *buffer, int *err) {
    char *endptr;
    uint64_t sel = strtoll(buffer,&endptr,0);
    // no valid data or empty string
    if (endptr==buffer) {
        *err = -1;
    }
    // some data read
    else if (endptr > buffer)
    {
        // some remaining string
        if ((*endptr!='\0') && (*endptr!='\n') && (*endptr!='\r') && (strlen(endptr) < USB_BUFFER_SIZE)) {
            printf("Invalid trailing letters ignored: %s\n", endptr);
            *err = 0;
        }
        else {
            *err = 1;
        }
    }
    return sel;
}
static inline uint64_t get_usb_curve_vals(char *buffer, int *err) {
    uint64_t xy_vals = 0;
    int current_menu = get_menu_id();
    const char *delim = " \t\n\r";
    char *token = strtok(buffer,delim);
    char *endptr;
    if (((current_menu>BREATH_CURVE_ENTRY) && (BREATH_CURVE_ENTRY_END)) || ((current_menu>BITE_CURVE_ENTRY) && (BITE_CURVE_ENTRY_END))) {
        float x = strtof(token,&endptr);
        if (endptr > token) {
            // some remaining string
            if ((*endptr!='\0') && (*endptr!='\n') && (*endptr!='\r') && (strlen(endptr) < USB_BUFFER_SIZE)) {
                printf("Invalid trailing letters ignored: %s\n", endptr);
                *err = 0;
            }
            xy_vals = cal_curve_f2i(x,CAL_CURVE_RES) & 0xFFFFFFFF;
        }
        else {
            *err = -1;
            printf("Invalid value: %s", token);
        }
    }
    else {
        uint32_t x = strtol(token,&endptr,0);
        if (endptr > token) {
            // some remaining string
            if ((*endptr!='\0') && (*endptr!='\n') && (*endptr!='\r') && (strlen(endptr) < USB_BUFFER_SIZE)) {
                printf("Invalid trailing letters ignored: %s\n", endptr);
                *err = 0;
            }
            xy_vals = x & 0xFFFFFFFF;
        }
        else {
            *err = -1;
            printf("Invalid values: %s", token);
        }
    }
    token = strtok(NULL,delim);
    uint32_t y = strtol(token,&endptr,0);
    if (endptr > token) {
        // some remaining string
        if ((*endptr!='\0') && (*endptr!='\n') && (*endptr!='\r') && (strlen(endptr) < USB_BUFFER_SIZE)) {
            printf("Invalid trailing letters ignored: %s\n", endptr);
            *err = 0;
        }
        xy_vals |= (uint64_t)(y & 0xFFFFFFFF) << 32;
    }
    else {
        *err = -1;
        printf("Invalid value: %s", token);
    }
    return xy_vals;
}

static inline uint64_t parse_usb_input(char* usb_in,int *err) {
    int current_menu = get_menu_id();
    switch (current_menu) {
        int usb_sel;
        uint64_t usb_val;
        int err_log;
        case MAIN_MENU:
            usb_sel = get_usb_selection(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) {
                switch (usb_sel) {
                    case 1: return DEVICE_MENU;
                    case 2: return MIDI_MENU;
                    case 3: return MAPPINGS_MENU;
                    case 4: return CALIBRATION_MENU;
                    case 5: return SAVE_CONFIG_MENU;
                    case 6: return LOGGING_MENU;
                    case 7: return EXIT;
                    default: return -1;
                }
            }
            else return -1;
        case DEVICE_MENU:
            usb_sel = get_usb_selection(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) {
                switch (usb_sel) {
                    case 1: return CONNECTION_ENTRY;
                    case 2: return DEGLITCH_TIME_ENTRY;
                    case 3: return BUTTON_CLICK_TIME_ENTRY;
                    case 4: return EXIT;
                    default: return -1;
                }
            }    
            else return -1;     
        case MIDI_MENU:
            usb_sel = get_usb_selection(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) {
                switch (usb_sel) {
                    case 1: return GROUP_ENTRY;
                    case 2: return CHANNEL_ENTRY;
                    case 3: return PROGRAM_ENTRY;
                    case 4: return BANK_ENTRY;
                    case 5: return MONO_POLY_MODE_ENTRY;
                    case 6: return EXIT;
                    default: return -1;
                }
            }
            else return -1;
        case MAPPINGS_MENU:
            usb_sel = get_usb_selection(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) {
                switch (usb_sel) {
                    case 1: return BREATH_CTRL_ENTRY;
                    case 2: return BC_DEFAULT_ENTRY;
                    case 3: return VELOCITY_ENTRY;
                    case 4: return VEL_DEFAULT_ENTRY;
                    case 5: return PRESSURE_ENTRY;
                    case 6: return PRES_DEFAULT_ENTRY;
                    case 7: return PORTAMENTO_ENTRY;
                    case 8: return PORT_DEFAULT_ENTRY;
                    case 9: return SUSTAIN_ENTRY;
                    case 10: return SUS_TH_ENTRY;
                    case 11: return MOD_WHEEL_ENTRY;
                    case 12: return MW_DEFAULT_ENTRY;
                    case 13: return FILTER_ENTRY;
                    case 14: return FLTR_DEFAULT_ENTRY;
                    case 15: return FOOT_CTRL_ENTRY;
                    case 16: return FC_DEFAULT_ENTRY;
                    case 17: return CH_VOLUME_ENTRY;
                    case 18: return CHV_DEFAULT_ENTRY;
                    case 19: return EXP_CTRL_ENTRY;
                    case 20: return EC_DEFAULT_ENTRY;
                    case 21: return EXIT;
                    default: return -1;
                }
            }
            else return -1;
        case CALIBRATION_MENU:
            usb_sel = get_usb_selection(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) {
                switch (usb_sel) {
                    case 1: return NOTE_ON_TH_ENTRY;
                    case 2: return NOTE_OFF_TH_ENTRY;
                    case 3: return BREATH_CURVE_ENTRY;
                    case 4: return BITE_CURVE_ENTRY;
                    case 5: return EXTRA_CTRL_CURVE_ENTRY;
                    case 6: return EXIT;
                    default: return -1;
                }
            }
            else return -1;
        case SAVE_CONFIG_MENU:
            usb_sel = get_usb_selection(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) {
                switch (usb_sel) {
                    case 1: return SAVE_CONFIG_ENTRY;
                    case 2: return RESET_ENTRY;
                    case 3: return EXIT;
                    default: return -1;
                }
            }
            else return -1;
        case SAVE_VALUE:
            usb_sel = get_usb_selection(usb_in,&err_log);
            *err = err_log;
            if (err_log=-1) {
                switch (usb_sel) {
                    case 1: return SAVE_VALUE+1;
                    case 2: return SAVE_VALUE;
                    default: return SAVE_VALUE+1;
                }
            }
            else return -1;
        case CONNECTION_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case DEGLITCH_TIME_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case BUTTON_CLICK_TIME_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case GROUP_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case PROGRAM_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case BANK_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case MONO_POLY_MODE_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case BREATH_CTRL_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case BC_DEFAULT_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case VELOCITY_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case VEL_DEFAULT_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case PRESSURE_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case PRES_DEFAULT_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case PORTAMENTO_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case PORT_DEFAULT_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case SUSTAIN_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case SUS_TH_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case MOD_WHEEL_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case MW_DEFAULT_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case FILTER_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case FLTR_DEFAULT_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case FOOT_CTRL_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case FC_DEFAULT_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case CH_VOLUME_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case CHV_DEFAULT_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case EXP_CTRL_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case EC_DEFAULT_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case NOTE_ON_TH_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case NOTE_OFF_TH_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case BREATH_CURVE_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case BITE_CURVE_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case EXTRA_CTRL_CURVE_ENTRY:
            usb_val = get_usb_val(usb_in,&err_log);
            *err = err_log;
            if (err_log!=-1) return usb_val;
            else return -1;
        case MIDI_STATE_LOG:
            if (*usb_in!='\0') {
                return EXIT;
            }
            else return MIDI_STATE_LOG;
        case CONFIG_LOG:
            if (*usb_in!='\0') {
                return EXIT;
            }
            else return CONFIG_LOG;
        default:
            if (is_curve_entry(current_menu)) {
                usb_val = get_usb_curve_vals(usb_in,&err_log);
                *err = err_log;
                if (err_log!=-1) return usb_val;
                else return -1;
            }
            else return -1;
    }
}

static inline void print_menu_usb_interface(void) {
    uint32_t current_menu = get_menu_id();
    uint32_t current_item = get_item();
    
    // reset display update flag
    update_display = false;
    switch (current_menu)
    {
        case MAIN_MENU:
            printf("Main Menu\n");
            printf("---------\n");
            printf("1) Device\n");
            printf("2) MIDI\n");
            printf("3) Mappings\n");
            printf("4) Calibration\n");
            printf("5) Save Config\n");
            printf("6) Logging\n");
            printf("7) Exit\n");
            printf("Enter choice: ");
            break;
        case DEVICE_MENU:
            printf("Device Menu\n");
            printf("-----------\n");
            printf("1) Connection: %s\n", config_buffer.connection);
            printf("2) Deglitch time: %d ms\n", config_buffer.t_deglitch_ms);
            printf("3) Button click time: %d ms\n", config_buffer.t_button_click_ms);
            printf("4) Back\n");
            printf("Enter choice: ");
            break;
        case MIDI_MENU:
            printf("MIDI Menu\n");
            printf("---------\n");
            printf("1) Group:   %d\n", config_buffer.group);
            printf("2) Channel: %d\n", config_buffer.channel);
            printf("3) Program: %d\n", config_buffer.program);
            printf("4) Bank:    %d\n", config_buffer.bank);
            printf("5) Mono/Poly Mode: %s\n", config_buffer.mono_poly_mode);
            printf("6) Back\n");
            printf("Enter choice: ");
            break;
        case MAPPINGS_MENU:
            printf("Mappings Menu\n");
            printf("-------------\n");
            printf("No mapping = 0\n");
            printf("Constant   = 1\n");
            printf("Breath controller = 2\n");
            printf("Bite controller   = 3\n");
            printf("Extra controller  = 4\n");
            printf("-------------\n");
            printf("1) Breath controller: %u\n", config_buffer.breath_ctrl);
            if (config_buffer.breath_ctrl==CONST) {
            printf("2) Value: %d\n", config_buffer.bc_default);
            }
            printf("3) Velocity: %u\n", config_buffer.velocity);
            if (config_buffer.vel_default==CONST) {
            printf("4) Value: %d\n", config_buffer.vel_default);
            }
            printf("5) Pressure: %u\n", config_buffer.pressure);
            if (config_buffer.pressure==CONST) {
            printf("6) Value: %d\n", config_buffer.pres_default);
            }
            printf("7) Portamento: %u\n", config_buffer.portamento);
            if (config_buffer.portamento==CONST) {
            printf("8) Port Default: %d\n", config_buffer.port_default);
            }
            printf("9) Sustain: %u\n", config_buffer.sustain);
            if (config_buffer.sustain) {
            printf("10) Threshold: %u\n", config_buffer.sus_th);
            }
            printf("11) Modulation Wheel: %u\n", config_buffer.mod_wheel);
            if (config_buffer.mod_wheel==CONST) {
            printf("12) Value: %d\n", config_buffer.mw_default);
            }
            printf("13) Filter: %u\n", config_buffer.filter);
            if (config_buffer.filter) {
            printf("14) Value: %d\n", config_buffer.fltr_default);
            }
            printf("15) Foot Controller: %u\n", config_buffer.foot_ctrl);
            if (config_buffer.foot_ctrl) {
            printf("16) Value: %d\n", config_buffer.fc_default);
            }
            printf("17) Channel Volume: %u\n", config_buffer.ch_volume);
            if (config_buffer.ch_volume) {
            printf("18) Value: %d\n", config_buffer.chv_default);
            }
            printf("19) Expression controller: %u\n", config_buffer.exp_ctrl);
            if (config_buffer.exp_ctrl) {
            printf("20) Value: %d\n", config_buffer.ec_default);
            }
            printf("21) Back\n");
            printf("Enter choice: ");
            break;
        case CALIBRATION_MENU:
            printf("Calibration Menu\n");
            printf("----------------\n");
            printf("1) Note On Threshold: %u\n", config_buffer.note_on_th);
            printf("2) Note Off Threshold: %u\n", config_buffer.note_off_th);
            printf("3) Breath Curve\n");
            printf("4) Bite Curve\n");
            printf("5) Extra Ctrl Curve\n");
            printf("6) Back\n");
            printf("Enter choice: ");
            break;
        case SAVE_CONFIG_MENU:
            printf("Save Config Menu\n");
            printf("----------------\n");
            printf("1) Save\n");
            printf("2) Reset\n");
            printf("3) Cancel\n");
            printf("Enter choice: ");
            break;
        case LOGGING_MENU:
            printf("Logging Menu\n");
            printf("------------\n");
            printf("1) MIDI monitor\n");
            printf("2) Print config\n");
            printf("3) Back\n");
            printf("Enter choice: ");
            break;
        case SAVE_VALUE:
            printf("Confirm save value\n");
            printf("1) Save [default for any (or no) input]\n");
            printf("2) Cancel\n");
            printf("Enter choice: ");
        case CONNECTION_ENTRY:
            printf("Connection selected\n");
            printf("Enter new value (0 = usb, 1 = bluetooth): ");
            break;
        case GROUP_ENTRY:
            printf("Group selected\n");
            printf("Enter new group (0-255): ");
            break;
        case CHANNEL_ENTRY:
            printf("Channel selected\n");
            printf("Enter new channel (0-15): ");
            break;
        case MONO_POLY_MODE_ENTRY:
            printf("Mono/Poly selected\n");
            printf("Enter new mode (mono or poly): ");
            break;
        case BREATH_CTRL_ENTRY:
            printf("Breath controller mapping selected\n");
            printf("Enter new mapping: ");
            break;
        case BC_DEFAULT_ENTRY:
            printf("Breath controller const. val. selected\n");
            printf("Enter new value: ");
            break;
        case VELOCITY_ENTRY:
            printf("Velocity mapping selected\n");
            printf("Enter new mapping: ");
            break;
        case VEL_DEFAULT_ENTRY:
            printf("Velocity const. val. selected\n");
            printf("Enter new value: ");
            break;
        case PRESSURE_ENTRY:
            printf("Pressure mapping selected\n");
            printf("Enter new mapping: ");
            break;
        case PRES_DEFAULT_ENTRY:
            printf("Pressure const. val. selected\n");
            printf("Enter new value: ");
            break;
        case PORTAMENTO_ENTRY:
            printf("Portamento mapping selected\n");
            printf("Enter new mapping: ");
            break;
        case PORT_DEFAULT_ENTRY:
            printf("Portamento const. val. selected\n");
            printf("Enter new value: ");
            break;
        case SUSTAIN_ENTRY:
            printf("Sustain mapping selected\n");
            printf("Enter new mapping: ");
            break;
        case SUS_TH_ENTRY:
            printf("Sustain threshold selected\n");
            printf("Enter new threshold: ");
            break;
        case MOD_WHEEL_ENTRY:
            printf("Modulation wheel mapping selected\n");
            printf("Enter new mapping: ");
            break;
        case MW_DEFAULT_ENTRY:
            printf("Mod wheel const. val. selected\n");
            printf("Enter new value: ");
            break;
        case FILTER_ENTRY:
            printf("Filter mapping selected\n");
            printf("Enter new mapping: ");
            break;
        case FLTR_DEFAULT_ENTRY:
            printf("Filter const. val. selected\n");
            printf("Enter new value: ");
            break;
        case FOOT_CTRL_ENTRY:
            printf("Foot controller mapping selected\n");
            printf("Enter new mapping: ");
            break;
        case FC_DEFAULT_ENTRY:
            printf("Foot controller const. val. selected\n");
            printf("Enter new value: ");
            break;
        case CH_VOLUME_ENTRY:
            printf("Channel volume mapping selected\n");
            printf("Enter new mapping: ");
            break;
        case CHV_DEFAULT_ENTRY:
            printf("Channel volume const. val. selected\n");
            printf("Enter new value: ");
            break;
        case EXP_CTRL_ENTRY:
            printf("Expression controller mapping selected\n");
            printf("Enter new mapping: ");
            break;
        case EC_DEFAULT_ENTRY:
            printf("Expression controller const. val. selected\n");
            printf("Enter new value: ");
            break;
        case NOTE_ON_TH_ENTRY:
            printf("Note on threshold selected\n");
            printf("Enter new threshold value: ");
            break;
        case NOTE_OFF_TH_ENTRY:
            printf("Note off threshold selected\n");
            printf("Enter new threshold value: ");
            break;
        case BREATH_CURVE_ENTRY:
            printf("Edit breath curve\n");
            printf("Point:  0   1   2   3   4\n");
            printf("in:     ");
            for (int i=0; i<CAL_CURVE_SIZE; i++) {
            printf("%d ", config_buffer.breath_curve_in[i]);
            }
            printf("\n");
            printf("out:    ");
            for (int i=0; i<CAL_CURVE_SIZE; i++) {
                printf("%.02f ", config_buffer.breath_curve_out[i]);
            }
            printf("\n");
            printf("Select point: ");
            break;
        case BITE_CURVE_ENTRY:
            printf("Edit bite curve\n");
            printf("Point:  0   1   2   3   4\n");
            printf("in:     ");
            for (int i=0; i<CAL_CURVE_SIZE; i++) {
            printf("%d ", config_buffer.bite_curve_in[i]);
            }
            printf("\n");
            printf("out:    ");
            for (int i=0; i<CAL_CURVE_SIZE; i++) {
                printf("%.02f ", config_buffer.bite_curve_out[i]);
            }
            printf("\n");
            printf("Select point: ");
            break;
        case EXTRA_CTRL_CURVE_ENTRY:
            printf("Edit extra controller curve\n");
            printf("Point:  0   1   2   3   4\n");
            printf("in:     ");
            for (int i=0; i<CAL_CURVE_SIZE; i++) {
            printf("%d ", config_buffer.bite_curve_in[i]);
            }
            printf("\n");
            printf("out:    ");
            for (int i=0; i<CAL_CURVE_SIZE; i++) {
                printf("%.02f ", config_buffer.bite_curve_out[i]);
            }
            printf("\n");
            printf("Select point: ");
            break;
        default:
            if ((current_menu>BREATH_CURVE_ENTRY) && (BREATH_CURVE_ENTRY_END)) {
                printf("point %d selected");
                printf("Enter x and y value (ex: 1.0 0x1000): ");
            }
            else if ((current_menu>BITE_CURVE_ENTRY) && (BITE_CURVE_ENTRY_END)) {
                printf("point %d selected");
                printf("Enter x and y value (ex: 1.0 0x10000000): ");
            }
            else if ((current_menu>EXTRA_CTRL_CURVE_ENTRY) && (EXTRA_CTRL_CURVE_ENTRY_END)) {
                printf("point %d selected");
                printf("Enter x and y value (ex: 0x100000 0x10000000): ");
            }
            break;
    }
}
static inline void print_menu_lcd_interface(void) {
    // LCD interface is not implemented yet. Placeholder for future display logic.
}

// Invoked when line state DTR & RTS are changed via SET_CONTROL_LINE_STATE
void tud_cdc_line_state_cb(uint8_t itf, bool dtr, bool rts) {
    (void)itf;
    (void)rts;

    if (dtr) {
        // Terminal connected
        update_display = true;
        menu_active = true;
        sleep_ms(100); // delay to give terminal time to connect/initialize
        led_blink_triple(200);
    } else {
        // Terminal disconnected
        menu_active = false;
        led_blink_triple(200);
        led_blink_triple(200);
        led_blink_triple(200);
    }
}

void menu_process(void) {
    if (USB_INTERFACE) {
        if (tud_cdc_connected() && menu_active) {
            static char usb_buffer[USB_BUFFER_SIZE];
            int err_log;
            int current_menu = get_menu_id();
            if (update_display) {
                print_menu_usb_interface();
            }
            usb_read_line(usb_buffer);
            if (*usb_buffer != '\0') {
                uint64_t menu_sel = parse_usb_input(usb_buffer,&err_log);
                if (err_log!=-1) {
                    update_item(menu_sel);
                    select_item();
                }
            }
            else if (is_log(current_menu)) {
                select_item();
            }
        }
    }
    else if (LCD_INTERFACE) {
        if (update_display) {
            print_menu_lcd_interface();
        }
        if (!menu_inputs_isempty()) {
            menu_input_event_t buttons_in = get_menu_input();
            int current_menu = get_menu_id();
            int base;
            if ((buttons_in.wheel == 1) || buttons_in.right || buttons_in.up) {
                if (is_menu(current_menu)) {
                    next_item();
                }
                else if (base = is_curve_entry(current_menu)) {
                    int i_pt = (current_menu - base - 1) / 2;
                    // don't do else if so it can handle multiple inputs as both not just one, ignore wheel in curve menus
                    if (buttons_in.right) {
                        // x
                        update_menu_id(base + 2*i_pt + 1);
                        increase_val();
                    }
                    if (buttons_in.up) {
                        // y
                        update_menu_id(base + 2*i_pt + 2);
                        increase_val();
                    }
                }
                else {
                    increase_val();
                }
            }
            if ((buttons_in.wheel == -1) || buttons_in.left || buttons_in.down) {
                if (is_menu(current_menu)) {
                    prev_item();
                }
                else if (base = is_curve_entry(current_menu)) {
                    int i_pt = (current_menu - base - 1) / 2;
                    // don't do else if so it can handle multiple inputs as both not just one, ignore wheel in curve menus
                    if (buttons_in.left) {
                        // x
                        update_menu_id(base + 2*i_pt + 1);
                        decrease_val();
                    }
                    if (buttons_in.down) {
                        // y
                        update_menu_id(base + 2*i_pt + 2);
                        decrease_val();
                    }
                }
                else {
                    decrease_val();
                }
            }
            if (buttons_in.center) {
                select_item();
            }
        }
        
    }
}