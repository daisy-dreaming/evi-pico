#ifndef MENU_H
#define MENU_H

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "tusb.h"
#include "pico_lfs.h"
#include "config.h"
#include "usb_midi2.h"
#include "inputs.h"
#include "outputs.h"


void init_menu(void);
void deinit_menu(void);
bool menu_isempty(void);
bool menu_isfull(void);
void menu_process(void);

#endif // MENU_H