<div align="center">
<img src="assets/banner.png" alt="Kacper's PS5 Account Activator" width="100%">

# Kacper's PS5 Account Activator (PS5 14.23)

**PS5 Firmware 14.23 port of [Epinorr/ps5-account-activator](https://github.com/Epinorr/ps5-account-activator) (`v2.1.0`) — lightweight all-in-one offline Account Activator & NP Fake Signin payload.**

[![Build Status](https://img.shields.io/github/actions/workflow/status/KacperFR/Kacpers-PS5-Account-Activator/ps5.yml?branch=main&style=flat-square&logo=github&label=Build)](https://github.com/KacperFR/Kacpers-PS5-Account-Activator/actions)
[![Latest Release](https://img.shields.io/github/v/release/KacperFR/Kacpers-PS5-Account-Activator?style=flat-square&logo=playstation&label=Release)](https://github.com/KacperFR/Kacpers-PS5-Account-Activator/releases/latest)
[![Firmware](https://img.shields.io/badge/PS5%20Firmware-14.23%20(ElNino)-0B6EFD?style=flat-square)](https://github.com/BreadJS/elnino)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg?style=flat-square)](LICENSE)

[📥 Download Latest ELF](https://github.com/KacperFR/Kacpers-PS5-Account-Activator/releases/latest) • [⚙️ How It Works](#execution-flow--behavior) • [🛠️ Build from Source](#building-from-source)

</div>

---

### What Changed for PS5 Firmware 14.23

- **Built against `ps5-payload-dev/sdk` HEAD** instead of `v0.42`, adding full `0x1423` (14.00–14.42) kernel offsets.
- **`crt1.o` compiled from SDK source with `clang-18` / `lld-18`** (per [0iy/ps5-14.23-build-guide](https://github.com/0iy/ps5-14.23-build-guide)), avoiding the silent pre-`main()` crash on 14.23 caused by the `clang-22` `crt1.o` in the SDK release ZIP.
- Automated GitHub Actions (`ubuntu-24.04`) CI with `__kernel_init` verification (`>= 3000` bytes) and GitHub Release packaging.
- **Fixed corrupted `auth.dat` HMAC-MD5 (`v2.1.2-14.23`)**: Upstream `prepare_upstream.sh` ran `earthonion/np-fake-signin`'s `patch_dat_files.py` with its placeholder all-zero `HMAC_KEY`, overwriting `auth.dat`'s valid HMAC-MD5 signature and causing `SceShellCore` to reject it on boot ("You're not signed in" in Game Base). Now re-signed with the real key both in `prepare_upstream.sh` (with a build-time guard) and at runtime in `np-fake-signin.c`.
- **Fixed false "Already Signed in" skip (`v2.1.1-14.23`)**: Always writes `auth.dat`, `account.dat`, `config.dat`, and NP registry keys (preserving any existing Account ID so saves are untouched) and verifies writes instead of skipping when a stale/previous PSN or slot-1 `signin_flag` is present. Clearly prompts to **reboot PS5 to apply** (required on PS5 for Game Base / ShellCore to pick up the fake sign-in).
- Compatible with **[ElNino](https://github.com/BreadJS/elnino)** (`14.00–14.23`) + `elfldr`.

---

## Key Features

- **One-Shot Execution:** Automatically detects the active foreground user, checks registry states, and performs offline activation + NP fake sign-in in one run (enabling local USB save exports and Game Base for homebrew like Discord NG).
- **Idempotent & Safe:** Smart state verification ensures registry values and NP `.dat` files are only written when necessary — re-running on an already-activated & fake-signed-in profile makes no writes.
- **Automatic Region Detection:** Adjusts account locale and country settings based on your PS5's system language.
- **Clean System Notifications:** Displays real-time status notifications directly on your PS5 screen.

---

## Execution Flow & Behavior

1. **Foreground User Detection:** Identifies the currently logged-in local user profile.
2. **Offline Activation Check:** Reads the user's Account ID; if unactivated (`0`), generates and writes a valid offline Account ID to the registry.
3. **Sign-In State Verification:** Checks if the profile is already in an active Fake Sign-in state.
4. **NP Provisioning:** If signed out, writes HMAC-MD5 signed `.dat` files (`auth.dat`, `account.dat`, `config.dat`) and updates the required NP registry flags.

### State Matrix

| Initial Account State | Action Taken by Payload | PS5 Notification |
| :--- | :--- | :--- |
| Inactive (`account_id == 0`) | **Activates Account** -> **Writes NP Fake Sign-in files & registry** | `Activated + Fake Signed in! Reboot PS5 to apply.` |
| Active (`account_id != 0`) | *Preserves Account ID* -> **Writes/refreshes NP Fake Sign-in files & registry** | `Fake Sign-in applied! Reboot PS5 to apply.` |

---

## Usage & Requirements (PS5 14.23)

### Requirements
- A PS5 on firmware **14.23** jailbroken with **[ElNino](https://github.com/BreadJS/elnino)** (with `elfldr` listening on port `9021`).

### Quick Start
1. Download `AIO-Activator.elf` from the **[Latest Release](https://github.com/KacperFR/Kacpers-PS5-Account-Activator/releases/latest)** page.
2. Log into the local PS5 user profile you wish to activate.
3. Send `AIO-Activator.elf` to your PS5 (`<PS5-IP>:9021`).
4. Wait for the on-screen notification confirming activation and fake sign-in, then reboot or re-login to apply all profile changes.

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

# 2. Verify crt1.o (__kernel_init should be ~3830 bytes, NOT 2920)
readelf -sW /tmp/ps5-payload-sdk/target/lib/crt1.o | grep __kernel_init

# 3. Build AIO-Activator.elf
export PS5_PAYLOAD_SDK=/tmp/ps5-payload-sdk
export LLVM_CONFIG=/usr/bin/llvm-config-18
make clean && make all
```

---

## Credits

- **[Epinorr](https://github.com/Epinorr)** — creator of **[ps5-account-activator](https://github.com/Epinorr/ps5-account-activator)** (`v2.1.0`), which this 14.23 port is based on.
- **[earthonion/np-fake-signin](https://github.com/earthonion/np-fake-signin)** — original NP Fake Signin research, `.dat` structure analysis, and template generation.
- **[etaHEN](https://github.com/etaHEN/etaHEN) & [PS5Dev/OffAct](https://github.com/ps5-payload-dev/offact)** — offline account activation algorithm and registry key mappings.
- **[ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk)** — Prospero Clang toolchain and PS5 Payload SDK.
- **[0iy/ps5-14.23-build-guide](https://github.com/0iy/ps5-14.23-build-guide)** — `clang-18` `crt1.o` build fix for PS5 14.23.
- **[BreadJS](https://github.com/BreadJS)**, **Ascend**, and **GK1899** — [ElNino](https://github.com/BreadJS/elnino) 14.00–14.23 WebKit jailbreak.

---

## License

Licensed under the **GNU General Public License v3.0 (GPL-3.0)** — see [LICENSE](LICENSE).
