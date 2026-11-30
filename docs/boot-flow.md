# GnuChanGrub Boot Flow

Hedef akış:

1. **GnuChanGrub** (UEFI app, GOP framebuffer) - kernel/initrd seçimi ve yükleme
2. **GnuChanPlymouth** - boot splash / erken userspace görseli
3. **GnuChanDM** - display manager
4. **GnuChanWM** - window manager

## Katman sorumlulukları

- **GnuChanGrub**: Firmware sonrası ilk grafik menü. UEFI GOP kullanır; X11 yok; Debian bağımlılığı yok.
- **Plymouth**: Linux kernel boot sırasında userspace splash.
- **DM/WM**: Normal kullanıcı oturumu.

## Debian bağımsızlığı

- GnuChanGrub bir UEFI `.efi` binary'sidir; distro paket yöneticisine bağlı değildir.
- Config ESP üzerinde saklanabilir (`\EFI\GnuChanOS\grub.cfg` benzeri değil, GnuChanGrub kendi formatını kullanabilir).
- Kernel yükleme yolu UEFI LoadImage/StartImage veya Linux EFI stub/boot protokolü üzerinden tasarlanmalıdır.
