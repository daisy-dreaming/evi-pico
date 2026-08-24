#include "menu.h"

#define STACK_DEPTH 64
#define USB_INTERFACE 1
#define LCD_INTERFACE 0
#define USB_BUFFER_SIZE 64
#define CAL_CURVE_RES 32

#define CLEAR "\033[2J\033[H"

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
    PORT_ON_TH_ENTRY,
    PORT_OFF_TH_ENTRY,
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
    SAVE_CONFIG_ENTRY,
    DISCARD_CHANGES_ENTRY,
    RESET_CONFIG_ENTRY,
    SAVE_CONFIG_MENU_END,

    LOGGING_MENU = 0x600,
    MIDI_STATE_LOG,
    CONFIG_LOG,
    LOGGING_MENU_END,

    MIDI_INPUT_MENU = 0x700,
    MIDI_INPUT_MENU_END,

    MAIN_MENU_END = 0x800,

    SAVE_VALUE_MENU = 0x900,
    SAVE_VAL_TO_CONFIG,
    SAVE_VALUE,
    RESET_VALUE,
    SAVE_VALUE_MENU_END,

    EXIT = 0xFFFF
};

// TODO: add new menu options to next/prev items functions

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
evi_config_t config_buffer;
bool update_display = false;
uint8_t serial_state = 0;
bool serial_connected = false;
bool serial_startup_delay = false;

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
        uint32_t count = tud_cdc_read(buffer,USB_BUFFER_SIZE);
        buffer[count] = '\0'; // null terminate the string
        // echo
        printf(buffer);
    }
}
static inline bool is_curve_menu(uint16_t menu_id) {
    return ((menu_id == BREATH_CURVE_ENTRY) || (menu_id == BITE_CURVE_ENTRY) || (menu_id == EXTRA_CTRL_CURVE_ENTRY));
}
static inline bool is_menu(uint16_t menu_id) {
    return ((menu_id==MAIN_MENU) || (menu_id==DEVICE_MENU) || (menu_id==MIDI_MENU) || (menu_id==MAPPINGS_MENU) || (menu_id==CALIBRATION_MENU) || is_curve_menu(menu_id) || (menu_id==SAVE_CONFIG_MENU) || (menu_id==LOGGING_MENU) || (menu_id==SAVE_VALUE_MENU));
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
static inline bool is_entry(uint16_t menu_id) {
    return (((menu_id > DEVICE_MENU) && (menu_id < DEVICE_MENU_END)) || ((menu_id > MIDI_MENU) && (menu_id < MIDI_MENU_END)) || ((menu_id > MAPPINGS_MENU) && (menu_id < MAPPINGS_MENU_END)) || ((menu_id > CALIBRATION_MENU) && (menu_id < CALIBRATION_MENU_END)) || is_curve_entry(menu_id));
}
static inline bool is_log(uint16_t menu_id) {
    return ((menu_id > LOGGING_MENU) && (menu_id < LOGGING_MENU_END));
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
                update_item(RESET_CONFIG_ENTRY);
            }
            else if (current_item==EXIT){
                update_item(SAVE_CONFIG_ENTRY);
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
        case SAVE_VALUE_MENU:
            if ((current_item +1) == SAVE_VALUE_MENU_END) {
                update_item(EXIT);
            }
            else if (current_item == EXIT) {
                update_item(SAVE_VAL_TO_CONFIG);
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
                update_item(RESET_CONFIG_ENTRY);
            }
            else if (current_item == SAVE_CONFIG_ENTRY){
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
            if ((current_item - 1) == SAVE_VALUE) {
                update_item(EXIT);
            }
            else if (current_item == EXIT) {
                update_item(SAVE_VALUE_MENU_END - 1);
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
        case PORT_ON_TH_ENTRY:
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
        case PORT_OFF_TH_ENTRY:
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
        case PORT_ON_TH_ENTRY:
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
        case PORT_OFF_TH_ENTRY:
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
static inline void save_value_menu(uint64_t sel) {
    switch (sel) {
        menu_entry_t current_menu;
        case SAVE_VAL_TO_CONFIG:
            menu_pop(); // save value
            current_menu = menu_peek();
            current_menu.data(current_menu.param);
            menu_pop(); // prev entry
            update_config(&evi_config,config_buffer);
            break;
        case SAVE_VALUE:
            // save to local config
            menu_pop(); // save value
            current_menu = menu_peek();
            current_menu.data(current_menu.param);
            menu_pop(); // prev entry
            break;
        case RESET_VALUE:
            // pop this and prev entry to exit w/o saving value to local config
            menu_pop();
            menu_pop();
            break;
        case EXIT:
            // pop this entry to set diff value
            menu_pop();
            break;
        default:
            break;
    }
}
static inline void select_item(void) {
    menu_entry_t current_menu = menu_peek();
    if (is_menu(current_menu.menu_id) || is_curve_menu(current_menu.menu_id)) {
        current_menu.data(current_menu.param);
        update_display = true;
    }
    else if (is_log(current_menu.menu_id) || (current_menu.menu_id==MIDI_INPUT_MENU)) {
        current_menu.data(current_menu.param);
    }
    // ask to confirm value
    else if (is_entry(current_menu.menu_id) || is_curve_entry(current_menu.menu_id)!=0) {
        menu_entry_t entry;
        entry.menu_id = SAVE_VALUE_MENU;
        entry.param = SAVE_VAL_TO_CONFIG; // default to yes
        entry.data = (menu_fn)&save_value_menu;
        menu_push(entry);
        update_display = true;
    }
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
        strcpy(config_buffer.mono_poly_mode, "poly");
    }
    else {
        strcpy(config_buffer.mono_poly_mode, "mono");
    }
}
static inline void bc_default_entry(uint64_t val) {
    config_buffer.bc_default = val;
}
static inline void breath_ctrl_entry(uint64_t val) {
    config_buffer.breath_ctrl = val;
    // if constant selected go to default before returning to menu
    if (val==CONST) {
        menu_entry_t current_menu = menu_pop();
        menu_entry_t default_entry = {
            .menu_id = BC_DEFAULT_ENTRY,
            .param = config_buffer.bc_default,
            .data = (menu_fn)&bc_default_entry
        };
        menu_push(default_entry);
        menu_push(current_menu);
    }
}
static inline void vel_default_entry(uint64_t val) {
    config_buffer.vel_default = val;
}
static inline void velocity_entry(uint64_t val) {
    config_buffer.velocity = val;
        // if constant selected go to default before returning to menu
    if (val==CONST) {
        menu_entry_t current_menu = menu_pop();
        menu_entry_t default_entry = {
            .menu_id = VEL_DEFAULT_ENTRY,
            .param = config_buffer.vel_default,
            .data = (menu_fn)&vel_default_entry
        };
        menu_push(default_entry);
        menu_push(current_menu);
    }
}
static inline void pres_default_entry(uint64_t val) {
    config_buffer.pres_default = val;
}
static inline void pressure_entry(uint64_t val) {
    config_buffer.pressure = val;
        // if constant selected go to default before returning to menu
    if (val==CONST) {
        menu_entry_t current_menu = menu_pop();
        menu_entry_t default_entry = {
            .menu_id = PRES_DEFAULT_ENTRY,
            .param = config_buffer.pres_default,
            .data = (menu_fn)&pres_default_entry
        };
        menu_push(default_entry);
        menu_push(current_menu);
    }
}
static inline void port_on_th_entry(uint64_t val) {
    config_buffer.port_on_th = val;
}
static inline void port_off_th_entry(uint64_t val) {
    config_buffer.port_off_th = val;
}
static inline void port_default_entry(uint64_t val) {
    config_buffer.port_default = val;
}
static inline void portamento_entry(uint64_t val) {
    config_buffer.portamento = val;
        // if constant selected go to default before returning to menu
    if (val==CONST) {
        menu_entry_t current_menu = menu_pop();
        menu_entry_t default_entry = {
            .menu_id = PORT_DEFAULT_ENTRY,
            .param = config_buffer.port_default,
            .data = (menu_fn)&port_default_entry
        };
        menu_push(default_entry);
        menu_push(current_menu);
    }
}
static inline void sustain_entry(uint64_t val) {
    config_buffer.sustain = val;
}
static inline void sus_th_entry(uint64_t val) {
    config_buffer.sus_th = val;
}
static inline void mw_default_entry(uint64_t val) {
    config_buffer.mw_default = val;
}
static inline void mod_wheel_entry(uint64_t val) {
    config_buffer.mod_wheel = val;
        // if constant selected go to default before returning to menu
    if (val==CONST) {
        menu_entry_t current_menu = menu_pop();
        menu_entry_t default_entry = {
            .menu_id = MW_DEFAULT_ENTRY,
            .param = config_buffer.mw_default,
            .data = (menu_fn)&mw_default_entry
        };
        menu_push(default_entry);
        menu_push(current_menu);
    }
}
static inline void fltr_default_entry(uint64_t val) {
    config_buffer.fltr_default = val;
}
static inline void filter_entry(uint64_t val) {
    config_buffer.filter = val;
        // if constant selected go to default before returning to menu
    if (val==CONST) {
        menu_entry_t current_menu = menu_pop();
        menu_entry_t default_entry = {
            .menu_id = FLTR_DEFAULT_ENTRY,
            .param = config_buffer.fltr_default,
            .data = (menu_fn)&fltr_default_entry
        };
        menu_push(default_entry);
        menu_push(current_menu);
    }
}
static inline void fc_default_entry(uint64_t val) {
    config_buffer.fc_default = val;
}
static inline void foot_ctrl_entry(uint64_t val) {
    config_buffer.foot_ctrl = val;
        // if constant selected go to default before returning to menu
    if (val==CONST) {
        menu_entry_t current_menu = menu_pop();
        menu_entry_t default_entry = {
            .menu_id = FC_DEFAULT_ENTRY,
            .param = config_buffer.fc_default,
            .data = (menu_fn)&fc_default_entry
        };
        menu_push(default_entry);
        menu_push(current_menu);
    }
}
static inline void chv_default_entry(uint64_t val) {
    config_buffer.chv_default = val;
}
static inline void ch_volume_entry(uint64_t val) {
    config_buffer.ch_volume = val;
        // if constant selected go to default before returning to menu
    if (val==CONST) {
        menu_entry_t current_menu = menu_pop();
        menu_entry_t default_entry = {
            .menu_id = CHV_DEFAULT_ENTRY,
            .param = config_buffer.chv_default,
            .data = (menu_fn)&chv_default_entry
        };
        menu_push(default_entry);
        menu_push(current_menu);
    }
}
static inline void ec_default_entry(uint64_t val) {
    config_buffer.ec_default = val;
}
static inline void exp_ctrl_entry(uint64_t val) {
    config_buffer.exp_ctrl = val;
        // if constant selected go to default before returning to menu
    if (val==CONST) {
        menu_entry_t current_menu = menu_pop();
        menu_entry_t default_entry = {
            .menu_id = EC_DEFAULT_ENTRY,
            .param = config_buffer.ec_default,
            .data = (menu_fn)&ec_default_entry
        };
        menu_push(default_entry);
        menu_push(current_menu);
    }
}
static inline void note_on_th_entry(uint64_t val) {
    config_buffer.note_on_th = val;
}
static inline void note_off_th_entry(uint64_t val) {
    config_buffer.note_off_th = val;
}
static inline float cal_curve_i2f(uint32_t val,const uint8_t resolution) {
    const uint32_t i_max = ((1ULL << resolution) - 1ULL);
    const float v_max = 3.3f;
    return val * v_max / i_max;
}
static inline uint32_t cal_curve_f2i(float val,const uint8_t resolution) {
    const uint32_t i_max = (1ULL << resolution) - 1ULL;
    const float v_max = 3.3f;
    return (uint32_t) (val * i_max / v_max);
}
static inline void breath_curve_entry(uint64_t val) {
    int current_menu = get_menu_id();
    if (is_curve_menu(current_menu)) {
        if ((val > BREATH_CURVE_ENTRY) && (val < BREATH_CURVE_ENTRY_END)) {
            menu_entry_t entry;
            entry.menu_id = val;
            int point = (val - (BREATH_CURVE_ENTRY + 1)) / 2;
            uint32_t x = cal_curve_f2i(evi_config.breath_curve_in[point],CAL_CURVE_RES);
            uint32_t y = evi_config.breath_curve_out[point];
            entry.param = ((uint64_t) y << 32) | x; // x = bits 31:0, y = bits 63:32
            entry.data = (menu_fn)&breath_curve_entry;
            menu_push(entry);
        }
        else if (val==EXIT) {
            menu_pop();
            return;
        }
    }
    else if (is_curve_entry(current_menu)) {
        int i_pt = (current_menu - (BREATH_CURVE_ENTRY + 1)) / 2;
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
            int point = (val - (BITE_CURVE_ENTRY + 1)) / 2;
            uint32_t x = cal_curve_f2i(evi_config.bite_curve_in[point],CAL_CURVE_RES);
            uint32_t y = evi_config.bite_curve_out[point];
            entry.param = ((uint64_t) y << 32) | x; // x = bits 31:0, y = bits 63:32
            entry.data = (menu_fn)&bite_curve_entry;
            menu_push(entry);
        }
        else if (val==EXIT) {
            menu_pop();
            return;
        }
    }
    else if (is_curve_entry(current_menu)) {
        int i_pt = (current_menu - (BITE_CURVE_ENTRY + 1)) / 2;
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
            int point = (val - (EXTRA_CTRL_CURVE_ENTRY + 1)) / 2;
            uint32_t x = cal_curve_f2i(evi_config.extra_ctrl_curve_in[point],CAL_CURVE_RES);
            uint32_t y = evi_config.extra_ctrl_curve_out[point];
            entry.param = ((uint64_t) y << 32) | x; // x = bits 31:0, y = bits 63:32
            entry.data = (menu_fn)&extra_ctrl_curve_entry;
            menu_push(entry);
        }
        else if (val==EXIT) {
            menu_pop();
            return;
        }
    }
    else if (is_curve_entry(current_menu)) {
        int i_pt = (current_menu - (EXTRA_CTRL_CURVE_ENTRY + 1)) / 2;
        uint32_t x = val & 0xFFFFFFFF;
        config_buffer.extra_ctrl_curve_in[i_pt] = cal_curve_i2f(x,CAL_CURVE_RES);
        uint32_t y = (val >> 32) & 0xFFFFFFFF;
        config_buffer.extra_ctrl_curve_out[i_pt] = y;
    }
}
static inline void midi_input_menu(uint64_t key_inputs) {
    if (key_inputs==EXIT) {
        usb_keyboard_input = false;
        menu_pop();
        update_display = true; // reset manually
    }
    // pipe usb key data to global input variable
    usb_keyboard_data = key_inputs;
}

static inline void print_midi_state(void) {
    printf(CLEAR);
    printf("MIDI state:\n");
    printf("  Note : %s\n", midi_state.note_on ? "on" : "off");
    printf("  pitch: %s\n", note_names[midi_state.pitch]);
    printf("  velocity: 0x%04X\n", midi_state.velocity);
    printf("  pitch bend: 0x%08X\n", midi_state.pitch_bend);
    printf("  pressure: 0x%08X\n", midi_state.pressure);
    printf("  portamento: %s, time = 0x%08X\n", (midi_state.portamento_on) ? "on" : "off", midi_state.portamento_time);
    printf("  modulation wheel: 0x%08X\n", midi_state.mod_wheel);
    printf("  breath controller: 0x%08X\n", midi_state.breath_ctrl);
    printf("  sustain: %s\n", midi_state.sustain ? "on" : "off");
    printf("  filter cutoff: 0x%08X\n", midi_state.filter);
    printf("  foot controller: 0x%08X\n", midi_state.foot_ctrl);
    printf("  channel volume: 0x%08X\n", midi_state.ch_volume);
    printf("  expression controller: 0x%08X\n", midi_state.exp_ctrl);
}
static inline void print_config(evi_config_t config) {
    printf("  [Device]\n");
    printf("    Connection        = %s\n", config.connection);
    printf("    Deglitch time     = %d ms\n", config.t_deglitch_ms);
    printf("    Button click time = %d ms\n", config.t_button_click_ms);
    printf("  [MIDI]\n");
    printf("    MIDI group     = %d\n", config.group);
    printf("    MIDI channel   = %d\n", config.channel);
    printf("    MIDI program   = %d\n", config.program);
    printf("    MIDI bank      = %d\n", config.bank);
    printf("    Mono/poly mode = %s\n", config.mono_poly_mode);
    printf("  [Mappings]\n");
    printf("    Breath controller mapping           = %s\n", mapping_names[config.breath_ctrl]);
    printf("    Breath controller default value     = %d\n", config.bc_default);
    printf("    Velocity mapping                    = %s\n", mapping_names[config.velocity]);
    printf("    Velocity default value              = %d\n", config.vel_default);
    printf("    Pressure mapping                    = %s\n", mapping_names[config.pressure]);
    printf("    Pressure default value              = %d\n", config.pres_default);
    printf("    Portamento mapping                  = %s\n", mapping_names[config.portamento]);
    printf("    Portamento on threshold             = %d\n", config.port_on_th);
    printf("    Portamento off threshold            = %d\n", config.port_off_th);
    printf("    Portamento default value            = %d\n", config.port_default);
    printf("    Sustain mapping                     = %s\n", mapping_names[config.sustain]);
    printf("    Sustain threshold                   = %d\n", config.sus_th);
    printf("    Modulation wheel mapping            = %s\n", mapping_names[config.mod_wheel]);
    printf("    Modulation wheel default value      = %d\n", config.mw_default);
    printf("    Filter cutoff mapping               = %s\n", mapping_names[config.filter]);
    printf("    Filter cutoff default value         = %d\n", config.fltr_default);
    printf("    Foot controller mapping             = %s\n", mapping_names[config.foot_ctrl]);
    printf("    Foot controller default value       = %d\n", config.fc_default);
    printf("    Channel volume mapping              = %s\n", mapping_names[config.ch_volume]);
    printf("    Channel volume default value        = %d\n", config.chv_default);
    printf("    Expression controller mapping       = %s\n", mapping_names[config.exp_ctrl]);
    printf("    Expression controller default value = %d\n", config.ec_default);
    printf("  [Calibration]\n");
    printf("    Note on threshold    = %d\n", config.note_on_th);
    printf("    Note off threshold   = %d\n", config.note_off_th);
    printf("    Breath curve in      = ");
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        printf("%f ", config.breath_curve_in[i]);
    }
    printf("\n");
    printf("    Breath curve out     = ");
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        printf("%u ", config.breath_curve_out[i]);
    }
    printf("\n");
    printf("    Bite curve in        = ");
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        printf("%f ", config.bite_curve_in[i]);
    }
    printf("\n");
    printf("    Bite curve out       = ");
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        printf("%u ", config.bite_curve_out[i]);
    }
    printf("\n");
    printf("    Extra ctrl curve in  = ");
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        printf("%u ", config.extra_ctrl_curve_in[i]);
    }
    printf("\n");
    printf("    Extra ctrl curve out = ");
    for (int i = 0; i < CAL_CURVE_SIZE; i++) {
        printf("%u ", config.extra_ctrl_curve_out[i]);
    }
    printf("\n");
}

static inline void midi_state_log(uint64_t menu_select) {
    if (menu_select == EXIT) {
        menu_pop();
        update_display=true;
        return;
    }
    if (midi_state_change) {
        print_midi_state();
    }
}
static inline void config_log(uint64_t menu_select) {
    if (menu_select==EXIT) {
        menu_pop();
        update_display=true;
        return;
    }
    if (update_display) {
        printf(CLEAR);
        printf("Local config:\n");
        print_config(config_buffer);
        printf("Active config:\n");
        print_config(evi_config);
        evi_config_t config;
        read_config_file(&config);
        printf("Reading config file:\n");
        print_config(config);
        printf("\n");
        lfs_file_t config_file;
        char buf[2048];
        lfs_file_open(&lfs,&config_file,file_path,LFS_O_RDONLY);
        int count = lfs_file_read(&lfs,&config_file,buf,2048);
        buf[count] = '\0';
        printf(buf);
        lfs_file_close(&lfs,&config_file);
        update_display=false;
    }
}

static inline void device_menu(uint64_t menu_select) {
    menu_entry_t entry;
    switch (menu_select)
    {
        case CONNECTION_ENTRY:
            entry.menu_id = CONNECTION_ENTRY;
            int conn;
            if (strcmp(evi_config.connection,"usb")==0) {
                conn = 0;
            }
            else if (strcmp(evi_config.connection,"bluetooth")==0) {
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
            entry.param = evi_config.t_deglitch_ms;
            entry.data = (menu_fn)&deglitch_time_entry;
            menu_push(entry);
            break;
        case BUTTON_CLICK_TIME_ENTRY:
            entry.menu_id = BUTTON_CLICK_TIME_ENTRY;
            entry.param = evi_config.t_button_click_ms;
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
static inline void midi_menu(uint64_t menu_select) {
    menu_entry_t entry;
    switch (menu_select)
    {
        case GROUP_ENTRY:
            entry.menu_id = GROUP_ENTRY;
            entry.param = evi_config.group;
            entry.data = (menu_fn)&group_entry;
            menu_push(entry);
            break;
        case CHANNEL_ENTRY:
            entry.menu_id = CHANNEL_ENTRY;
            entry.param = evi_config.channel;
            entry.data = (menu_fn)&channel_entry;
            menu_push(entry);
            break;
        case PROGRAM_ENTRY:
            entry.menu_id = PROGRAM_ENTRY;
            entry.param = evi_config.program;
            entry.data = (menu_fn)&program_entry;
            menu_push(entry);
            break;
        case BANK_ENTRY:
            entry.menu_id = BANK_ENTRY;
            entry.param = evi_config.bank;
            entry.data = (menu_fn)&bank_entry;
            menu_push(entry);
            break;
        case MONO_POLY_MODE_ENTRY:
            entry.menu_id = MONO_POLY_MODE_ENTRY;
            int mode;
            if (strcmp(evi_config.mono_poly_mode,"mono")==0) {
                mode = 0;
            }
            else if (strcmp(evi_config.mono_poly_mode,"poly")==0) {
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
static inline void mappings_menu(uint64_t menu_select) {
    menu_entry_t entry;
    switch (menu_select)
    {
        case BREATH_CTRL_ENTRY:
            entry.menu_id = BREATH_CTRL_ENTRY;
            entry.param = evi_config.breath_ctrl;
            entry.data = (menu_fn)&breath_ctrl_entry;
            menu_push(entry);
            break;
        case BC_DEFAULT_ENTRY:
            entry.menu_id = BC_DEFAULT_ENTRY;
            entry.param = evi_config.bc_default;
            entry.data = (menu_fn)&bc_default_entry;
            menu_push(entry);
            break;
        case VELOCITY_ENTRY:
            entry.menu_id = VELOCITY_ENTRY;
            entry.param = evi_config.velocity;
            entry.data = (menu_fn)&velocity_entry;
            menu_push(entry);
            break;
        case VEL_DEFAULT_ENTRY:
            entry.menu_id = VEL_DEFAULT_ENTRY;
            entry.param = evi_config.vel_default;
            entry.data = (menu_fn)&vel_default_entry;
            menu_push(entry);
            break;
        case PRESSURE_ENTRY:
            entry.menu_id = PRESSURE_ENTRY;
            entry.param = evi_config.pressure;
            entry.data = (menu_fn)&pressure_entry;
            menu_push(entry);
            break;
        case PRES_DEFAULT_ENTRY:
            entry.menu_id = PRES_DEFAULT_ENTRY;
            entry.param = evi_config.pres_default;
            entry.data = (menu_fn)&pres_default_entry;
            menu_push(entry);
            break;
        case PORTAMENTO_ENTRY:
            entry.menu_id = PORTAMENTO_ENTRY;
            entry.param = evi_config.portamento;
            entry.data = (menu_fn)&portamento_entry;
            menu_push(entry);
            break;
        case PORT_ON_TH_ENTRY:
            entry.menu_id = PORT_ON_TH_ENTRY;
            entry.param = evi_config.port_on_th;
            entry.data = (menu_fn)&port_on_th_entry;
            menu_push(entry);
            break;
        case PORT_OFF_TH_ENTRY:
            entry.menu_id = PORT_OFF_TH_ENTRY;
            entry.param = evi_config.port_off_th;
            entry.data = (menu_fn)&port_off_th_entry;
            menu_push(entry);
            break;
        case PORT_DEFAULT_ENTRY:
            entry.menu_id = PORT_DEFAULT_ENTRY;
            entry.param = evi_config.port_default;
            entry.data = (menu_fn)&port_default_entry;
            menu_push(entry);
            break;
        case SUSTAIN_ENTRY:
            entry.menu_id = SUSTAIN_ENTRY;
            entry.param = evi_config.sustain;
            entry.data = (menu_fn)&sustain_entry;
            menu_push(entry);
            break;
        case SUS_TH_ENTRY:
            entry.menu_id = SUS_TH_ENTRY;
            entry.param = evi_config.sus_th;
            entry.data = (menu_fn)&sus_th_entry;
            menu_push(entry);
            break;
        case MOD_WHEEL_ENTRY:
            entry.menu_id = MOD_WHEEL_ENTRY;
            entry.param = evi_config.mod_wheel;
            entry.data = (menu_fn)&mod_wheel_entry;
            menu_push(entry);
            break;
        case MW_DEFAULT_ENTRY:
            entry.menu_id = MW_DEFAULT_ENTRY;
            entry.param = evi_config.mw_default;
            entry.data = (menu_fn)&mw_default_entry;
            menu_push(entry);
            break;
        case FILTER_ENTRY:
            entry.menu_id = FILTER_ENTRY;
            entry.param = evi_config.filter;
            entry.data = (menu_fn)&filter_entry;
            menu_push(entry);
            break;
        case FLTR_DEFAULT_ENTRY:
            entry.menu_id = FLTR_DEFAULT_ENTRY;
            entry.param = evi_config.fltr_default;
            entry.data = (menu_fn)&fltr_default_entry;
            menu_push(entry);
            break;
        case FOOT_CTRL_ENTRY:
            entry.menu_id = FOOT_CTRL_ENTRY;
            entry.param = evi_config.foot_ctrl;
            entry.data = (menu_fn)&foot_ctrl_entry;
            menu_push(entry);
            break;
        case FC_DEFAULT_ENTRY:
            entry.menu_id = FC_DEFAULT_ENTRY;
            entry.param = evi_config.fc_default;
            entry.data = (menu_fn)&fc_default_entry;
            menu_push(entry);
            break;
        case CH_VOLUME_ENTRY:
            entry.menu_id = CH_VOLUME_ENTRY;
            entry.param = evi_config.ch_volume;
            entry.data = (menu_fn)&ch_volume_entry;
            menu_push(entry);
            break;
        case CHV_DEFAULT_ENTRY:
            entry.menu_id = CHV_DEFAULT_ENTRY;
            entry.param = evi_config.chv_default;
            entry.data = (menu_fn)&chv_default_entry;
            menu_push(entry);
            break;
        case EXP_CTRL_ENTRY:
            entry.menu_id = EXP_CTRL_ENTRY;
            entry.param = evi_config.exp_ctrl;
            entry.data = (menu_fn)&exp_ctrl_entry;
            menu_push(entry);
            break;
        case EC_DEFAULT_ENTRY:
            entry.menu_id = EC_DEFAULT_ENTRY;
            entry.param = evi_config.ec_default;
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
static inline void calibration_menu(uint64_t menu_select) {
    menu_entry_t entry;
    switch (menu_select)
    {
        case NOTE_ON_TH_ENTRY:
            entry.menu_id = NOTE_ON_TH_ENTRY;
            entry.param = evi_config.note_on_th;
            entry.data = (menu_fn)&note_on_th_entry;
            menu_push(entry);
            break;
        case NOTE_OFF_TH_ENTRY:
            entry.menu_id = NOTE_OFF_TH_ENTRY;
            entry.param = evi_config.note_off_th;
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
static inline void save_config_menu(uint64_t menu_select) {
    switch (menu_select)
    {
        case SAVE_CONFIG_ENTRY:
            update_config(&evi_config, config_buffer);
            menu_pop();
            break;
        case DISCARD_CHANGES_ENTRY:
            // throw out config and copy again from main config
            memcpy(&config_buffer,&evi_config,sizeof(evi_config_t));
            menu_pop();
            break;
        case RESET_CONFIG_ENTRY:
            // Reset config to defaults
            reset_config_file();
            update_config(&config_buffer, evi_config);
            printf("Reset to defaults. Exiting to main menu\n");
            menu_pop();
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
    update_display=true; // need to manually set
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
        case MIDI_INPUT_MENU:
            entry.menu_id = MIDI_INPUT_MENU;
            entry.param = 0;
            entry.data = (menu_fn)&midi_input_menu;
            menu_push(entry);
            usb_keyboard_input = true;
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
    memcpy(&config_buffer, &evi_config, sizeof(config_buffer));
    menu_entry_t entry = {
        .menu_id = MAIN_MENU,
        .param = DEVICE_MENU,
        .data = (menu_fn)&main_menu
    };
    menu_push(entry);
}

void deinit_menu(void) {
    while (!menu_isempty())
    {
        menu_pop();
    }
}

static inline int get_usb_selection(char *buffer, int *err, bool verbose) {
    char *endptr;
    int char_count = strlen(buffer);
    int sel = strtol(buffer,&endptr,0);
    *err = 1;
    // no valid data or empty string
    if (endptr==buffer) {
        if (verbose) {
            printf("No valid characters\n");
        }
        *err = -1;
        return -1;
    }
    // some data read
    else if (endptr > buffer)
    {
        // some remaining string
        if ((*endptr!='\0') && (*endptr!='\n') && (*endptr!='\r') && (endptr < (buffer + char_count))) {
            if (verbose) {
                printf("Invalid trailing letters ignored: %s\n", endptr);
            }
            *err = 0;
        }
    }
    return sel;
}
static inline uint64_t get_usb_val(char *buffer, int *err) {
    char *endptr;
    *err = 1;
    int char_count = strlen(buffer);
    uint64_t sel = strtoull(buffer,&endptr,0);
    // no valid data or empty string
    if (endptr==buffer) {
        printf("No valid characters\n");
        *err = -1;
        return -1;
    }
    // some data read
    else if (endptr > buffer)
    {
        // some remaining string
        if ((*endptr!='\0') && (*endptr!='\n') && (*endptr!='\r') && (endptr < (buffer + char_count))) {
            printf("Invalid trailing letters ignored: %s\n", endptr);
            *err = 0;
        }
    }
    return sel;
}
static inline uint64_t get_usb_curve_vals(char *buffer, int *err) {
    uint64_t xy_vals = 0;
    int current_menu = get_menu_id();
    const char *delim = " \t\n\r";
    int char_count = strlen(buffer);
    char *token = strtok(buffer,delim);
    char *endptr;
    *err = 1;
    if (((current_menu > BREATH_CURVE_ENTRY) && (current_menu < BREATH_CURVE_ENTRY_END)) || ((current_menu > BITE_CURVE_ENTRY) && (current_menu < BITE_CURVE_ENTRY_END))) {
        if (*token=='\0') {
            // find first non-empty string
            while ((*token == '\0') || (token < (buffer + char_count))) {
                token = strtok(NULL,delim);
            }
            if (token == (buffer + char_count)) {
                printf("No valid characters found\n");
                *err = -1;
                return -1;
            }
        }
        float x = strtof(token,&endptr);
        if (*endptr!='\0') {
            // some remaining string
            if (endptr > token) {
                xy_vals = cal_curve_f2i(x,CAL_CURVE_RES) & 0xFFFFFFFF;
                printf("Invalid trailing letters ignored: %s\n", endptr);
                *err=0;
            }
            else {
                printf("No valid characters found in \"%s\"\n", token);
                *err=-1;
                return -1;
            }
        }
        else {
            xy_vals = cal_curve_f2i(x,CAL_CURVE_RES) & 0xFFFFFFFF;
            *err = 1;
        }
    }
    else {
        if (*token=='\0') {
            // find first non-empty string
            while ((*token == '\0') || (token < (buffer + char_count))) {
                token = strtok(NULL,delim);
            }
            if (token == (buffer + char_count)) {
                printf("No valid characters found\n");
                *err = -1;
                return -1;
            }
        }
        uint32_t x = strtoul(token,&endptr,0);
        if (*endptr!='\0') {
            // some remaining string
            if (endptr > token) {
                xy_vals = x & 0xFFFFFFFF;
                printf("Invalid trailing letters ignored: %s\n", endptr);
                *err=0;
            }
            else {
                printf("No valid characters found in \"%s\"\n", token);
                *err=-1;
                return -1;
            }
        }
        else {
            xy_vals = x & 0xFFFFFFFF;
        }
    }
    token = strtok(NULL,delim);
    if (*token=='\0') {
        // find first non-empty string
        while ((*token == '\0') || (token < (buffer + char_count))) {
            token = strtok(NULL,delim);
        }
        if (token == (buffer + char_count)) {
            printf("No valid characters found\n");
            *err = -1;
            return -1;
        }
    }
    uint32_t y = strtoul(token,&endptr,0);
    if (*endptr!='\0') {
        // some remaining string
        if (endptr > token) {
            xy_vals |= ((uint64_t)y & 0xFFFFFFFF) << 32;
            printf("Invalid trailing letters ignored: %s\n", endptr);
            *err = 0;
        }
        else {
            printf("No valid characters found in \"%s\"\n", token);
            *err=-1;
            return -1;
        }
    }
    else {
        xy_vals |= (uint64_t)(y & 0xFFFFFFFF) << 32;
    }
    return xy_vals;
}

static inline uint64_t parse_usb_input(char* usb_in,int *err) {
    int current_menu = get_menu_id();
    switch (current_menu) {
        int usb_sel;
        uint64_t usb_val;
        case MAIN_MENU:
            usb_sel = get_usb_selection(usb_in,err,true);
            if (*err!=-1) {
                switch (usb_sel) {
                    case 1: return DEVICE_MENU;
                    case 2: return MIDI_MENU;
                    case 3: return MAPPINGS_MENU;
                    case 4: return CALIBRATION_MENU;
                    case 5: return SAVE_CONFIG_MENU;
                    case 6: return LOGGING_MENU;
                    case 7: return MIDI_INPUT_MENU;
                    case 8: return EXIT;
                    default: return (uint64_t) -1;
                }
            }
            else return (uint64_t)-1;
        case DEVICE_MENU:
            usb_sel = get_usb_selection(usb_in,err,true);
            if (*err!=-1) {
                switch (usb_sel) {
                    case 1: return CONNECTION_ENTRY;
                    case 2: return DEGLITCH_TIME_ENTRY;
                    case 3: return BUTTON_CLICK_TIME_ENTRY;
                    case 4: return EXIT;
                    default: return (uint64_t) -1;
                }
            }
            else return (uint64_t) -1;
        case MIDI_MENU:
            usb_sel = get_usb_selection(usb_in,err,true);
            if (*err!=-1) {
                switch (usb_sel) {
                    case 1: return GROUP_ENTRY;
                    case 2: return CHANNEL_ENTRY;
                    case 3: return PROGRAM_ENTRY;
                    case 4: return BANK_ENTRY;
                    case 5: return MONO_POLY_MODE_ENTRY;
                    case 6: return EXIT;
                    default: return (uint64_t) -1;
                }
            }
            else return (uint64_t) -1;
        case MAPPINGS_MENU:
            usb_sel = get_usb_selection(usb_in,err,true);
            if (*err!=-1) {
                switch (usb_sel) {
                    case 1: return BREATH_CTRL_ENTRY;
                    case 2: return BC_DEFAULT_ENTRY;
                    case 3: return VELOCITY_ENTRY;
                    case 4: return VEL_DEFAULT_ENTRY;
                    case 5: return PRESSURE_ENTRY;
                    case 6: return PRES_DEFAULT_ENTRY;
                    case 7: return PORTAMENTO_ENTRY;
                    case 8: return PORT_ON_TH_ENTRY;
                    case 9: return PORT_OFF_TH_ENTRY;
                    case 10: return PORT_DEFAULT_ENTRY;
                    case 11: return SUSTAIN_ENTRY;
                    case 12: return SUS_TH_ENTRY;
                    case 13: return MOD_WHEEL_ENTRY;
                    case 14: return MW_DEFAULT_ENTRY;
                    case 15: return FILTER_ENTRY;
                    case 16: return FLTR_DEFAULT_ENTRY;
                    case 17: return FOOT_CTRL_ENTRY;
                    case 18: return FC_DEFAULT_ENTRY;
                    case 19: return CH_VOLUME_ENTRY;
                    case 20: return CHV_DEFAULT_ENTRY;
                    case 21: return EXP_CTRL_ENTRY;
                    case 22: return EC_DEFAULT_ENTRY;
                    case 23: return EXIT;
                    default: return (uint64_t) -1;
                }
            }
            else return (uint64_t) -1;
        case CALIBRATION_MENU:
            usb_sel = get_usb_selection(usb_in,err,true);
            if (*err!=-1) {
                switch (usb_sel) {
                    case 1: return NOTE_ON_TH_ENTRY;
                    case 2: return NOTE_OFF_TH_ENTRY;
                    case 3: return BREATH_CURVE_ENTRY;
                    case 4: return BITE_CURVE_ENTRY;
                    case 5: return EXTRA_CTRL_CURVE_ENTRY;
                    case 6: return EXIT;
                    default: return (uint64_t) -1;
                }
            }
            else return (uint64_t) -1;
        case SAVE_CONFIG_MENU:
            usb_sel = get_usb_selection(usb_in,err,true);
            if (*err!=-1) {
                switch (usb_sel) {
                    case 1: return SAVE_CONFIG_ENTRY;
                    case 2: return DISCARD_CHANGES_ENTRY;
                    case 3: return RESET_CONFIG_ENTRY;
                    case 4: return EXIT;
                    default: return (uint64_t) -1;
                }
            }
            else return (uint64_t) -1;
        case LOGGING_MENU:
            usb_sel = get_usb_selection(usb_in,err,true);
            if (*err!=-1) {
                switch (usb_sel) {
                    case 1: return MIDI_STATE_LOG;
                    case 2: return CONFIG_LOG;
                    case 3: return EXIT;
                    default: return (uint64_t) -1;
                }
            }
            else return (uint64_t) -1;
        case MIDI_INPUT_MENU:
            // get num keys
            int num_keys = strlen(usb_in);
            // ignore trailing \n char
            if (usb_in[num_keys-1] == '\n') {
                num_keys--;
                usb_in[num_keys] = '\0';
            }
            if (strcmp(usb_in,"exit")==0) {
                return EXIT;
            }
            uint8_t key_data = 0;
            for (int i=0; i < num_keys; i++) {
                switch (usb_in[i])
                {
                    case '0':
                        key_data = 0;
                        break;
                    case '4':
                        key_data |= 0b0001;
                        break;
                    case '5':
                        key_data |= 0b0010;
                        break;
                    case '6':
                        key_data |= 0b0100;
                        break;
                    case '1':
                        key_data |= 0b1000;
                        break;
                    case '7':
                        key_data |= 0b00010000;
                        break;
                    case '8':
                        key_data |= 0b00100000;
                        break;
                    case '9':
                        key_data |= 0b01000000;
                        break;
                    default:
                        break;
                }
                if (usb_in[i]=='0') {
                    break;
                }
            }
            return key_data;
        case SAVE_VALUE_MENU:
            usb_sel = get_usb_selection(usb_in,err,false);
            if (*err!=-1) {
                switch (usb_sel) {
                    case 1: return SAVE_VAL_TO_CONFIG;
                    case 2: return SAVE_VALUE;
                    case 3: return RESET_VALUE;
                    case 4: return EXIT;
                    default: return SAVE_VAL_TO_CONFIG;
                }
            }
            else {
                *err = 0; // reset error to let save value always save by default
                return SAVE_VAL_TO_CONFIG;
            }
        // case CONNECTION_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case DEGLITCH_TIME_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case BUTTON_CLICK_TIME_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case GROUP_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case CHANNEL_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case PROGRAM_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case BANK_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case MONO_POLY_MODE_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case BREATH_CTRL_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case BC_DEFAULT_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case VELOCITY_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case VEL_DEFAULT_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case PRESSURE_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case PRES_DEFAULT_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case PORTAMENTO_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case PORT_DEFAULT_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case SUSTAIN_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case SUS_TH_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case MOD_WHEEL_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case MW_DEFAULT_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case FILTER_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case FLTR_DEFAULT_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case FOOT_CTRL_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case FC_DEFAULT_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case CH_VOLUME_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case CHV_DEFAULT_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case EXP_CTRL_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case EC_DEFAULT_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case NOTE_ON_TH_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case NOTE_OFF_TH_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case BREATH_CURVE_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case BITE_CURVE_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case EXTRA_CTRL_CURVE_ENTRY:
        //     usb_val = get_usb_val(usb_in,&err_log);
        //     *err = err_log;
        //     if (err_log!=-1) return usb_val;
        //     else return (uint64_t) -1;
        // case MIDI_STATE_LOG:
        //     if (*usb_in!='\0') {
        //         return EXIT;
        //     }
        //     else return MIDI_STATE_LOG;
        // case CONFIG_LOG:
        //     if (*usb_in!='\0') {
        //         return EXIT;
        //     }
        //     else return CONFIG_LOG;
        default:
            if (is_curve_menu(current_menu)) {
                usb_sel = get_usb_selection(usb_in,err,true);
                if (*err!=-1) {
                    if (usb_sel==-1) return EXIT;
                    else return (current_menu + 1) + 2*usb_sel;
                }
                else return (uint64_t) -1;
            }
            else if (is_curve_entry(current_menu)) {
                usb_val = get_usb_curve_vals(usb_in,err);
                if (*err!=-1) return usb_val;
                else return (uint64_t) -1;
            }
            else if (is_entry(current_menu)) {
                usb_val = get_usb_val(usb_in,err);
                if (*err!=-1) return usb_val;
                else return (uint64_t) -1;
            }
            else if (is_log(current_menu)) {
                if (*usb_in!='\0') {
                    return EXIT;
                }
                else return current_menu;
            }
            else return (uint64_t) -1;
    }
}

static inline void print_menu_usb_interface(void) {
    uint32_t current_menu = get_menu_id();
    uint32_t current_item = get_item();
    
    // reset display update flag
    if (!is_log(current_menu)) {
        update_display = false;
    }
    switch (current_menu)
    {
        case MAIN_MENU:
            printf(CLEAR);
            printf("Main Menu\n");
            printf("---------\n");
            printf("1) Device\n");
            printf("2) MIDI\n");
            printf("3) Mappings\n");
            printf("4) Calibration\n");
            printf("5) Save Config\n");
            printf("6) Logging\n");
            printf("7) Keyboard (usb) MIDI input\n");
            printf("8) Exit\n");
            printf("Enter choice: ");
            break;
        case DEVICE_MENU:
            printf(CLEAR);
            printf("Device Menu\n");
            printf("-----------\n");
            printf("1) Connection: %s\n", config_buffer.connection);
            printf("2) Deglitch time: %d ms\n", config_buffer.t_deglitch_ms);
            printf("3) Button click time: %d ms\n", config_buffer.t_button_click_ms);
            printf("4) Back\n");
            printf("Enter choice: ");
            break;
        case MIDI_MENU:
            printf(CLEAR);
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
            printf(CLEAR);
            printf("Mappings Menu\n");
            printf("-------------\n");
            printf("1) Breath controller:      %s\n", mapping_names[config_buffer.breath_ctrl]);
            if (config_buffer.breath_ctrl==CONST) {
                printf("2) Value: %d\n", config_buffer.bc_default);
            }
            printf("3) Velocity:               %s\n", mapping_names[config_buffer.velocity]);
            if (config_buffer.vel_default==CONST) {
                printf("4) Value: %d\n", config_buffer.vel_default);
            }
            printf("5) Pressure:               %s\n", mapping_names[config_buffer.pressure]);
            if (config_buffer.pressure==CONST) {
                printf("6) Value: %d\n", config_buffer.pres_default);
            }
            printf("7) Portamento:             %s\n", mapping_names[config_buffer.portamento]);
            if (config_buffer.portamento) {
                printf("8) On threshold: %d\n", config_buffer.port_on_th);
                printf("9) On threshold: %d\n", config_buffer.port_off_th);
            }
            if (config_buffer.portamento==CONST) {
                printf("10) Value: %d\n", config_buffer.port_default);
            }
            printf("11) Sustain:                %s\n", mapping_names[config_buffer.sustain]);
            if (config_buffer.sustain) {
                printf("12) Threshold: %u\n", config_buffer.sus_th);
            }
            printf("13) Modulation Wheel:      %s\n", mapping_names[config_buffer.mod_wheel]);
            if (config_buffer.mod_wheel==CONST) {
                printf("14) Value: %d\n", config_buffer.mw_default);
            }
            printf("15) Filter:                %s\n", mapping_names[config_buffer.filter]);
            if (config_buffer.filter) {
                printf("16) Value: %d\n", config_buffer.fltr_default);
            }
            printf("17) Foot Controller:       %s\n", mapping_names[config_buffer.foot_ctrl]);
            if (config_buffer.foot_ctrl) {
                printf("18) Value: %d\n", config_buffer.fc_default);
            }
            printf("19) Channel Volume:        %s\n", mapping_names[config_buffer.ch_volume]);
            if (config_buffer.ch_volume) {
                printf("20) Value: %d\n", config_buffer.chv_default);
            }
            printf("21) Expression controller: %s\n", mapping_names[config_buffer.exp_ctrl]);
            if (config_buffer.exp_ctrl) {
                printf("22) Value: %d\n", config_buffer.ec_default);
            }
            printf("23) Back\n");
            printf("Enter choice: ");
            break;
        case CALIBRATION_MENU:
            printf(CLEAR);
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
            printf(CLEAR);
            printf("Save Config Menu\n");
            printf("----------------\n");
            printf("1) Save\n");
            printf("2) Discard changes\n");
            printf("3) Reset\n");
            printf("4) Cancel\n");
            printf("Enter choice: ");
            break;
        case LOGGING_MENU:
            printf(CLEAR);
            printf("Logging Menu\n");
            printf("------------\n");
            printf("1) MIDI monitor\n");
            printf("2) Print config\n");
            printf("3) Back\n");
            printf("Enter choice: ");
            break;
        case MIDI_INPUT_MENU:
            printf(CLEAR);
            printf("MIDI input mode\n");
            printf("---------------\n");
            printf("valve keys 1-3: 4,5,6\n");
            printf("trill keys 1-3: 7,8,9\n");
            printf("4th interval key: 1\n");
            printf("Open key: 0\n");
            break;
        case SAVE_VALUE_MENU:
            printf("Confirm save value\n");
            printf("1) Confirm and save to config [default for any (or no) input]\n");
            printf("2) Confirm and continue editing\n");
            printf("3) Cancel\n");
            printf("4) Back\n");
            printf("Enter choice: ");
            break;
        case CONNECTION_ENTRY:
            printf("\rConnection selected\n");
            printf("Enter new value (0 = usb, 1 = bluetooth): ");
            break;
        case DEGLITCH_TIME_ENTRY:
            printf("\rDeglitch time selected\n");
            printf("Enter new value: ");
            break;
        case BUTTON_CLICK_TIME_ENTRY:
            printf("\rButton-click time selected\n");
            printf("Enter new value: ");
            break;
        case GROUP_ENTRY:
            printf("\rGroup selected\n");
            printf("Enter new group (0-255): ");
            break;
        case CHANNEL_ENTRY:
            printf("\rChannel selected\n");
            printf("Enter new channel (0-15): ");
            break;
        case PROGRAM_ENTRY:
            printf("\rProgram selected\n");
            printf("Enter new program (0-255): ");
            break;
        case BANK_ENTRY:
            printf("\rBank selected\n");
            printf("Enter new bank (0-255): ");
            break;
        case MONO_POLY_MODE_ENTRY:
            printf("\rMono/Poly selected\n");
            printf("Enter new mode (0 = mono or 1 = poly): ");
            break;
        case BREATH_CTRL_ENTRY:
            printf("\rBreath controller mapping selected\n");
            printf("-------------\n");
            printf("No mapping        = 0\n");
            printf("Constant          = 1\n");
            printf("Breath controller = 2\n");
            printf("Bite controller   = 3\n");
            printf("Extra controller  = 4\n");
            printf("-------------\n");
            printf("Enter new mapping: ");
            break;
        case BC_DEFAULT_ENTRY:
            printf("\rBreath controller const. val. selected\n");
            printf("Enter new value: ");
            break;
        case VELOCITY_ENTRY:
            printf("\rVelocity mapping selected\n");
            printf("-------------\n");
            printf("No mapping        = 0\n");
            printf("Constant          = 1\n");
            printf("Breath controller = 2\n");
            printf("Bite controller   = 3\n");
            printf("Extra controller  = 4\n");
            printf("-------------\n");
            printf("Enter new mapping: ");
            break;
        case VEL_DEFAULT_ENTRY:
            printf("\rVelocity const. val. selected\n");
            printf("Enter new value: ");
            break;
        case PRESSURE_ENTRY:
            printf("\rPressure mapping selected\n");
            printf("-------------\n");
            printf("No mapping        = 0\n");
            printf("Constant          = 1\n");
            printf("Breath controller = 2\n");
            printf("Bite controller   = 3\n");
            printf("Extra controller  = 4\n");
            printf("-------------\n");
            printf("Enter new mapping: ");
            break;
        case PRES_DEFAULT_ENTRY:
            printf("\rPressure const. val. selected\n");
            printf("Enter new value: ");
            break;
        case PORTAMENTO_ENTRY:
            printf("\rPortamento mapping selected\n");
            printf("-------------\n");
            printf("No mapping        = 0\n");
            printf("Constant          = 1\n");
            printf("Breath controller = 2\n");
            printf("Bite controller   = 3\n");
            printf("Extra controller  = 4\n");
            printf("-------------\n");
            printf("Enter new mapping: ");
            break;
        case PORT_ON_TH_ENTRY:
            printf("\rPortamento on thresh. selected\n");
            printf("Enter new value: ");
            break;
        case PORT_OFF_TH_ENTRY:
            printf("\rPortamento off thresh. selected\n");
            printf("Enter new value: ");
            break;
        case PORT_DEFAULT_ENTRY:
            printf("\rPortamento const. val. selected\n");
            printf("Enter new value: ");
            break;
        case SUSTAIN_ENTRY:
            printf("\rSustain mapping selected\n");
            printf("-------------\n");
            printf("No mapping        = 0\n");
            printf("Constant          = 1\n");
            printf("Breath controller = 2\n");
            printf("Bite controller   = 3\n");
            printf("Extra controller  = 4\n");
            printf("-------------\n");
            printf("Enter new mapping: ");
            break;
        case SUS_TH_ENTRY:
            printf("\rSustain threshold selected\n");
            printf("Enter new threshold: ");
            break;
        case MOD_WHEEL_ENTRY:
            printf("\rModulation wheel mapping selected\n");
            printf("-------------\n");
            printf("No mapping        = 0\n");
            printf("Constant          = 1\n");
            printf("Breath controller = 2\n");
            printf("Bite controller   = 3\n");
            printf("Extra controller  = 4\n");
            printf("-------------\n");
            printf("Enter new mapping: ");
            break;
        case MW_DEFAULT_ENTRY:
            printf("\rMod wheel const. val. selected\n");
            printf("Enter new value: ");
            break;
        case FILTER_ENTRY:
            printf("\rFilter mapping selected\n");
            printf("-------------\n");
            printf("No mapping        = 0\n");
            printf("Constant          = 1\n");
            printf("Breath controller = 2\n");
            printf("Bite controller   = 3\n");
            printf("Extra controller  = 4\n");
            printf("-------------\n");
            printf("Enter new mapping: ");
            break;
        case FLTR_DEFAULT_ENTRY:
            printf("\rFilter const. val. selected\n");
            printf("Enter new value: ");
            break;
        case FOOT_CTRL_ENTRY:
            printf("\rFoot controller mapping selected\n");
            printf("-------------\n");
            printf("No mapping        = 0\n");
            printf("Constant          = 1\n");
            printf("Breath controller = 2\n");
            printf("Bite controller   = 3\n");
            printf("Extra controller  = 4\n");
            printf("-------------\n");
            printf("Enter new mapping: ");
            break;
        case FC_DEFAULT_ENTRY:
            printf("\rFoot controller const. val. selected\n");
            printf("Enter new value: ");
            break;
        case CH_VOLUME_ENTRY:
            printf("\rChannel volume mapping selected\n");
            printf("-------------\n");
            printf("No mapping        = 0\n");
            printf("Constant          = 1\n");
            printf("Breath controller = 2\n");
            printf("Bite controller   = 3\n");
            printf("Extra controller  = 4\n");
            printf("-------------\n");
            printf("Enter new mapping: ");
            break;
        case CHV_DEFAULT_ENTRY:
            printf("\rChannel volume const. val. selected\n");
            printf("Enter new value: ");
            break;
        case EXP_CTRL_ENTRY:
            printf("\rExpression controller mapping selected\n");
            printf("-------------\n");
            printf("No mapping        = 0\n");
            printf("Constant          = 1\n");
            printf("Breath controller = 2\n");
            printf("Bite controller   = 3\n");
            printf("Extra controller  = 4\n");
            printf("-------------\n");
            printf("Enter new mapping: ");
            break;
        case EC_DEFAULT_ENTRY:
            printf("\rExpression controller const. val. selected\n");
            printf("Enter new value: ");
            break;
        case NOTE_ON_TH_ENTRY:
            printf("\rNote on threshold selected\n");
            printf("Enter new threshold value: ");
            break;
        case NOTE_OFF_TH_ENTRY:
            printf("\rNote off threshold selected\n");
            printf("Enter new threshold value: ");
            break;
        case BREATH_CURVE_ENTRY:
            printf(CLEAR);
            printf("Edit breath curve\n");
            printf("Point:  0   1   2   3   4\n");
            printf("in:     ");
            for (int i=0; i<CAL_CURVE_SIZE; i++) {
            printf("%.02f ", config_buffer.breath_curve_in[i]);
            }
            printf("\n");
            printf("out:    ");
            for (int i=0; i<CAL_CURVE_SIZE; i++) {
                printf("0x%08X ", config_buffer.breath_curve_out[i]);
            }
            printf("\n");
            printf("Select point (-1 to exit): ");
            break;
        case BITE_CURVE_ENTRY:
            printf(CLEAR);
            printf("Edit bite curve\n");
            printf("Point:  0   1   2   3   4\n");
            printf("in:     ");
            for (int i=0; i<CAL_CURVE_SIZE; i++) {
            printf("%.02f ", config_buffer.bite_curve_in[i]);
            }
            printf("\n");
            printf("out:    ");
            for (int i=0; i<CAL_CURVE_SIZE; i++) {
                printf("0x%08X ", config_buffer.bite_curve_out[i]);
            }
            printf("\n");
            printf("Select point (-1 to exit): ");
            break;
        case EXTRA_CTRL_CURVE_ENTRY:
            printf(CLEAR);
            printf("Edit extra controller curve\n");
            printf("Point:  0   1   2   3   4\n");
            printf("in:     ");
            for (int i=0; i<CAL_CURVE_SIZE; i++) {
            printf("0x%06X ", config_buffer.extra_ctrl_curve_in[i]);
            }
            printf("\n");
            printf("out:    ");
            for (int i=0; i<CAL_CURVE_SIZE; i++) {
                printf("0x%08X ", config_buffer.extra_ctrl_curve_out[i]);
            }
            printf("\n");
            printf("Select point (-1 to exit): ");
            break;
        default:
            int base = is_curve_entry(current_menu);
            if (base!=0) {
                int point = (current_menu - (base + 1)) / 2;
                printf("point %d selected\n",point);
                printf("Enter x and y value (ex: 1.0 0x1000): ");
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
    // shift serial state buffers
    serial_state = serial_state << 2;
    serial_state |= (rts << 1) + dtr;
    switch (serial_state&0xF)
    {
        //fully connected
        case 0b1111:
        case 0b0111:
            serial_connected = true;
            serial_startup_delay = true;
            update_display = true;
            // led_blink_double(100);
            sleep_us(250); // small delay here helps with serial monitor missing first menu print
            break;
        // all other states
        default:
            serial_connected = false;
            serial_startup_delay = false;
            update_display = false;
            // led_blink_triple(100);
            break;
    }
}

void menu_process(void) {
    if (!menu_isempty()) {
        if (USB_INTERFACE) {
            // menu state latch
            if (serial_startup_delay) {
                sleep_ms(1); // rest of serial startup connection delay
                serial_startup_delay=false;
            }
            if (tud_cdc_connected()) {
                static char usb_buffer[USB_BUFFER_SIZE];
                int err_log;
                int current_menu = get_menu_id();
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
                if (update_display && serial_connected) {
                    print_menu_usb_interface();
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
    else {
        printf("Menu stack underflow\n");
    }
}