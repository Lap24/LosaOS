# Losa OS

A from-scratch x86_64 operating system: its own kernel, drivers, graphical desktop, apps, installer and
app store. It boots from an ISO (BIOS) in VMware, VirtualBox, QEMU or on a CD.

```
LosaOS/
  buildiso.bat / buildiso.ps1   build the ISO on Windows (no WSL)
  os/        kernel + everything needed to boot
    boot/      limine.conf (boot menu)
    include/   shared headers (losa.h, drivers.h, ui.h, fs.h, pkg.h, limine.h)
    kernel/    kmain.c (entry), lib.c, heap.c, ramfs.c, pkg.c, linker.ld
    rootfs/    files that appear inside the live system (/etc, /home/losa, ...)
  drivers/   serial, cpu (GDT/IDT/PIC/exceptions), timer (PIT), video (framebuffer),
             input + keyboard + mouse (PS/2), pci, ata (disk, PIO), rtc, power (ACPI off, reboot)
  desktop/   gfx.c (renderer, font, themes, widgets), wm.c (windows), desktop.c (taskbar, start menu, cursor),
             filemanager.c, appstore.c
  apps/      terminal.c, notepad.c, calculator.c, snake.c, sysinfo.c (About + theme picker)
  online/    online.c/.h, servers.conf  -> owner-sealed, see online/README.md
  installer/ installer.c (graphical wizard) + packages.idk (package list)
  tools/     LosaIso.cs (ISO9660/El Torito + tar writer), make-update.ps1 (packs a release update .tar)
  apps/repo-samples/   example LosaScript apps (copy them into your losa-os-apps repo)
  apps/script.c        LosaScript interpreter  |  os/kernel/repo.c  app repo + system updates
  docs/APPS-AND-UPDATES.md   how apps, the store, updates and LosaScript work
```

## Build (Windows 10/11, no WSL)

```
buildiso.bat            -> dist\LosaOS-dev.iso
buildiso.bat -Run       -> build and start in QEMU (if installed)
buildiso.bat -NoSync    -> build without contacting GitHub
```
`buildiso` also downloads the app repo (github.com/Lap24/losa-os-apps) and the latest release of github.com/Lap24/LosaOS
and bundles them into the ISO - see docs/APPS-AND-UPDATES.md.
Requirements: only PowerShell 5.1+ (built into Windows) and LLVM. If clang/ld.lld are missing the script
installs LLVM through `winget`; the Limine bootloader files (~250 KB) are downloaded once to `tools\limine`.
The ISO is written by `tools\LosaIso.cs` - no xorriso, no WSL, no cross-compiler.

## Run
* **VMware / VirtualBox**: new VM -> "Other 64-bit", **BIOS** firmware (not EFI), 256 MB+ RAM, attach the ISO.
  For the installer add an **IDE** virtual disk (SATA/NVMe are not supported yet).
* **QEMU**: `qemu-system-x86_64 -cdrom dist\LosaOS-dev.iso -m 512 -hda disk.img`
* Boot menu: *Losa OS (Live Desktop)* or *Install Losa OS*.

## What is in it
* Kernel: Limine boot protocol, own GDT/IDT, PIC, 100 Hz timer, heap, in-memory file system loaded from the initrd,
  exception handler with panic screen, ACPI power-off / reboot.
* Desktop: rounded windows with shadows, icon set, translucent taskbar (bottom or top) with clock, searchable start menu,
  desktop icons, **Settings** (4 themes, 8 accent colors, 5 wallpapers, light/dark, taskbar position, 12/24 h clock, icons on/off;
  saved to /etc/losa/settings.conf), OS update check.
* Apps: Files, Terminal, Notepad, App Store, Calculator, Snake, Online, About, Settings, plus any installed **LosaScript (.las)** app.
* App Store: Apps / Installed / Updates / System tabs, search, install, remove, open, update-all, apply OS updates.
* `apt install|remove|search|list|show|upgrade` and `update` / `update apply` in the Terminal - they install real `.las` apps
  from the bundled repo. `apt install chrome` tells you Linux packages can't run (no Linux userland).
* Installer: disk picker, user/computer name, package selection from `installer/packages.idk`, writes partition table + LosaFS image.

## online/ is owner-sealed
`buildiso.ps1 -OwnerInit` (owner, once) -> `-SealOnline` after owner edits -> everyone else's builds fail if online/
changed -> `-Final -OwnerFingerprint <sha>` for the release ISO. Details: `online/README.md`.
Also set the handle in `.github/CODEOWNERS` and `online/OWNERS`.

## What is not finished (be aware)
* **No real apt / no Linux apps.** `apt` works against the Losa app repository (LosaScript apps). Debian/Ubuntu packages
  (chrome, vlc, ...) need a Linux userland: ELF loader, libc, processes, a package manager - not in this kernel yet.
* **No network inside the OS** (no NIC driver, TCP/IP or TLS), so the OS cannot download from GitHub itself. Apps and updates
  are fetched by `buildiso` on your PC and bundled in the ISO. Live downloads need e1000 + TCP/IP + TLS first.
* **Installed disks are not bootable yet** (installer writes files, not boot code; kernel can't mount LosaFS yet).
* Kernel updates in a release tar are stored but only take effect in a new ISO.
* Not supported yet: UEFI boot, USB keyboard/mouse (PS/2 emulation only), SATA/NVMe, sound, GPU acceleration, SMP, user-space processes.
* Tested in QEMU only (boot, desktop, all apps, settings, store, apt, updates, installer). VMware / VirtualBox / real hardware are
  untested. `buildiso.ps1` was exercised with PowerShell 7 on Linux, not yet on Windows itself.
