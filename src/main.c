#include <efi.h>
#include <efilib.h>

#include "gfx.h"
#include "menu.h"
#include "boot.h"

#ifndef GNUCHAN_GRUB_VERSION
#define GNUCHAN_GRUB_VERSION "dev"
#endif

static void wait_for_key(EFI_SYSTEM_TABLE *st, EFI_INPUT_KEY *key) {
    UINTN idx = 0;
    uefi_call_wrapper(st->BootServices->WaitForEvent, 3, 1, &st->ConIn->WaitForKey, &idx);
    uefi_call_wrapper(st->ConIn->ReadKeyStroke, 2, st->ConIn, key);
}

EFI_STATUS efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable) {
    InitializeLib(ImageHandle, SystemTable);

    /* Disable UEFI watchdog to prevent reboot while in menu */
    uefi_call_wrapper(SystemTable->BootServices->SetWatchdogTimer, 4, 0, 0, 0, NULL);
    /* Reset console input */
    if (SystemTable->ConIn) {
        uefi_call_wrapper(SystemTable->ConIn->Reset, 2, SystemTable->ConIn, 0);
    }

    Gfx gfx;
    EFI_STATUS status = gfx_init(&gfx, SystemTable);
    if (EFI_ERROR(status)) {
        Print(L"GnuChanGrub: GOP init failed: %r\r\n", status);
        Print(L"Press any key to return to firmware/bootloader...\r\n");
        EFI_INPUT_KEY key;
        wait_for_key(SystemTable, &key);
        return status;
    }

    Menu menu;
    menu_init(&menu);

    for (;;) {
        menu_draw(&gfx, &menu);
        /* debug color bars: if these show wrong, pixel format is broken */
        gfx_fill_rect(&gfx, 10, 10, 30, 20, 0x00FF0000);
        gfx_fill_rect(&gfx, 45, 10, 30, 20, 0x0000FF00);
        gfx_fill_rect(&gfx, 80, 10, 30, 20, 0x000000FF);
        const char *fmt = "BGRX";
        if (gfx.pixel_format == PixelRedGreenBlueReserved8BitPerColor) fmt = "RGBX";
        else if (gfx.pixel_format == PixelBitMask) fmt = "MASK";
        char res[32];
        /* format: WxH */
        int ri = 0;
        uint32_t vals[2] = {gfx.width, gfx.height};
        for (int vi = 0; vi < 2; vi++) {
            char tmp[11]; int ti = 0; uint32_t v = vals[vi];
            if (v == 0) tmp[ti++] = '0';
            else { char rev[11]; int rj=0; while(v>0){rev[rj++]='0'+(v%10);v/=10;} while(rj>0) tmp[ti++]=rev[--rj]; }
            for (int k=0;k<ti && ri<30;k++) res[ri++]=tmp[k];
            if (vi==0 && ri<30) res[ri++]='x';
        }
        res[ri]=0;
        gfx_text(&gfx, 20, (int32_t)gfx.height - 64, res, 0x009AA7B3, GFX_NO_BG, 1);
        gfx_text(&gfx, 20, (int32_t)gfx.height - 44, fmt, 0x009AA7B3, GFX_NO_BG, 1);
        gfx_text(&gfx, 20, (int32_t)gfx.height - 24, "v" GNUCHAN_GRUB_VERSION,
                 0x009AA7B3, GFX_NO_BG, 1);

        EFI_INPUT_KEY key;
        wait_for_key(SystemTable, &key);

        if (key.ScanCode == 0x01) { /* Up */
            menu_up(&menu);
        } else if (key.ScanCode == 0x02) { /* Down */
            menu_down(&menu);
        } else if (key.ScanCode == 0x17) { /* Esc */
            gfx_clear(&gfx, 0x00000000);
            gfx_text(&gfx, 40, 40, "GnuChanGrub halted. Power off or reboot.", 0x00E6EDF3, GFX_NO_BG, 2);
            /* halt: wait forever */
            for (;;) { wait_for_key(SystemTable, &key); }
        } else if (key.UnicodeChar == CHAR_CARRIAGE_RETURN || key.UnicodeChar == '\n') {
            const BootEntry *e = menu_selected(&menu);
            if (e) boot_entry(ImageHandle, SystemTable, &gfx, e);
        } else if (key.UnicodeChar == 'f' || key.UnicodeChar == 'F') {
            BootEntry fw;
            for (int i = 0; i < MENU_LABEL_MAX; i++) fw.label[i] = 0;
            for (int i = 0; i < MENU_PATH_MAX; i++) { fw.kernel_path[i]=0; fw.initrd_path[i]=0; fw.cmdline[i]=0; }
            const char *lbl = "UEFI Firmware Setup";
            for (int i = 0; lbl[i] && i < MENU_LABEL_MAX - 1; i++) fw.label[i] = lbl[i];
            boot_entry(ImageHandle, SystemTable, &gfx, &fw);
        } else if (key.UnicodeChar == '+' || key.UnicodeChar == '=') {
            /* Failsafe: auto-select Plymouth boot entry */
            for (int i = 0; i < menu.count; i++) {
                const char *a = menu.entries[i].label;
                const char *b = "GnuChanOS (failsafe -> Plymouth)";
                int eq = 1;
                while (*a && *b) { if (*a != *b) { eq = 0; break; } a++; b++; }
                if (eq && *a == 0 && *b == 0) { menu.selected = i; break; }
            }
            const BootEntry *e = menu_selected(&menu);
            if (e) boot_entry(ImageHandle, SystemTable, &gfx, e);
        }
    }

    return EFI_SUCCESS;
}
