#ifndef GNUCHAN_GRUB_MENU_H
#define GNUCHAN_GRUB_MENU_H

#include "gfx.h"

#define MENU_MAX_ENTRIES 8
#define MENU_LABEL_MAX   96
#define MENU_PATH_MAX    256

typedef struct {
    char label[MENU_LABEL_MAX];
    char kernel_path[MENU_PATH_MAX];
    char initrd_path[MENU_PATH_MAX];
    char cmdline[MENU_PATH_MAX];
} BootEntry;

typedef struct {
    BootEntry entries[MENU_MAX_ENTRIES];
    int count;
    int selected;
} Menu;

void menu_init(Menu *m);
void menu_draw(Gfx *g, Menu *m);
void menu_up(Menu *m);
void menu_down(Menu *m);
const BootEntry *menu_selected(const Menu *m);

#endif
