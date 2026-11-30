#include "menu.h"

static void copy_str(char *dst, int max, const char *src) {
    int i = 0;
    if (!dst || max <= 0) return;
    if (!src) { dst[0] = 0; return; }
    while (src[i] && i < max - 1) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

void menu_init(Menu *m) {
    m->count = 0;
    m->selected = 0;
    for (int i = 0; i < MENU_MAX_ENTRIES; i++) {
        m->entries[i].label[0] = 0;
        m->entries[i].kernel_path[0] = 0;
        m->entries[i].initrd_path[0] = 0;
        m->entries[i].cmdline[0] = 0;
    }

    /* Static placeholder entries. Future: read from config on ESP. */
    copy_str(m->entries[0].label, MENU_LABEL_MAX, "GnuChanOS (default)");
    copy_str(m->entries[0].kernel_path, MENU_PATH_MAX, "\\EFI\\GnuChanOS\\vmlinuz");
    copy_str(m->entries[0].initrd_path, MENU_PATH_MAX, "\\EFI\\GnuChanOS\\initrd.img");
    copy_str(m->entries[0].cmdline, MENU_PATH_MAX, "quiet splash");

    copy_str(m->entries[1].label, MENU_LABEL_MAX, "GnuChanOS (recovery)");
    copy_str(m->entries[1].kernel_path, MENU_PATH_MAX, "\\EFI\\GnuChanOS\\vmlinuz");
    copy_str(m->entries[1].initrd_path, MENU_PATH_MAX, "\\EFI\\GnuChanOS\\initrd.img");
    copy_str(m->entries[1].cmdline, MENU_PATH_MAX, "single");

    copy_str(m->entries[2].label, MENU_LABEL_MAX, "GnuChanOS (failsafe -> Plymouth)");
    copy_str(m->entries[2].kernel_path, MENU_PATH_MAX, "\\EFI\\GnuChanOS\\vmlinuz");
    copy_str(m->entries[2].initrd_path, MENU_PATH_MAX, "\\EFI\\GnuChanOS\\initrd.img");
    copy_str(m->entries[2].cmdline, MENU_PATH_MAX, "quiet splash plymouth.enable=1 systemd.unit=graphical.target");

    copy_str(m->entries[3].label, MENU_LABEL_MAX, "UEFI Firmware Setup");
    copy_str(m->entries[4].label, MENU_LABEL_MAX, "Reboot");
    copy_str(m->entries[5].label, MENU_LABEL_MAX, "Shutdown");
    m->count = 6;
}

void menu_up(Menu *m) {
    if (m->count <= 0) return;
    m->selected--;
    if (m->selected < 0) m->selected = m->count - 1;
}

void menu_down(Menu *m) {
    if (m->count <= 0) return;
    m->selected++;
    if (m->selected >= m->count) m->selected = 0;
}

const BootEntry *menu_selected(const Menu *m) {
    if (m->count <= 0) return NULL;
    if (m->selected < 0 || m->selected >= m->count) return NULL;
    return &m->entries[m->selected];
}

void menu_draw(Gfx *g, Menu *m) {
    const uint32_t bg = 0x00101820;
    const uint32_t panel = 0x001C2632;
    const uint32_t border = 0x004CC2FF;
    const uint32_t fg = 0x00E6EDF3;
    const uint32_t dim = 0x009AA7B3;
    const uint32_t sel_bg = 0x00304FFE;
    const uint32_t sel_fg = 0x00FFFFFF;

    gfx_clear(g, bg);

    int32_t pw = 760;
    int32_t ph = 120 + m->count * 44;
    if (pw > (int32_t)g->width - 40) pw = (int32_t)g->width - 40;
    if (ph > (int32_t)g->height - 40) ph = (int32_t)g->height - 40;
    int32_t px = ((int32_t)g->width - pw) / 2;
    int32_t py = ((int32_t)g->height - ph) / 2;

    gfx_fill_rect(g, px, py, pw, ph, panel);
    gfx_rect(g, px, py, pw, ph, border);
    gfx_rect(g, px + 1, py + 1, pw - 2, ph - 2, border);

    const char *title = "GnuChanGrub";
    int scale_title = 2;
    int tw = gfx_text_width(title, scale_title);
    gfx_text(g, px + (pw - tw) / 2, py + 20, title, border, GFX_NO_BG, scale_title);
    gfx_text(g, px + 24, py + 56, "UEFI boot menu - independent from Debian", dim, GFX_NO_BG, 1);

    int32_t item_y = py + 88;
    for (int i = 0; i < m->count; i++) {
        int32_t iy = item_y + i * 44;
        int selected = (i == m->selected);
        if (selected) gfx_fill_rect(g, px + 16, iy - 6, pw - 32, 32, sel_bg);
        gfx_text(g, px + 28, iy, m->entries[i].label, selected ? sel_fg : fg, GFX_NO_BG, 2);
    }

    gfx_text(g, px + 24, py + ph - 28, "Up/Down Enter:boot +:failsafe F:fw Esc:halt",
             dim, GFX_NO_BG, 1);
}
