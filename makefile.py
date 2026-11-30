#!/usr/bin/env python3
from __future__ import annotations

import os
import shutil
import subprocess
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parent
BUILD = ROOT / "build"
SRC = ROOT / "src"
VERSION = (ROOT / "version.txt").read_text(encoding="utf-8").strip()

ARCH = os.environ.get("ARCH", "x86_64")


def _first_existing(*paths: str) -> Path:
    for p in paths:
        if not p:
            continue
        pp = Path(p)
        if pp.exists():
            return pp
    for p in paths:
        if p:
            return Path(p)
    return Path(".")


EFI_INC = Path(os.environ.get("EFI_INC", "/usr/include/efi"))
EFI_INC_ARCH = Path(os.environ.get("EFI_INC_ARCH", f"/usr/include/efi/{ARCH}"))
EFI_LIB = _first_existing(
    os.environ.get("EFI_LIB", ""),
    "/usr/lib/gnuefi",
    "/usr/lib/gnuefi/x86_64",
    "/usr/lib/x86_64-linux-gnu",
    "/usr/lib64",
    "/usr/lib",
)
EFI_CRT = _first_existing(
    os.environ.get("EFI_CRT", ""),
    f"/usr/lib/crt0-efi-{ARCH}.o",
    f"/usr/lib/gnuefi/crt0-efi-{ARCH}.o",
    f"/usr/lib/gnuefi/{ARCH}/crt0-efi-{ARCH}.o",
    f"/usr/lib/x86_64-linux-gnu/crt0-efi-{ARCH}.o",
)
EFI_LDS = _first_existing(
    os.environ.get("EFI_LDS", ""),
    f"/usr/lib/elf_{ARCH}_efi.lds",
    f"/usr/lib/gnuefi/elf_{ARCH}_efi.lds",
    f"/usr/lib/gnuefi/{ARCH}/elf_{ARCH}_efi.lds",
    f"/usr/lib/x86_64-linux-gnu/elf_{ARCH}_efi.lds",
)

CC = os.environ.get("CC", "gcc")
LD = os.environ.get("LD", "ld")
OBJCOPY = os.environ.get("OBJCOPY", "objcopy")

TARGET = BUILD / "GnuChanGrub.efi"
SO = BUILD / "GnuChanGrub.so"

ELEVATED_VARIABLE = "GNUCHANGRUB_ELEVATED"


def run(cmd: list[str], **kwargs) -> None:
    print("+", " ".join(cmd))
    subprocess.run(cmd, check=True, **kwargs)


def run_capture(cmd: list[str], **kwargs) -> subprocess.CompletedProcess:
    return subprocess.run(cmd, check=False, capture_output=True, text=True, **kwargs)


def step(message: str) -> None:
    print(f"==> {message}", flush=True)


def detail(message: str) -> None:
    print(f"    {message}", flush=True)


def apt_environment() -> dict:
    return {**os.environ, "DEBIAN_FRONTEND": "noninteractive"}


def is_root() -> bool:
    geteuid = getattr(os, "geteuid", None)
    return bool(geteuid is not None and geteuid() == 0)


def ensure_root() -> None:
    if is_root():
        return
    if os.environ.get(ELEVATED_VARIABLE) == "1":
        raise SystemExit("error: still not root after sudo")
    sudo = shutil.which("sudo")
    if sudo is None:
        raise SystemExit("error: sudo required to install packages or write system paths")
    step("Needs root; re-running through sudo")
    env = dict(os.environ)
    env[ELEVATED_VARIABLE] = "1"
    os.execvpe(sudo, [sudo, sys.executable, str(Path(__file__).resolve()), *sys.argv[1:]], env)


def missing_build_packages() -> list[str]:
    needed: list[str] = []
    if shutil.which("gcc") is None:
        needed.append("gcc")
    if shutil.which(LD) is None or shutil.which(OBJCOPY) is None:
        needed.append("binutils")
    if not (EFI_INC / "efi.h").exists():
        needed.append("gnu-efi")
    # crt0/lds often come with gnu-efi; check common locations
    crt_candidates = [
        EFI_CRT,
        Path(f"/usr/lib/crt0-efi-{ARCH}.o"),
        Path(f"/usr/lib/gnuefi/crt0-efi-{ARCH}.o"),
        Path(f"/usr/lib/gnuefi/{ARCH}/crt0-efi-{ARCH}.o"),
        Path(f"/usr/lib/x86_64-linux-gnu/crt0-efi-{ARCH}.o"),
    ]
    lds_candidates = [
        EFI_LDS,
        Path(f"/usr/lib/elf_{ARCH}_efi.lds"),
        Path(f"/usr/lib/gnuefi/elf_{ARCH}_efi.lds"),
        Path(f"/usr/lib/gnuefi/{ARCH}/elf_{ARCH}_efi.lds"),
        Path(f"/usr/lib/x86_64-linux-gnu/elf_{ARCH}_efi.lds"),
    ]
    if not any(p.exists() for p in crt_candidates) or not any(p.exists() for p in lds_candidates):
        if "gnu-efi" not in needed:
            needed.append("gnu-efi")
    # dedupe preserve order
    seen = set()
    out = []
    for n in needed:
        if n not in seen:
            seen.add(n)
            out.append(n)
    return out


def ensure_build_dependencies() -> None:
    needed = missing_build_packages()
    if not needed:
        return
    if shutil.which("apt-get") is None:
        raise SystemExit("Missing dependencies: " + ", ".join(needed))
    ensure_root()
    step("Installing build dependencies")
    detail("missing: " + ", ".join(needed))
    run(["apt-get", "update", "-o", "Acquire::Retries=3"], env=apt_environment())
    run(["apt-get", "install", "-y", "--no-install-recommends", *needed], env=apt_environment())


def sources() -> list[Path]:
    return sorted(SRC.glob("*.c"))


def build() -> Path:
    ensure_build_dependencies()
    BUILD.mkdir(parents=True, exist_ok=True)

    cflags = [
        f"-I{EFI_INC}", f"-I{EFI_INC_ARCH}", f"-I{EFI_INC}/protocol", f"-I{SRC}",
        f'-DGNUCHAN_GRUB_VERSION="{VERSION}"',
        "-fno-stack-protector", "-fpic", "-fshort-wchar", "-mno-red-zone",
        "-Wall", "-Wextra", "-Wpedantic", "-std=c11", "-O2", "-g",
        "-ffreestanding", "-fno-builtin",
    ]
    if ARCH == "x86_64":
        cflags.append("-maccumulate-outgoing-args")

    objs = []
    for src in sources():
        obj = BUILD / (src.stem + ".o")
        run([CC, *cflags, "-c", str(src), "-o", str(obj)])
        objs.append(obj)

    lib_dirs = []
    for d in [str(EFI_LIB), "/usr/lib/gnuefi", f"/usr/lib/gnuefi/{ARCH}",
              "/usr/lib/x86_64-linux-gnu", "/usr/lib64", "/usr/lib"]:
        if d and Path(d).is_dir() and d not in lib_dirs:
            lib_dirs.append(d)
    ldflags = [
        "-nostdlib", "-znocombreloc", "-shared", "-Bsymbolic",
        "-T", str(EFI_LDS),
    ]
    for d in lib_dirs:
        ldflags += ["-L", d]
    ldflags.append(str(EFI_CRT))
    run([LD, *ldflags, *[str(o) for o in objs], "-o", str(SO), "-lgnuefi", "-lefi"])

    run([
        OBJCOPY,
        "-j", ".text", "-j", ".sdata", "-j", ".data", "-j", ".dynamic",
        "-j", ".dynsym", "-j", ".rel", "-j", ".rela", "-j", ".reloc",
        f"--target=efi-app-{ARCH}", str(SO), str(TARGET),
    ])
    print(f"Built {TARGET}")
    return TARGET


def clean() -> None:
    if BUILD.exists():
        shutil.rmtree(BUILD)
        print(f"Removed {BUILD}")


def install() -> None:
    """Install EFI binary to ESP. Set ESP_DIR.
    Default: /boot/efi/EFI/GnuChanOS/GnuChanGrub.efi
    """
    efi = build()
    esp = Path(os.environ.get("ESP_DIR", "/boot/efi"))
    dest = esp / "EFI" / "GnuChanOS" / "GnuChanGrub.efi"
    if not is_root():
        ensure_root()
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(efi, dest)
    # Also copy to /usr/share/gnuchanos for ISO/build hooks
    share = Path(os.environ.get("DESTDIR", "/")) / "usr/share/gnuchanos"
    share.mkdir(parents=True, exist_ok=True)
    share_dest = share / "GnuChanGrub.efi"
    shutil.copy2(efi, share_dest)
    print(f"Installed {dest}")
    print(f"Installed {share_dest}")
    print("NOTE: You must register this EFI binary with your firmware/boot manager.")


def ensure_qemu_dependencies() -> None:
    needed = []
    if shutil.which("qemu-system-x86_64") is None:
        needed.append("qemu-system-x86")
    ovmf_exists = any(Path(p).exists() for p in [
        "/usr/share/OVMF/OVMF_CODE.fd", "/usr/share/OVMF/OVMF_CODE_4M.fd",
        "/usr/share/edk2/ovmf/OVMF_CODE.fd",
    ])
    if not ovmf_exists:
        needed.append("ovmf")
    if not needed:
        return
    if shutil.which("apt-get") is None:
        raise SystemExit("Missing dependencies: " + ", ".join(needed))
    ensure_root()
    step("Installing QEMU/OVMF dependencies")
    detail("missing: " + ", ".join(needed))
    run(["apt-get", "update", "-o", "Acquire::Retries=3"], env=apt_environment())
    run(["apt-get", "install", "-y", "--no-install-recommends", *needed], env=apt_environment())


def qemu(build_first: bool = True) -> None:
    ensure_qemu_dependencies()
    efi = build() if build_first else TARGET
    if not efi.exists():
        raise SystemExit(f"EFI not found: {efi} (run build first)")
    ovmf_code = _first_existing(
        os.environ.get("OVMF_CODE", ""),
        "/usr/share/OVMF/OVMF_CODE.fd",
        "/usr/share/OVMF/OVMF_CODE_4M.fd",
        "/usr/share/edk2/ovmf/OVMF_CODE.fd",
    )
    ovmf_vars = _first_existing(
        os.environ.get("OVMF_VARS", ""),
        "/usr/share/OVMF/OVMF_VARS.fd",
        "/usr/share/OVMF/OVMF_VARS_4M.fd",
        "/usr/share/edk2/ovmf/OVMF_VARS.fd",
    )
    if not ovmf_code.exists():
        raise SystemExit(f"OVMF_CODE not found: {ovmf_code}")
    esp_dir = BUILD / "esp"
    boot_dir = esp_dir / "EFI" / "BOOT"
    boot_dir.mkdir(parents=True, exist_ok=True)
    shutil.copy2(efi, boot_dir / "BOOTX64.EFI")
    vars_copy = BUILD / "OVMF_VARS.fd"
    if not vars_copy.exists():
        shutil.copy2(ovmf_vars, vars_copy)
    qemu_bin = shutil.which("qemu-system-x86_64")
    if not qemu_bin:
        raise SystemExit("qemu-system-x86_64 not found")
    kvm = Path("/dev/kvm").exists()
    if not kvm:
        print("warning: /dev/kvm not found; QEMU will be slow (software emulation)")
    accel = ["-enable-kvm", "-cpu", "host"] if kvm else []
    run([
        qemu_bin, "-m", "512M",
        *accel,
        "-drive", f"if=pflash,format=raw,readonly=on,file={ovmf_code}",
        "-drive", f"if=pflash,format=raw,file={vars_copy}",
        "-drive", f"format=raw,file=fat:rw:{esp_dir}",
    ])


def usage() -> None:
    print("usage: python3 makefile.py [build|clean|install|qemu|qemu-only]")


def main() -> None:
    cmd = sys.argv[1] if len(sys.argv) > 1 else "build"
    if cmd == "build":
        build()
    elif cmd == "clean":
        clean()
    elif cmd == "install":
        install()
    elif cmd == "qemu":
        qemu(build_first=True)
    elif cmd == "qemu-only":
        qemu(build_first=False)
    else:
        usage()
        raise SystemExit(1)


if __name__ == "__main__":
    main()
