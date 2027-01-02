# WX-32: Dedicated NOAA Weather Radio (SAME / EAS) & FM Receiver Firmware for Baofeng DM-32UV

**WX-32** turns the **Baofeng DM-32UV** (HR_C7000 + FD6818 + RDA5807M) into a dedicated, zero-transmit **NOAA Weather Radio (NWR-SAME / EAS)** and **Broadcast FM** receiver, complete with WR-120 style VHF voice equalization, real-time 520.83 baud AFSK and 1050 Hz tone decoding, a 6-county FIPS watchlist, and one-click browser flashing.

Built by **RoplayWX** on top of [RadioFoundry](https://github.com/RadioFoundry/RadioFoundry) (MIT License).

- **Official Website & Hardware Captures:** https://roplaywx.github.io/WX-32/
- **One-Click WebSerial USB Flasher:** https://roplaywx.github.io/WX-32/flash/
- **Community & Support Discord:** https://discord.gg/npz2ArYmPp

## Key Features
- **520.83 Baud NWR-SAME & 1050 Hz Warning Tone Decoder:** Real-time AFSK header parsing (`ZCZC-ORG-EEE-PSSCCC+TTTT-JJJHHMM-LLLLLLLL-`), on-device U.S. county and marine FIPS lookup, automatic End-of-Message (`NNNN`) clearing, live expiration countdowns, and a continuous 1050 Hz Goertzel tone fallback detector.
- **6-County FIPS Watchlist & 10-Alert History:** Filter nationwide (`ALL U.S.`) or monitor up to 6 specific FIPS county and marine codes, with persistent 10-alert history and per-county alert tallies.
- **WR-120 Style Audio EQ & Bass-Boosted Broadcast FM (87.5-108 MHz):** Custom VHF voice-clarity equalization modeled after classic desktop weather radios, paired with rich FM reception and silent background NOAA weather Dual-Watch break-in.
- **Signal & Best WX Transmitter Finder:** 7-channel sweep (`162.400-162.550 MHz`) ranking local NWS transmitters by calibrated dBm and signal quality, plus a `-100` to `-80 dBm` live signal bar meter.
- **Tactical Night-Vision Mode & Keypad Shortcuts:** Instant red-on-black night display (`*`), adjustable backlight brightness, alert volume override, and zero-transmit hardware lock-out (`300 Hz` PTT deny tone).

## Front-Panel Shortcuts
- **`0`**: Toggle NOAA Weather Radio (`162.400-162.550 MHz`) / Broadcast FM (`87.5-108 MHz`)
- **`*`**: Toggle Red Night-Vision Display Mode
- **`#`**: Dismiss active alert banner / Open Signal & Best WX Finder
- **`1-4`**: Trigger local Warning, Watch, Advisory, or Required Weekly Test siren demos

## WebSerial Browser Installation & Recovery
1. Open the **[WX-32 WebSerial Flasher](https://roplaywx.github.io/WX-32/flash/)** in Chrome or Edge.
2. Connect your Baofeng DM-32UV via a standard K-plug USB programming cable.
3. To enter bootloader recovery mode manually at any time, hold **PTT + SK1** while turning the power knob **ON**.

## License & Attribution
WX-32 is released under the **MIT License**. Built upon the open-source [RadioFoundry](https://github.com/RadioFoundry/RadioFoundry) embedded firmware platform.
