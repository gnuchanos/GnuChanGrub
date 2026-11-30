#include "boot.h"

static int str_eq(const char *a, const char *b) {
    while (*a && *b) { if (*a != *b) return 0; a++; b++; }
    return *a == 0 && *b == 0;
}

static void wait_key(EFI_SYSTEM_TABLE *st) {
    UINTN idx = 0;
    uefi_call_wrapper(st->BootServices->WaitForEvent, 3, 1, &st->ConIn->WaitForKey, &idx);
    EFI_INPUT_KEY key;
    uefi_call_wrapper(st->ConIn->ReadKeyStroke, 2, st->ConIn, &key);
}

EFI_STATUS boot_entry(EFI_HANDLE image, EFI_SYSTEM_TABLE *st, Gfx *g, const BootEntry *entry) {
    (void)image;
    if (!entry) return EFI_INVALID_PARAMETER;

    if (str_eq(entry->label, "UEFI Firmware Setup")) {
        /* Best-effort: proper implementation should set OsIndications EFI_OS_INDICATIONS_BOOT_TO_FW_UI. */
        gfx_fill_rect(g, 60, (int32_t)g->height - 80, (int32_t)g->width - 120, 40, 0x001C2632);
        gfx_text(g, 80, (int32_t)g->height - 70, "Firmware setup: OsIndications not implemented yet. Press any key.",
                 0x00FFCC66, GFX_NO_BG, 1);
        wait_key(st);
        return EFI_NOT_READY;
    }
    if (str_eq(entry->label, "Reboot")) {
        uefi_call_wrapper(st->RuntimeServices->ResetSystem, 4, EfiResetCold, EFI_SUCCESS, 0, NULL);
        return EFI_SUCCESS;
    }
    if (str_eq(entry->label, "Shutdown")) {
        uefi_call_wrapper(st->RuntimeServices->ResetSystem, 4, EfiResetShutdown, EFI_SUCCESS, 0, NULL);
        return EFI_SUCCESS;
    }

    gfx_clear(g, 0x00101820);
    gfx_text(g, 60, 60, "Boot selected:", 0x004CC2FF, GFX_NO_BG, 2);
    gfx_text(g, 60, 110, entry->label, 0x00E6EDF3, GFX_NO_BG, 2);
    gfx_text(g, 60, 160, "Kernel:", 0x009AA7B3, GFX_NO_BG, 1);
    gfx_text(g, 140, 160, entry->kernel_path, 0x00E6EDF3, GFX_NO_BG, 1);
    gfx_text(g, 60, 186, "Initrd:", 0x009AA7B3, GFX_NO_BG, 1);
    gfx_text(g, 140, 186, entry->initrd_path, 0x00E6EDF3, GFX_NO_BG, 1);
    gfx_text(g, 60, 212, "Cmd:", 0x009AA7B3, GFX_NO_BG, 1);
    gfx_text(g, 140, 212, entry->cmdline, 0x00E6EDF3, GFX_NO_BG, 1);
    gfx_text(g, 60, 260, "Kernel loading is not implemented yet. Press any key to return.",
             0x00FFCC66, GFX_NO_BG, 1);

    wait_key(st);
    return EFI_NOT_READY;
}
