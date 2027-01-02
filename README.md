<div align="center">

<img src="site/static/img/wx32-social.png" alt="WX-32 v1.3 for Baofeng DM-32UV" width="100%">

# WX-32 v1.3
### Dedicated NOAA Weather Radio (SAME / EAS) & Broadcast FM Firmware for the Baofeng DM-32UV

[![Release](https://img.shields.io/badge/Release-v1.3-00e5ff?style=for-the-badge)](https://github.com/RoplayWX/WX-32/releases/tag/v1.3)
[![Hardware](https://img.shields.io/badge/Hardware-Baofeng_DM--32UV-0f172a?style=for-the-badge)](https://roplaywx.github.io/WX-32/)
[![WebSerial](https://img.shields.io/badge/Flasher-WebSerial_USB-00b8ff?style=for-the-badge)](https://roplaywx.github.io/WX-32/flash/)
[![Discord](https://img.shields.io/badge/Discord-Join_Server-5865F2?style=for-the-badge&logo=discord&logoColor=white)](https://discord.gg/npz2ArYmPp)
[![License](https://img.shields.io/badge/License-MIT-00e676?style=for-the-badge)](LICENSE)

**[Launch WebSerial USB Flasher](https://roplaywx.github.io/WX-32/flash/)** · **[Official Website & Simulator](https://roplaywx.github.io/WX-32/)** · **[Join Discord Server](https://discord.gg/npz2ArYmPp)**

</div>

---

## Overview

**WX-32** transforms the **Baofeng DM-32UV** (`HR_C7000 + FD6818 + RDA5807M`) into a dedicated, zero-transmit **NOAA Weather Radio (NWR-SAME / EAS)** and **Broadcast FM** receiver. Engineered for severe weather monitoring and daily listening, it pairs WR-120 style VHF voice equalization with a real-time 520.83 baud AFSK decoder, a 6-county FIPS watchlist, and one-click browser installation.

Built by **RoplayWX** on top of the open-source [RadioFoundry](https://github.com/RadioFoundry/RadioFoundry) platform.

---

## Hardware Screenshots

| Tornado Warning (SAME) | WX Standby Monitor | Broadcast FM (87.5-108) | Night-Vision Mode | WX-32 v1.3 Settings |
| :---: | :---: | :---: | :---: | :---: |
| <img src="site/static/img/wx32/alert_warning.png" width="165" alt="Tornado Warning"> | <img src="site/static/img/wx32/home.png" width="165" alt="WX Monitor Home"> | <img src="site/static/img/wx32/bcast_fm.png" width="165" alt="Broadcast FM"> | <img src="site/static/img/wx32/night_mode.png" width="165" alt="Night Vision Mode"> | <img src="site/static/img/wx32/menu_top.png" width="165" alt="WX-32 Settings"> |

---

## Key Features

| Subsystem | Capabilities |
| :--- | :--- |
| **SAME / EAS Decoder** | Real-time **520.83 baud AFSK** header parsing (`ZCZC-ORG-EEE-PSSCCC+TTTT-JJJHHMM-LLLLLLLL-`) directly from FD6818 discriminator audio, on-device U.S. county and marine FIPS code resolution, live expiration countdowns, automatic End-of-Message (`NNNN`) clearing, and a continuous **1050 Hz** warning tone fallback detector. |
| **Watchlist & History** | Monitor nationwide (`ALL U.S.`) or filter up to **6 specific FIPS county and marine codes**, backed by a persistent **10-alert history** (`0/10`) and per-county alert tallies. |
| **WR-120 EQ & FM Radio** | Custom VHF voice-clarity equalization modeled after classic desktop weather radios, paired with bass-boosted **87.5-108 MHz Broadcast FM** reception and silent background NOAA weather Dual-Watch break-in. |
| **Best WX Signal Finder** | One-touch 7-channel sweep (`162.400-162.550 MHz`) ranking local NWS transmitters by calibrated dBm and signal quality, paired with a `-100` to `-80 dBm` live signal bar meter. |
| **Night Mode & Safety** | Instant red-on-black night-vision display (`*`), adjustable LCD backlight brightness, alert volume override, and a strict **0 W receive-only lock-out** (`300 Hz` PTT deny tone). |

---

## Front-Panel Shortcuts

| Key | Function |
| :---: | :--- |
| **`0`** | Toggle between **NOAA Weather Radio** (`162.400-162.550 MHz`) and **Broadcast FM** (`87.5-108 MHz`) |
| **`*`** | Toggle **Red Night-Vision Display Mode** (or silence active alert audio) |
| **`#`** | Dismiss active EAS alert banner / Open **Signal & Best WX Finder** |
| **`1 - 4`** | Preview local **Warning**, **Watch**, **Advisory**, or **Required Weekly Test** siren demos |

---

## WebSerial Browser Installation & Recovery

1. Open the **[WX-32 WebSerial Flasher](https://roplaywx.github.io/WX-32/flash/)** in **Chrome** or **Edge**.
2. Connect your **Baofeng DM-32UV** using a standard K-plug USB programming cable.
3. To enter bootloader recovery mode manually at any time, hold **PTT + SK1** while turning the power knob **ON**.

---

## License & Attribution

WX-32 is released under the **MIT License**. Built upon the open-source [RadioFoundry](https://github.com/RadioFoundry/RadioFoundry) embedded firmware platform.
