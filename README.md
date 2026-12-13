# zmk-corne-dongle

ZMK firmware configuration for the **Corne 42-key** split keyboard with a **Nice Nano V2 dongle** setup.

## Hardware

- **Dongle**: Nice Nano V2 (central, plugged into USB)
- **Left half**: Nice Nano V2 (peripheral)
- **Right half**: Nice Nano V2 (peripheral)
- **Keyboard**: Corne (crkbd) 6-column, 42 keys

## Setup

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