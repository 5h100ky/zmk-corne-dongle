# zmk-corne-dongle

ZMK firmware configuration for Corne 3x5 and 3x6 split keyboards, with or
without a separate dongle.

## Hardware

- **Dongle** (optional): nice!nano v2 or XIAO BLE
- **Left half**: nice!nano v2 (central without a dongle, peripheral with one)
- **Right half**: nice!nano v2 (peripheral)
- **Keyboard**: Corne (crkbd), 3x5 or 3x6 with three thumb keys per side

## Setup

### Build with Options

In GitHub Actions, run **Build with Options** and choose the Corne layout and
connection mode. In `standalone` mode, the left half is the central and both
halves use their 128x32 SSD1306 OLEDs; the dongle MCU and display inputs are
ignored. In `dongle` mode, select the dongle MCU and display. Download the
`firmware` artifact and flash both halves and, in dongle mode, the dongle; use
the matching settings-reset firmware if needed.
The existing automatic build remains available and uses the original 3x6 map.
If a previously saved ZMK Studio keymap overrides the selected map, flash the
settings-reset firmware before reflashing the central (the left half in
standalone mode or the dongle in dongle mode). This also erases pairing and
other saved settings.

- **3x6** uses the existing `config/corne.keymap`.
- **3x5** uses `config/corne_3x5.keymap` (TOTEM-style QWERTY + Miryoku HRM
  layout with TOTEM's protruding outer pinky keys mapped onto Corne's outermost
  thumb keys, and `Q+W` / `O+P` combos for `ESC` / `DEL`).
  It keeps the 42-position matrix with the outer six keys transparent, so the
  same Corne wiring works with a 36-key board. ZMK Studio still shows 42
  positions.
- Display choices are none, SSD1306, SH1106, ST7789 1.54" (240x240), and
  ST7789 1.69" (240x280). Both nice!nano v2 and XIAO BLE dongles are supported;
  the two keyboard halves use nice!nano v2.

The ST7789 screen components are adapted from
[zmk-dongle-st7789-ssd](https://github.com/5h100ky/zmk-dongle-st7789-ssd)
at `1498747f6ca5d010151d4600b79386d8e60bf34c`. Connect the display as follows:

| Display | nice!nano v2 | XIAO BLE |
|---|---|---|
| SCK | D15 | D8 |
| MOSI | D16 | D10 |
| CS | D9 | D9 |
| DC | D8 | D7 |
| RESET | D7 | D3 |
| Backlight | P0.10 | D6 |
| Power | 3V3 and GND | 3V3 and GND |

Ambient-light and RTC accessories are not enabled by these builds. The ST7789
screen displays the peripheral battery levels; the existing battery-history
relay and Studio RPC configuration are retained separately.

### Dongle Mode (3x Nice Nano V2)

This configuration uses a **dongle** (third Nice Nano V2 plugged into USB) as the central unit. The left and right halves act as BLE peripherals and do NOT need to be connected via USB during normal use — they communicate wirelessly with the dongle.

### Flashing Order

1. Flash **settings_reset** to all three Nice Nano V2 boards to clear old pairing data.
2. Flash **corne_dongle_nice_nano_v2** to the dongle (the one that will be plugged into USB).
3. Flash **corne_left_peripheral_nice_nano_v2** to the left half.
4. Flash **corne_right_nice_nano_v2** to the right half.
5. Power everything on — the halves will automatically pair with the dongle.

### Battery display without an OLED

Flash `corne_dongle_nodisplay_nice_nano_v2` or
`corne_dongle_xiao_nodisplay_seeeduino_xiao_ble` to the dongle and the
matching left and right peripheral artifacts to the keyboard halves. The
dongle exposes ZMK Studio RPC over USB and relays the halves' battery history.
Use [ZMK Dongle Battery Desktop](https://github.com/5h100ky/zmk-dongle-battery-desktop)
to select the dongle's serial port and view both levels. Close ZMK Studio
before refreshing because the serial port can only be used by one client.
The displayed values are the latest recorded history entries, not live readings.

## Keymap Layers

| Layer | Name | Description |
|-------|------|-------------|
| 0 | BAS | Base (QWERTY) |
| 1 | LOW | Numbers, BT controls, arrow keys |
| 2 | RAI | Symbols |

### Base Layer (BAS)
```
┌──────┬───┬───┬───┬───┬───┐   ┌───┬───┬───┬───┬───┬──────┐
│ TAB  │ Q │ W │ E │ R │ T │   │ Y │ U │ I │ O │ P │ BKSP │
├──────┼───┼───┼───┼───┼───┤   ├───┼───┼───┼───┼───┼──────┤
│ CTRL │ A │ S │ D │ F │ G │   │ H │ J │ K │ L │ ; │  '   │
├──────┼───┼───┼───┼───┼───┤   ├───┼───┼───┼───┼───┼──────┤
│ SHFT │ Z │ X │ C │ V │ B │   │ N │ M │ , │ . │ / │ ESC  │
└──────┴───┴───┼───┼───┼───┤   ├───┼───┼───┼───┴───┴──────┘
               │GUI│LOW│SPC│   │ENT│RSE│ALT│
               └───┴───┴───┘   └───┴───┴───┘
```

### Lower Layer (LOW)
```
┌──────┬───┬───┬───┬───┬───┐   ┌────┬────┬────┬────┬───┬──────┐
│ TAB  │ 1 │ 2 │ 3 │ 4 │ 5 │   │ 6  │ 7  │ 8  │ 9  │ 0 │ BKSP │
├──────┼───┼───┼───┼───┼───┤   ├────┼────┼────┼────┼───┼──────┤
│BTCLR│BT1│BT2│BT3│BT4│BT5│   │ ←  │ ↓  │ ↑  │ →  │   │      │
├──────┼───┼───┼───┼───┼───┤   ├────┼────┼────┼────┼───┼──────┤
│ SHFT │   │   │   │   │   │   │    │    │    │    │   │      │
└──────┴───┴───┼───┼───┼───┤   ├────┼────┼────┼────┴───┴──────┘
               │GUI│   │SPC│   │ENT │    │ALT │
               └───┴───┴───┘   └────┴────┴────┘
```

### Raise Layer (RAI)
```
┌──────┬───┬───┬───┬───┬───┐   ┌───┬───┬───┬───┬───┬──────┐
│ TAB  │ ! │ @ │ # │ $ │ % │   │ ^ │ & │ * │ ( │ ) │ BKSP │
├──────┼───┼───┼───┼───┼───┤   ├───┼───┼───┼───┼───┼──────┤
│ CTRL │   │   │   │   │   │   │ - │ = │ [ │ ] │ \ │  `   │
├──────┼───┼───┼───┼───┼───┤   ├───┼───┼───┼───┼───┼──────┤
│ SHFT │   │   │   │   │   │   │ _ │ + │ { │ } │ | │  ~   │
└──────┴───┴───┼───┼───┼───┤   ├───┼───┼───┼───┴───┴──────┘
               │GUI│   │SPC│   │ENT│   │ALT│
               └───┴───┴───┘   └───┴───┴───┘
```

## Build Artifacts

GitHub Actions automatically builds the following firmware files:

| Artifact | Description |
|----------|-------------|
| `corne_dongle_nice_nano_v2` | Flash to the dongle (USB connected) |
| `corne_left_peripheral_nice_nano_v2` | Flash to the left half |
| `corne_right_nice_nano_v2` | Flash to the right half |
| `corne_settings_reset_nice_nano_v2` | Settings reset (for pairing issues) |

## References

- Keymap reference: [mctechnology17/zmk-config](https://github.com/mctechnology17/zmk-config)
- ZMK Documentation: [zmk.dev](https://zmk.dev)
- Corne keyboard: [foostan/crkbd](https://github.com/foostan/crkbd)