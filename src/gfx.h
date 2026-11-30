#ifndef GNUCHAN_GRUB_GFX_H
#define GNUCHAN_GRUB_GFX_H

#include <efi.h>
#include <efilib.h>
#include <stdint.h>

/* Simple GOP framebuffer graphics. No libc, no X11. */

#define GFX_NO_BG 0x80000000u /* sentinel: transparent background in gfx_char/gfx_text */

typedef struct {
    uint32_t *fb;
    uint32_t width;
    uint32_t height;
    uint32_t stride; /* pixels per scanline */
    uint32_t pixel_format; /* EFI_GRAPHICS_PIXEL_FORMAT */
    uint32_t r_mask, g_mask, b_mask;
    uint8_t r_shift, g_shift, b_shift;
} Gfx;

EFI_STATUS gfx_init(Gfx *g, EFI_SYSTEM_TABLE *st);
uint32_t gfx_color(Gfx *g, uint32_t rgb); /* rgb as 0x00RRGGBB -> native framebuffer pixel */
void gfx_clear(Gfx *g, uint32_t color);
void gfx_fill_rect(Gfx *g, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
void gfx_rect(Gfx *g, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
void gfx_char(Gfx *g, int32_t x, int32_t y, char c, uint32_t fg, uint32_t bg, int scale);
void gfx_text(Gfx *g, int32_t x, int32_t y, const char *s, uint32_t fg, uint32_t bg, int scale);
int gfx_text_width(const char *s, int scale);

#endif
