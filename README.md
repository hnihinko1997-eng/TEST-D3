# D-ARK -25th COLOR EVOLUTION- (Takato Matsuda Ver.) for FoloToy AI Passport

Full-color *Digimon Tamers* **D-Ark 25th Color Evolution (Takato Matsuda Red/White Edition)** app built for the **FoloToy AI Passport** (ESP32-C3, 240x320 RGB565 rounded display, 3 physical buttons, ES8311 speaker, CW2017 battery gauge, NVS flash).

## Features
- **Takato Matsuda Red & Pearl-White D-Ark UI**: Crimson outer shell, pearl-white inner arc bezel, right-side Card Slash LED rail, 6 tactile menu tabs (`MAP`, `CARD`, `BTL`, `TRN`, `CAMP`, `DATA`), and top-right battery readout.
- **Full-Color 16-Color Pixel Art**: 6 partner forms (`GUILMON`, `GROWLMON`, `WARGROWLMON`, `DUKEMON`, `DUKEMON CM`, `MEGIDRAMON`) and 5 *Digimon Tamers* story bosses (`IMPMON`, `ICE DEVIMON`, `BEELZEMON`, `D-REAPER ADR`, `MOTHER REAPER`), each with 2-frame animations and area-themed color backdrops.
- **Digital Card Slash System**: Collect and slash 8 Tamers cards (`HIGH-SPEED B`, `POWER PLUG-IN`, `HYPER WING`, `WHITE WINGS`, `KING DEVICE`, `SUPER EVO S`, `BLUE CARD` for Matrix Evolution, and `RED CARD` for Dukemon Crimson Mode & D-Reaper bonus) with neon slash beam animation and synthesized `"SLASH!!"` SFX.
- **Digimon Search & 5 Story Areas**: Scan Shinjuku Park, Hypnos Tower, Digital Desert, Sovereign Zone, and D-Reaper Void to discover cards, fight wild Digimon, and challenge area bosses.
- **Tamer Training & Camp**: Timing mini-game, Guilmon Bread bonding, full HP/DP recovery, Digi-Dex collection, and CRC32-protected NVS auto-save.

## Controls (3-Button ADC Pad)
- **UP / DOWN (Click)**: Navigate menus, cycle areas/cards/options, or return to Home.
- **OK (Click)**: Confirm, Radar Scan, Card Slash, or feed/heal.
- **OK / UP (Fast Press)**: Low-latency Tamer Charge mashing in Battle & sweet-spot timing in Training.
- **OK (Long Press)**: Open System menu from Home, or quick-return to Home from any screen.

## Hardware Adaptation Notes
- AI Passport does not include a physical plastic card slot, vibration motor, or pedometer; these are adapted into the digital Card Slash deck + neon rail animation, visual impact cues, and Digimon Search radar.
- Audio uses lightweight synthesized 16 kHz chiptune SFX via ES8311 instead of copyrighted anime voice clips.

## Build & Flash (Local ESP-IDF 5.5.3)
```bash
# 1. Activate ESP-IDF v5.5.3
source ~/esp/esp-idf/export.sh

# 2. Build & merge firmware
idf.py set-target esp32c3
idf.py build
idf.py merge-bin -o build/FoloToy-AI-Passport-full.bin

# 3. Flash via USB
idf.py -p /dev/ttyACM0 flash monitor
```

## Host Unit Tests
```bash
cc -std=c11 -Wall -Wextra -Werror -Imain \
  tests/test_dark_model.c main/dark_model.c main/dark_sprites.c \
  -o /tmp/test_dark_model && /tmp/test_dark_model
```
