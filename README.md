# GnuChanGrub

GnuChanGrub, GnuChanOS için sıfırdan yazılan, Debian altyapısından bağımsız hedeflenen bir UEFI boot menüsüdür.

## Durum

Bu repo başlangıç iskeletidir. **X11 kullanmaz**; UEFI firmware üzerinde çalışır ve GOP (Graphics Output Protocol) framebuffer'a kendi arayüzünü çizer.

## Hedef boot akışı

`GnuChanGrub -> GnuChanPlymouth -> GnuChanDM -> GnuChanWM`

## Neden X11 değil?

GRUB/bootloader aşaması kernel ve userspace başlamadan önce çalışır. X11/Wayland, display server, libc ve normal Linux servisleri yoktur. Grafik çıktı UEFI GOP framebuffer üzerinden yapılır.

## Tasarım ilkeleri

- **Debian-bağımsız**: Boot menüsü UEFI uygulamasıdır; Debian paket yöneticisine bağlı değildir.
- **Basit C**: gnu-efi ile freestanding UEFI x86_64 uygulaması.
- **Şeffaf yapı**: Çizim, input, menü ve boot mantığı ayrı modüller.
- **İleride genişletilebilir**: kernel/initrd yükleme, config, imza doğrulama, çoklu OS girişi.

## Dizin yapısı

```text
GnuChanGrub/
  assets/           # font/bitmap varlıkları (ileride)
  docs/             # tasarım notları
  src/
    main.c          # UEFI efi_main, ana döngü
    gfx.h/.c        # GOP framebuffer çizim primitifi
    font8x16.h      # gömülü 8x16 bitmap font
    menu.h/.c       # boot menüsü modeli/UI
    boot.h/.c       # boot stub / EFI yükleme arayüzü
  makefile.py       # gnu-efi ile build
  version.txt
```

## Bağımlılıklar

`makefile.py` gerekli bağımlılıkları (gnu-efi, gcc, binutils; qemu için ovmf, qemu-system-x86) otomatik kurar. Elle `apt` çalıştırman gerekmez.

## Build

```bash
python3 makefile.py build
```

Çıktı: `build/GnuChanGrub.efi`

## Test (QEMU/OVMF)

UEFI firmware ile test edilmelidir (BIOS değil). Örnek:

```bash
python3 makefile.py qemu
```

Bu hedef `OVMF` ve gerekli araçları varsayar; sistemde yoksa kurulum gerekir.

## Mevcut sınırlamalar

- Kernel/initrd yükleme henüz tam implemente değil (boot stub).
- Menü girdileri şimdilik statik örnek.
- Kalıcı config/ESP install akışı henüz eklenmedi.
- Secure Boot/imza akışı yok.

## Lisans

GPL3 (proje standardı ile uyumlu olacak şekilde netleştirilecek).
