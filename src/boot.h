#ifndef GNUCHAN_GRUB_BOOT_H
#define GNUCHAN_GRUB_BOOT_H

#include <efi.h>
#include <efilib.h>
#include "menu.h"
#include "gfx.h"

/*
 * Boot stub. Future: load kernel+initrd from ESP/filesystem, set cmdline,
 * exit boot services, jump to kernel. For now, it reports intent.
 */
EFI_STATUS boot_entry(EFI_HANDLE image, EFI_SYSTEM_TABLE *st, Gfx *g, const BootEntry *entry);

#endif
