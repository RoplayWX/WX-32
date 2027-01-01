# WX-32 — Dedicated NOAA Weather Radio (SAME / EAS) & FM Receiver Firmware for Baofeng DM-32UV

**WX-32** transforms the **Baofeng DM-32UV** (HR_C7000 + FD6818 + RDA5807M) into a dedicated, zero-transmit **NOAA Weather Radio (NWR-SAME / EAS)** and **Broadcast FM** receiver—complete with authentic WR-120 audio equalization, real-time 520.83 baud AFSK & 1050 Hz tone decoding, a 6-county FIPS watchlist, and one-click browser flashing.

Built by **RoplayWX** on top of [RadioFoundry](https://github.com/RadioFoundry/RadioFoundry) (MIT License).

## Key Features
- **520.83 Baud NWR-SAME & 1050 Hz Warning Tone Decoder:** Real-time AFSK header parsing (`ZCZC-ORG-EEE-PSSCCC+TTTT-JJJHHMM-LLLLLLLL-`), on-device U.S. county & marine FIPS lookup, automatic End-of-Message (`NNNN`) clearing, live expiration countdowns, and a continuous 1050 Hz Goertzel tone fallback detector.
- **6-County FIPS Watchlist & Alert History:** Filter nationwide (`ALL U.S.`) or monitor up to 6 FIPS county/marine codes, with persistent 10-alert history, and county alert tallies.
- **WR-120 styled Audio EQ & Bass-Boosted Broadcast FM (87.5–108 MHz):** Custom VHF voice-clarity EQ paired with bass-boosted FM reception and silent background NOAA weather Dual-Watch break-in.
- **Signal & Best WX Transmitter Finder:** 7-channel sweep (`162.400–162.550 MHz`) ranking local NWS transmitters by calibrated dBm and signal quality, plus a `-100` to `-80 dBm` live signal bar meter.
- **Tactical Night-Vision Mode & Keypad Shortcuts:** Instant red-on-black night display (`*`), adjustable backlight brightness, alert volume override, and zero-transmit hardware lock-out (`300 Hz` PTT deny tone).

## Front-Panel Shortcuts
- **`0`**: Toggle NOAA Weather Radio (`162.400–162.550 MHz`) / Broadcast FM (`87.5–108 MHz`)
- **`*`**: Toggle Red Night-Vision Display Mode
- **`#`**: Dismiss active alert banner / Open Signal & Best WX Finder
- **`1–4`**: Trigger local Warning, Watch, Advisory, or Required Weekly Test siren demos

## WebSerial Browser Installation & Recovery
1. Open the **WX-32 Web Installer** (`https://github.io`) in Chrome or Edge.
2. Connect your Baofeng DM-32UV via a standard K-plug USB programming cable.
3. To enter bootloader/recovery mode manually at any time, hold **PTT + SK1** while turning the power knob **ON**.

## License & Attribution
WX-32 is released under the **MIT License**. Built upon [RadioFoundry](https://github.com/RadioFoundry/RadioFoundry).
