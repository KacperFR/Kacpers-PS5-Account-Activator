<div align="center">
<img src="assets/kacper-banner.png" alt="Kacper's PS5 Account Activator" width="100%">

# Kacper's PS5 Account Activator

**Lightweight, all-in-one offline Account Activator, NP Fake Sign-in, and Chiaki/Save ID exporter payload for PS5 firmware 14.xx (`14.00 – 14.42+`).**

[![Build Status](https://img.shields.io/github/actions/workflow/status/KacperFR/Kacpers-PS5-Account-Activator/ps5.yml?branch=main&style=flat-square&logo=github&label=Build)](https://github.com/KacperFR/Kacpers-PS5-Account-Activator/actions)
[![Latest Release](https://img.shields.io/github/v/release/KacperFR/Kacpers-PS5-Account-Activator?style=flat-square&logo=playstation&label=Release)](https://github.com/KacperFR/Kacpers-PS5-Account-Activator/releases/latest)
[![Firmware](https://img.shields.io/badge/PS5%20Firmware-14.xx%20(14.00%20--%2014.42%2B)-0B6EFD?style=flat-square)](#firmware-support)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg?style=flat-square)](LICENSE)

[📥 Download Latest ELF](https://github.com/KacperFR/Kacpers-PS5-Account-Activator/releases/latest) • [🎮 Firmware Support](#firmware-support) • [📋 Chiaki & Save IDs](#exported-ids-chiaki--save-tools) • [⚙️ How It Works](#execution-flow--behavior) • [🛠️ Build from Source](#building-from-source)

</div>

---

## Overview

**Kacper's PS5 Account Activator** (`AIO-Activator.elf`) is a single-shot PS5 payload that activates your local user profile offline, provisions a valid NP Fake Sign-in state, and exports all of your account identifiers (**User ID**, **Account ID**, and **Chiaki Base64 ID**) in one run. This unlocks features that normally require a PSN account—such as **Chiaki / `chiaki-ng` Remote Play**, **USB save exports / save migrators**, and **Game Base** support for homebrew like Discord NG—without ever connecting to Sony's servers.

---

## Firmware Support

| Firmware Range | Status | Notes |
| :--- | :--- | :--- |
| **14.23** | ✅ **Tested & Confirmed** | Verified with [ElNino](https://github.com/BreadJS/elnino) + `elfldr`. |
| **14.00 – 14.42** *(other versions)* | 🟡 **Should Work (Untested)** | Payload code is firmware-agnostic and compiled against `ps5-payload-dev/sdk` HEAD with full `14.00`–`14.42` (`0x1400`–`0x1442`) kernel offsets, though **only 14.23 is tested right now**. |

> [!NOTE]
> `14.00` through `14.42` share the same kernel offsets in `ps5-payload-dev/sdk` and the payload only uses standard userland PS5 libraries (`SceUserService`, `SceRegMgr`, `SceSystemService`, `libkernel`). All firmwares from **14.00 up to 14.42** should work as long as you have a working jailbreak / `elfldr`, but only **14.23** has been tested on hardware so far.

---

## Key Features

- **One-Shot Execution:** Automatically detects the active foreground user, activates the account offline if needed, and applies NP Fake Sign-in in a single run.
- **Save-Safe Account Preservation:** If your profile already has a non-zero Account ID, it is preserved untouched so existing saves are never invalidated while NP files and registry flags are cleanly refreshed.
- **Valid Runtime HMAC-MD5 Signing:** Generates and signs `account.dat` and `auth.dat` with the proper `SceShellCore` HMAC-MD5 key at both build time and runtime so Game Base accepts the sign-in after reboot.
- **Automatic Region Detection:** Reads your PS5's system language and automatically populates matching country, language, and locale values across `config.dat`, `account.dat`, and the registry.
- **Chiaki & Save Tool ID Export:** Displays your **User ID** (hex), **Account ID** (16-char hex for save tools/migrators), and **Chiaki Base64 ID** (little-endian 8-byte Base64 for Chiaki / chiaki-ng) right in the PS5 notification, prints them to `stdout`, and saves a full copy-pasteable report to `/data/ps5_account_info.txt` (plus `ps5_account_info.txt` on USB root if a USB drive is mounted).
- **Multi-User Safe Slot Targeting:** Writes NP registry keys strictly to the active user's registry slot instead of overwriting Slot 1, and falls back to `sceUserServiceGetInitialUser` if no foreground user is reported.
- **Clean System Notifications:** Displays real-time status, IDs, and error notifications directly on your PS5 screen.
- **Reliable `clang-18` SDK Build:** Compiled with `clang-18` / `lld-18` against `ps5-payload-dev/sdk` HEAD (with automated `__kernel_init` size verification in CI) to avoid pre-`main()` `crt1.o` crashes on 14.xx firmwares.

---

## Execution Flow & Behavior

1. **Foreground User Detection:** Identifies the currently logged-in local PS5 user profile and resolves its registry slot.
2. **Offline Activation:** Reads the profile's Account ID; if unactivated (`0`), generates and writes an offline Account ID, sets account type to `np`, and sets activation flags. Existing non-zero Account IDs are preserved.
3. **Region & Profile Setup:** Detects the console's system language to populate country, language, and locale metadata.
4. **NP Provisioning:** Builds and writes properly HMAC-MD5 signed `config.dat`, `account.dat`, and `auth.dat` under `/system_data/priv/home/<user_id>/`, then updates the corresponding NP registry keys.
5. **ID Export & Notification:** Encodes your 64-bit Account ID to little-endian Base64 for Chiaki, writes a full report to `/data/ps5_account_info.txt` (and any mounted USB drive at `/mnt/usb0`–`/mnt/usb3`), prints it to `stdout`, and displays your User ID, Account ID, and Chiaki Base64 on screen.

---

## Exported IDs (Chiaki & Save Tools)

Every run displays your IDs in the PS5 notification and saves a copy-pasteable file to `/data/ps5_account_info.txt` (plus `ps5_account_info.txt` on the root of any plugged-in USB drive):

```text
=== Kacper's PS5 Account Activator ===
Username       : User1
Profile Slot   : 1
User ID (Hex)  : 0x10000000
User ID (Dec)  : 268435456
Account ID Hex : 0123456789abcdef
Account ID Dec : 81985529216486895
Chiaki Base64  : 782rqWeFIwE=
Region         : us / en (en-US)
Save Path      : /user/home/10000000/savedata
NP Home Path   : /system_data/priv/home/10000000
```

| Field | Used For |
| :--- | :--- |
| **`Chiaki Base64`** | Paste directly into **Chiaki** / **`chiaki-ng`** as your PSN Account ID (8-byte little-endian Base64, 12 chars ending in `=`). |
| **`Account ID Hex`** | Used by PS5 save tools, save migrators, and Apollo Save Tool (`16`-char hex). |
| **`User ID (Hex)`** | Local PS5 home folder ID (`/user/home/<uid>/savedata`). |

### State Matrix

| Initial Account State | Action Taken by Payload | PS5 Notification |
| :--- | :--- | :--- |
| Inactive (`account_id == 0`) | **Activates Account** → **Writes NP Fake Sign-in files & registry** → **Exports IDs** | `Activated + Fake Signed in! Reboot once to apply.` + User/AccID/Chiaki B64 |
| Active (`account_id != 0`, not yet fake-signed-in) | *Preserves Account ID* → **Writes NP Fake Sign-in files & registry** → **Exports IDs** | `Fake Sign-in applied! Reboot once to apply.` + User/AccID/Chiaki B64 |
| Already Active & Fake-Signed-In | *Preserves Account ID* → **Refreshes NP files & exports IDs** | `Already Active & Signed in (No reboot needed)` + User/AccID/Chiaki B64 |

> [!NOTE]
> **Why a one-time reboot is needed on first activation:** `SceShellCore` caches the user's Account ID and NP sign-in state in memory at boot, and killing `SceShellCore` triggers a kernel panic on PS5. You only need to reboot **once** after initial activation / fake sign-in; re-running the payload later to view or dump your User ID / Account ID / Chiaki Base64 requires **no reboot**.

---

## Usage & Requirements

### Requirements
- A jailbroken PS5 on firmware **14.xx** (`14.00 – 14.42+`, **14.23** tested) with an ELF loader (`elfldr`) listening on port `9021` (for example via **[ElNino](https://github.com/BreadJS/elnino)**).
- *(Optional)* A USB drive plugged into your PS5 if you want `ps5_account_info.txt` saved straight to USB.

### Quick Start
1. Download `AIO-Activator.elf` from the **[Latest Release](https://github.com/KacperFR/Kacpers-PS5-Account-Activator/releases/latest)** page.
2. Log into the local PS5 user profile you want to activate or inspect.
3. Send `AIO-Activator.elf` to your PS5 (`<PS5-IP>:9021`).
4. Read your **User ID**, **Account ID**, and **Chiaki Base64** directly from the on-screen notification, `/data/ps5_account_info.txt`, or your USB drive.
5. If this was your first activation / fake sign-in, **reboot your PS5 once** so `SceShellCore` and Game Base load the updated NP state. Repeat runs on an already-active profile require **no reboot**.

---

## Building from Source

GitHub Actions ([`.github/workflows/ps5.yml`](.github/workflows/ps5.yml)) builds and verifies `AIO-Activator.elf` automatically on every push and release tag.

To build manually on Ubuntu 24.04:

```bash
sudo apt-get update
sudo apt-get install -y clang-18 lld-18 llvm-18 build-essential binutils python3 xxd git make

# 1. Build PS5 Payload SDK HEAD from source with clang-18 / lld-18
git clone --depth 1 https://github.com/ps5-payload-dev/sdk.git /tmp/ps5-sdk-src
make -C /tmp/ps5-sdk-src DESTDIR=/tmp/ps5-payload-sdk LLVM_CONFIG=/usr/bin/llvm-config-18 clean install

# 2. Verify crt1.o (__kernel_init should be ~3830 bytes)
readelf -sW /tmp/ps5-payload-sdk/target/lib/crt1.o | grep __kernel_init

# 3. Build AIO-Activator.elf
export PS5_PAYLOAD_SDK=/tmp/ps5-payload-sdk
export LLVM_CONFIG=/usr/bin/llvm-config-18
make clean && make all
```

---

## Acknowledgments

Built on top of open-source PS5 scene tools and research:

- **[ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk)** — Prospero Clang toolchain and PS5 Payload SDK.
- **[earthonion/np-fake-signin](https://github.com/earthonion/np-fake-signin)** — NP Fake Sign-in research, `.dat` structure analysis, and template files.
- **[etaHEN](https://github.com/etaHEN/etaHEN) & [PS5Dev/OffAct](https://github.com/ps5-payload-dev/offact)** — offline account activation algorithm and registry key mappings.
- **[Epinorr/ps5-account-activator](https://github.com/Epinorr/ps5-account-activator)** — combined activator + fake sign-in reference implementation.
- **[0iy/ps5-14.23-build-guide](https://github.com/0iy/ps5-14.23-build-guide)** — `clang-18` `crt1.o` build workflow for PS5 14.xx.
- **[BreadJS](https://github.com/BreadJS)**, **Ascend**, and **GK1899** — [ElNino](https://github.com/BreadJS/elnino) WebKit jailbreak.

---

## License

Licensed under the **GNU General Public License v3.0 (GPL-3.0)** — see [LICENSE](LICENSE).
