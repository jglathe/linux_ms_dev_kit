# linux_ms_dev_kit

This repository started as support for the Windows Dev Kit 2023 and has
grown from there. It was based for a long time on @jhovold's WIP tree for
x1e80100, with support for the Lenovo ThinkPad X13s and T14s, and followed
the upstream kernel cycle. It is now based on Ubuntu Concept X1E again,
the `qcom-x1e` branch of the
[Ubuntu Concept kernel on Launchpad](https://git.launchpad.net/~ubuntu-concept/ubuntu/+source/linux/+git/stonking/)
(the `ubuntu-qcom-x1e` remote in this repository), plus a selection of
patches from this tree, other repositories and the kernel mailing
list, and device trees that are not upstream yet.

Support focuses on the devices I have and can test. Those are listed in
**bold** below. The default distribution target is Ubuntu 26.10
(`stonking`). Pre-built kernel packages are published on Google Drive,
not as GitHub Releases.

## Branch and version

| | |
|---|---|
| Default branch | `master`. This README lives here. |
| Working branch | [`jg/ubuntu-qcom-x1e-7.3.y`](https://github.com/jglathe/linux_ms_dev_kit/tree/jg/ubuntu-qcom-x1e-7.3.y) |
| Changelog version | `7.3.10-jg-2` (`debian.qcom-x1e/changelog`, series `stonking`) |
| Latest tag | `jg/ubuntu-qcom-x1e-7.3.10-jg-2` |
| Packaging flavour | `qcom-x1e` |
| Config | Ubuntu Concept X1E, with minor additions (`ubuntu_x1e_defconfig`) |

The branch tip is two commits ahead of `7.3.10-jg-2`. The first folds
the SC8280XP Iris HFI Gen2 support into `sc8280xp-el2.dtso`. The second
wires up the GRUB DTB symlinks on kernel install and removal. Neither is
in the changelog yet.

The changelog is
[`debian.qcom-x1e/changelog`](https://github.com/jglathe/linux_ms_dev_kit/blob/jg/ubuntu-qcom-x1e-7.3.y/debian.qcom-x1e/changelog)
on the working branch.

## Supported devices

Bold names are the machines I test, kept from the previous README.
A device tree in the branch is not a claim that the machine is fully
supported.

For the X1 devices, only Hamoa and Purwa are distinguished, because they
are different SoCs. Hamoa is `x1e*` and `x1p64*`. The `x1p64*` parts
carry an `x1p` name, but they are Hamoa binnings, and their device trees
include `hamoa.dtsi`. `x1-26-101` (`x126101`), with the X1-85 GPU at a
lower frequency, is a Hamoa binning as well. Purwa is `x1p46100`,
`x1p42100`, `x1-26-100` (`x126100`) and `x1-23-100` (`x123100`). The
branch has no board device tree for `x126101`, `x1p46100` or `x123100`
yet.

The device trees marked (Omarchy) were imported from
[omacom/omarchy-pkgs](https://github.com/omacom/omarchy-pkgs) in
`7.3.10-jg-0`. [Are we ARM yet?](https://arewearmyet.com) tracks, model
by model, which ARM PCs boot Linux and what works on each.

### SC8280XP

- **Microsoft Windows Dev Kit 2023** (device tree is upstream)
- **Lenovo ThinkPad X13s** (minor tweaks to the upstream version)

### Hamoa (`x1e*`, `x1p6*`)

- **HP Omnibook X AI 14-fe0** (device tree is upstream)
- **Lenovo ThinkPad T14s Gen 6**, LCD and OLED (minor tweaks from upstream)
- **Qualcomm Snapdragon Dev Kit for Windows** (derived from upstream; there is also a `x1e001de-devkit-jg` variant whose model string says "no WCN7850")
- Acer Swift 14 AI (SF14-11), X1P-64-100
- Acer Swift Go Pro AI (SFA14-11), X1E-78-100 (Omarchy)
- Lenovo IdeaCentre Mini 01Q8X10 (91B6), Hamoa device tree
- Lenovo Yoga Slim 7x (minor tweaks from upstream)
- ASUS Vivobook S 15 (X1E80100)
- ASUS Zenbook A14 (UX3407RA), X1E80100
- Dell Inspiron 14 Plus 5441, X1P-64-100 (Omarchy), and 7441
- Dell Latitude 5455, X1P-64-100, and 7455
- Dell XPS 13 9345
- HP EliteBook Ultra G1q
- HONOR MagicBook Art 14
- Medion SPRCHRGD 14 S1, X1E variant (`x1e80100-medion-sprchrgd-14-s1`)
- Microsoft Surface Pro 11, OLED (X1E80100) and LCD (X1P-64-100)
- Microsoft Surface Laptop 7, 13.8 inch and 15 inch
- Samsung Galaxy Book4 Edge 14 and 16 (Omarchy)
- Reference boards: X1E80100 CRD and QCP, Hamoa IoT EVK

### Purwa (`x1p4*`, `x12*`)

- **Lenovo IdeaCentre Mini 01Q8X10 (91B6)**, Purwa device
- **Lenovo IdeaPad 5 2-in-1 14Q8X9 (83GH)**
- **Lenovo IdeaPad Slim 5x 14Q8X9 (83HL)**, LCD and OLED
- **Lenovo IdeaPad Slim 3x 15Q8X10 (83N3)**
- **Lenovo ThinkBook 16 Gen 7 QOY (21NH)**
- Acer Aspire 14 AI (A14-11M) and 16 AI (A16-11M) (Omarchy)
- Acer Swift Go 14 AI (SFG14-01)
- ASUS V400 AiO (VM441QA, VM471QA), `x126100` (Omarchy)
- ASUS Vivobook 14 (X1407QA) and Vivobook 16 (X1607QA), `x126100` (Omarchy)
- ASUS Vivobook S14 (S3407QA) and Vivobook S 16 (S3607QA), OLED and LCD (Omarchy)
- ASUS Vivobook S14 (S5408QA), Vivobook S16 (S5608QA) and their Flips (TP5408QA, TP5608QA), `x126100` (Omarchy)
- ASUS Vivobook S 15, X1P-42-100
- ASUS ProArt PZ13 (HT5306QA) (Omarchy)
- ASUS Zenbook 14 (UX3480QA) (Omarchy)
- ASUS Zenbook A14 (UX3407QA), OLED and LCD
- Dell Inspiron 14 Plus 5441, X1P-42-100 (Omarchy)
- Dell Latitude 5455, X1P-42-100
- Dynabook XD5 (Omarchy)
- HP EliteBook 6 G1q
- HP OmniBook 3, 14-hz0xxx LCD and OLED, and 16-bz0xxx (16 and 14 LCD from Omarchy)
- HP OmniBook 5 14 and 16
- HP Omnibook X 14-fe1
- HP OmniBook X 14-kr0 and X 16-cp0 (Omarchy)
- Lenovo IdeaPad Vibe 14Q8X12 and 15Q8X12, `x126100` (Omarchy)
- Lenovo ThinkCentre neo 50q QC, `x126100` (Omarchy)
- Medion SPRCHRGD 14 S1, X1P-42-100 (`x1p42100-medion-sprchrgd-14-s1`)
- Microsoft Surface Pro 12-inch
- Microsoft Surface Laptop 13-inch (Omarchy)
- Samsung Galaxy Book4 Edge 15 (Omarchy)
- Reference boards: X1P42100 CRD, Purwa IoT EVK

Later SoCs (Glymur, Mahua, including a ThinkPad T14s Gen 7 LCD device
tree) are also in the tree, but no special care is taken (yet) to make them work. Can't really test without the hardware.

## Kernel packages

Installing and removing kernels is done with `apt` and `dpkg`.
Pre-built package sets are available in the
[LinuxKernels](https://drive.google.com/drive/folders/1Lps5o3FXroAJFDiKj18vutJbC1uld49s?usp=drive_link)
folder on Google Drive.
I publish them occasionally, after some testing.

Each release is published in LinuxKernels in two variants: with
[stubble](https://github.com/ubuntu/stubble), in a folder named after
the version with no suffix, for example `7.3.10-jg-2`, and without
stubble, in the matching folder with a `-nostubble` suffix, for example
`7.3.10-jg-2-nostubble`. The `.deb` names are the same in both, the
usual `linux-image-*-qcom-x1e` names. You may need the `-nostubble`
packages for EL2 and certain UEFI BIOSes, because the stubble loader
may crash there otherwise.

## Install media

There are a number of dedicated install media for certain devices, and
some older versions, which are outdated now (Ubuntu 24.10 and earlier).
The current Ubuntu Concept images can boot most X1 devices, but some
device trees are missing from the stock ISO and have to be added before
it can boot.

The extended ISO is built on Ubuntu 26.10 (`stonking`). Its GRUB menu
has entries that load an explicit `devicetree` for the added device
trees.

Extended images are uploaded to the
[LinuxImages](https://drive.google.com/drive/folders/1sc_CpqOMTJNljfvRyLG-xdwB0yduje_O)
folder on Google Drive. It holds the Ubuntu 26.10 (`stonking`)
extended images, the latest being
`stonking-desktop-arm64+x1e-20261224_extended_jg.iso`, next to older
Ubuntu 26.04 (Resolute) images. The wiki page that links it still
describes the Ubuntu 26.04 extended image.

The [install wiki page](https://github.com/jglathe/linux_ms_dev_kit/wiki/Installing-with-the-new%E2%80%90ish-Resolute-(26.04)-Ubuntu-extended-image)
still has the post-install steps: copy the DTB onto `/target` before the
first reboot, install the kernel packages in a chroot, and optionally
set up flash-kernel. Write the ISO raw to a USB stick of 16 GB or more.
On Windows, use Rufus in dd mode, or Balena Etcher.

The extra GRUB entries use:

```
stubble.dtb_override=false efi=noruntime id_aa64mmfr0.ecv=1 "dyndbg=file drivers/base/firmware_loader/main.c +p"
```

`stubble.dtb_override=false` keeps stubble from replacing the `devicetree` line of that entry.

`"dyndbg=file drivers/base/firmware_loader/main.c +p"` helps checking which firmwares got loaded.

## Stubble, flash-kernel and device trees

The stubble image is a UKI. It selects a DTB from the SMBIOS hardware
IDs built into the image. If it recognises the machine, that choice
replaces a `devicetree` line from GRUB, unless
`stubble.dtb_override=false` is set.

Stubble only knows boards that have a matching HWID entry. Newly added
boards are not recognised until those HWID entries exist. For those
machines, boot the matching GRUB entry from the extended ISO, or point
flash-kernel at the DTB.

flash-kernel can add the `devicetree` line on every kernel install. Set
`/etc/flash-kernel/db` and `/etc/flash-kernel/machine` to the DTB you
actually boot. If that is an `-el2.dtb`, `DTB-Id` must be that `-el2`
file, and the machine name should say so. Example from the wiki:

```
Machine: Lenovo ThinkPad T14s Gen 6 (OLED) EL2
Kernel-Flavors: any
DTB-Id: qcom/x1e78100-lenovo-thinkpad-t14s-oled-el2.dtb
```

Most X1 boards have a normal DTB and an `-el2` DTB. Use the installed
name, for example `qcom/x1p42100-lenovo-ideapad-slim5x-oled.dtb` or
`qcom/x1e78100-lenovo-thinkpad-t14s-el2.dtb`.

## EL2 and sleep

Hardware video decode/encode (`iris`) uses generic `linux-firmware` VPU
images at EL2, where Linux does not depend on OEM-signed per-device
video firmware, so the generic firmware selection lives in the `-el2`
overlays.

- CL5 on the CPU clusters is in `hamoa.dtsi`, marked `system-state`, so
  it is used for system suspend only. Runtime idle must not use CL5
  (DC ZVA). `purwa.dtsi` includes `hamoa.dtsi`, so Purwa boards get the
  same setup on their two clusters. The earlier `x1-sleep` and
  `x1p-sleep` overlays, and the interim `<board>-base.dtb` files, are
  gone.
- Since `7.3.10-jg-0`, `x1-el2.dtso` also contains the former
  `x1-el2-sleep` system sleep states: SS1 for runtime idle, and DRIPS
  (`domain_ss3`) as `system-state`. The same overlay enables Iris and
  sets the generic firmware `qcom/vpu/vpu30_p4.mbn`.
- Purwa EL2 DTBs apply `x1-el2-purwa.dtbo` after
  `x1-el2.dtbo`. That overlay sets the Purwa generic Iris firmware
  `qcom/vpu/vpu30_p1_s7.mbn`.
- SC8280XP is separate. On the branch tip, `sc8280xp-el2.dtso` also
  carries the Iris HFI Gen2 firmware
  (`qcom/vpu/vpu20_p4_gen2_s6.mbn`) and enables `&iris`, so the
  SC8280XP `-el2.dtb` files, including those for the X13s and the
  Windows Dev Kit 2023, get video. The separate
  `sc8280xp-iris-gen2.dtso` and the `-el2-iris-gen2.dtb` targets are
  gone. This change is the commit after the `7.3.10-jg-2` tag.

## Reporting a problem

Open an issue on this repository:
https://github.com/jglathe/linux_ms_dev_kit/issues

Please include:

- machine model and SKU, and `cat /proc/device-tree/model`
- `uname -a` and the installed `linux-image-*-qcom-x1e` version
- EL1 or EL2, and the DTB in use, including whether the kernel image is the stubble or the no-stubble build
- `journalctl -k -b`, and `journalctl -k -b -1` if the machine reset

For s2idle problems, also include the genpd or `qcom_stats` counters
from before and after the sleep.

## Acknowledgements

The original tutorial from @chenguokai can be found
[here](https://github.com/chenguokai/chenguokai/blob/master/tutorial-dev-kit-linux.md).
