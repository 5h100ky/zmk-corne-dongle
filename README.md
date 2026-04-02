# zmk-corne-dongle

ZMK firmware configuration for the **Corne 42-key** split keyboard with a **dongle** setup (Nice Nano V2 or Seeed XIAO BLE).

## Hardware

- **Dongle**: Nice Nano V2 or Seeed XIAO BLE nrf52840 (central, plugged into USB)
- **Left half**: Nice Nano V2 (peripheral)
- **Right half**: Nice Nano V2 (peripheral)
- **Keyboard**: Corne (crkbd) 6-column, 42 keys

## Setup

### Dongle Mode (3x Nice Nano V2)

This configuration uses a **dongle** (third Nice Nano V2 plugged into USB) as the central unit. The left and right halves act as BLE peripherals and do NOT need to be connected via USB during normal use — they communicate wirelessly with the dongle.

### Flashing Order

1. Flash **settings_reset** to all three boards to clear old pairing data.
2. Flash **corne_dongle_nice_nano_v2** (or the appropriate dongle variant) to the dongle (the one that will be plugged into USB).
3. Flash **corne_left_peripheral_nice_nano_v2** to the left half.
4. Flash **corne_right_peripheral_nice_nano_v2** to the right half.
5. Power everything on — the halves will automatically pair with the dongle.

## Dongle Display Connection

The dongle supports an I2C OLED display (SSD1306 128×64 or SH1106 128×64) at address **0x3C**.

### Nice Nano V2 (pro_micro footprint)

Connect the display to the **I2C pins** on the pro_micro connector:

| Display Pin | Nice Nano V2 Pin | Label |
|-------------|------------------|-------|
| SDA         | D1               | SDA   |
| SCL         | D0               | SCL   |
| VCC         | VCC (3.3V)       | 3V3   |
| GND         | GND              | GND   |

### Seeed XIAO BLE nrf52840

Connect the display to the **I2C pins** on the XIAO connector:

| Display Pin | XIAO BLE Pin     | Label |
|-------------|------------------|-------|
| SDA         | Pin 4            | SDA   |
| SCL         | Pin 5            | SCL   |
| VCC         | 3V3              | 3V3   |
| GND         | GND              | GND   |

> **Note:** Both SSD1306 and SH1106 displays use I2C address `0x3C`.
> Two display variants are supported: `ssd1306` (default) and `sh1106`. Choose the correct firmware artifact for your display.

## Keymap Layers

| Layer | Name | Description |
|-------|------|-------------|
| 0 | BAS | Base (QWERTY) |
| 1 | LOW | Numbers, BT controls, arrow keys |
| 2 | RAI | Symbols, RGB underglow controls |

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
┌──────┬─────┬─────┬─────┬─────┬───┐   ┌───┬───┬───┬───┬───┬──────┐
│ TAB  │  !  │  @  │  #  │  $  │ % │   │ ^ │ & │ * │ ( │ ) │ BKSP │
├──────┼─────┼─────┼─────┼─────┼───┤   ├───┼───┼───┼───┼───┼──────┤
│ CTRL │RTOG │BRI+ │BRI- │EFF+ │   │   │ - │ = │ [ │ ] │ \ │  `   │
├──────┼─────┼─────┼─────┼─────┼───┤   ├───┼───┼───┼───┼───┼──────┤
│ SHFT │     │     │     │     │   │   │ _ │ + │ { │ } │ | │  ~   │
└──────┴─────┴─────┼───┼─────┼───┤   ├───┼───┼───┼───┴───┴──────┘
                   │GUI│     │SPC│   │ENT│   │ALT│
                   └───┴─────┴───┘   └───┴───┴───┘
```
> RGB controls: `RTOG` = Toggle, `BRI+`/`BRI-` = Brightness up/down, `EFF+` = Next effect

## Build Artifacts

GitHub Actions automatically builds the following firmware files:

### Nice Nano V2

| Artifact | Description |
|----------|-------------|
| `corne_dongle_nice_nano_v2` | Dongle (USB connected) — SSD1306 display |
| `corne_dongle_sh1106_nice_nano_v2` | Dongle (USB connected) — SH1106 display |
| `corne_left_peripheral_nice_nano_v2` | Flash to the left half |
| `corne_right_peripheral_nice_nano_v2` | Flash to the right half |
| `corne_settings_reset_nice_nano_v2` | Settings reset (for pairing issues) |

### Seeed XIAO BLE nrf52840

| Artifact | Description |
|----------|-------------|
| `corne_dongle_xiao_seeeduino_xiao_ble` | Dongle (USB connected) — SSD1306 display |
| `corne_dongle_xiao_sh1106_seeeduino_xiao_ble` | Dongle (USB connected) — SH1106 display |
| `corne_settings_reset_seeeduino_xiao_ble` | Settings reset (for pairing issues) |

## References

- Keymap reference: [mctechnology17/zmk-config](https://github.com/mctechnology17/zmk-config)
- ZMK Documentation: [zmk.dev](https://zmk.dev)
- Corne keyboard: [foostan/crkbd](https://github.com/foostan/crkbd)