#include "gfx.h"
#include "font8x16.h"

static uint8_t mask_shift(uint32_t mask) {
    if (mask == 0) return 0;
    uint8_t s = 0;
    while ((mask & 1u) == 0) { mask >>= 1; s++; }
    return s;
}

static uint8_t mask_size(uint32_t mask) {
    mask >>= mask_shift(mask);
    uint8_t n = 0;
    while (mask & 1u) { mask >>= 1; n++; }
    return n;
}

static uint32_t scale_to_mask(uint32_t val8, uint32_t mask) {
    if (mask == 0) return 0;
    uint8_t shift = mask_shift(mask);
    uint8_t size = mask_size(mask);
    if (size == 0) return 0;
    /* scale 8-bit value to mask size */
    uint32_t max = (1u << size) - 1u;
    uint32_t v = (val8 * max + 127u) / 255u;
    return (v << shift) & mask;
}

EFI_STATUS gfx_init(Gfx *g, EFI_SYSTEM_TABLE *st) {
    EFI_GUID gop_guid = EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID;
    EFI_GRAPHICS_OUTPUT_PROTOCOL *gop = NULL;
    EFI_STATUS status = uefi_call_wrapper(st->BootServices->LocateProtocol, 3,
                                          &gop_guid, NULL, (void **)&gop);
    if (EFI_ERROR(status) || !gop) {
        return status ? status : EFI_UNSUPPORTED;
    }
    if (!gop->Mode || !gop->Mode->Info) return EFI_UNSUPPORTED;
    if (gop->Mode->Info->PixelFormat == PixelBltOnly) return EFI_UNSUPPORTED;

    g->fb = (uint32_t *)(uintptr_t)gop->Mode->FrameBufferBase;
    g->width = gop->Mode->Info->HorizontalResolution;
    g->height = gop->Mode->Info->VerticalResolution;
    g->stride = gop->Mode->Info->PixelsPerScanLine;
    g->pixel_format = (uint32_t)gop->Mode->Info->PixelFormat;
    g->r_mask = 0; g->g_mask = 0; g->b_mask = 0;
    g->r_shift = 0; g->g_shift = 0; g->b_shift = 0;

    if (g->pixel_format == PixelBitMask) {
        g->r_mask = gop->Mode->Info->PixelInformation.RedMask;
        g->g_mask = gop->Mode->Info->PixelInformation.GreenMask;
        g->b_mask = gop->Mode->Info->PixelInformation.BlueMask;
        g->r_shift = mask_shift(g->r_mask);
        g->g_shift = mask_shift(g->g_mask);
        g->b_shift = mask_shift(g->b_mask);
    }

    if (!g->fb || g->width == 0 || g->height == 0 || g->stride == 0) return EFI_UNSUPPORTED;
    return EFI_SUCCESS;
}

uint32_t gfx_color(Gfx *g, uint32_t rgb) {
    if (rgb == GFX_NO_BG) return rgb;
    rgb &= 0x00FFFFFFu;
    uint32_t r = (rgb >> 16) & 0xFFu;
    uint32_t grn = (rgb >> 8) & 0xFFu;
    uint32_t b = rgb & 0xFFu;

    if (g->pixel_format == PixelRedGreenBlueReserved8BitPerColor) {
        /* memory: R,G,B,X -> LE uint32 0xXXBBGGRR */
        return r | (grn << 8) | (b << 16);
    }
    if (g->pixel_format == PixelBlueGreenRedReserved8BitPerColor) {
        /* memory: B,G,R,X -> LE uint32 0xXXRRGGBB */
        return rgb;
    }
    if (g->pixel_format == PixelBitMask) {
        return scale_to_mask(r, g->r_mask) | scale_to_mask(grn, g->g_mask) | scale_to_mask(b, g->b_mask);
    }
    return rgb;
}

void gfx_clear(Gfx *g, uint32_t color) {
    uint32_t native = gfx_color(g, color);
    for (uint32_t y = 0; y < g->height; y++) {
        uint32_t *row = g->fb + (uint64_t)y * g->stride;
        for (uint32_t x = 0; x < g->width; x++) row[x] = native;
    }
}

void gfx_fill_rect(Gfx *g, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color) {
    if (w <= 0 || h <= 0) return;
    int32_t x0 = x < 0 ? 0 : x;
    int32_t y0 = y < 0 ? 0 : y;
    int32_t x1 = x + w; if (x1 > (int32_t)g->width) x1 = (int32_t)g->width;
    int32_t y1 = y + h; if (y1 > (int32_t)g->height) y1 = (int32_t)g->height;
    uint32_t native = gfx_color(g, color);
    for (int32_t yy = y0; yy < y1; yy++) {
        uint32_t *row = g->fb + (uint64_t)yy * g->stride;
        for (int32_t xx = x0; xx < x1; xx++) row[xx] = native;
    }
}

void gfx_rect(Gfx *g, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color) {
    gfx_fill_rect(g, x, y, w, 1, color);
    gfx_fill_rect(g, x, y + h - 1, w, 1, color);
    gfx_fill_rect(g, x, y, 1, h, color);
    gfx_fill_rect(g, x + w - 1, y, 1, h, color);
}

void gfx_char(Gfx *g, int32_t x, int32_t y, char c, uint32_t fg, uint32_t bg, int scale) {
    if (scale < 1) scale = 1;
    unsigned char uc = (unsigned char)c;
    if (uc < 32 || uc > 126) uc = '?';
    const uint8_t *glyph = g_font8x16[uc - 32];
    int transparent_bg = (bg == GFX_NO_BG);
    uint32_t fg_native = gfx_color(g, fg);
    uint32_t bg_native = transparent_bg ? 0 : gfx_color(g, bg);
    for (int row = 0; row < 16; row++) {
        uint8_t bits = glyph[row];
        for (int col = 0; col < 8; col++) {
            int set = (bits & (1u << (7 - col))) != 0;
            if (!set && transparent_bg) continue;
            uint32_t native = set ? fg_native : bg_native;
            /* draw scaled pixel directly for performance/simplicity */
            int32_t px = x + col * scale;
            int32_t py = y + row * scale;
            for (int dy = 0; dy < scale; dy++) {
                int32_t yy = py + dy;
                if (yy < 0 || yy >= (int32_t)g->height) continue;
                uint32_t *dst = g->fb + (uint64_t)yy * g->stride;
                for (int dx = 0; dx < scale; dx++) {
                    int32_t xx = px + dx;
                    if (xx < 0 || xx >= (int32_t)g->width) continue;
                    dst[xx] = native;
                }
            }
        }
    }
}

int gfx_text_width(const char *s, int scale) {
    int n = 0;
    if (!s) return 0;
    while (s[n]) n++;
    if (scale < 1) scale = 1;
    return n * 8 * scale;
}

void gfx_text(Gfx *g, int32_t x, int32_t y, const char *s, uint32_t fg, uint32_t bg, int scale) {
    if (!s) return;
    if (scale < 1) scale = 1;
    int32_t cx = x;
    for (const char *p = s; *p; p++) {
        if (*p == '\n') { y += 16 * scale; cx = x; continue; }
        gfx_char(g, cx, y, *p, fg, bg, scale);
        cx += 8 * scale;
    }
}
