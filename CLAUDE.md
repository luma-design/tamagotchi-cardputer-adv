# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

ArduinoGotchi is a Tamagotchi P1 emulator for ESP32/ESP8266/Arduino platforms. The project is based on TamaLib emulation core, heavily optimized for microcontrollers with limited resources (32K Flash, 2K RAM on Arduino UNO).

### Key Platforms
- **ESP32** (primary, with deep sleep support)
- **ESP8266** (with deep sleep support)
- **Arduino Nano ATmega328**

## Build System

This project uses **PlatformIO** (NOT Arduino IDE). The working directory is `firmware/Tamagotchi32`.

### Building with VS Code + PlatformIO Extension (Recommended)
1. Open folder: `firmware/Tamagotchi32`
2. Click checkmark icon (✓) in bottom toolbar, or press `Ctrl+Alt+B`
3. Click right arrow (→) to upload, or press `Ctrl+Alt+U`

### Building with PlatformIO CLI
```bash
# Navigate to firmware directory
cd firmware/Tamagotchi32

# Build for specific platform
pio run -e esp32        # ESP32 (recommended)
pio run -e esp8266      # ESP8266
pio run -e nanoatmega328  # Arduino Nano

# Upload to board
pio run -e esp32 -t upload

# Upload and monitor serial output
pio run -e esp32 -t upload -t monitor

# Clean build
pio run -t clean
```

### Wokwi Simulator
The project includes Wokwi simulator configuration (`wokwi.toml`, `diagram.json`):
1. Build the project first: `pio run -e esp32`
2. Install Wokwi for VS Code extension
3. Press `F1` → `Wokwi: Start Simulator`
4. Firmware binary location: `.pio/build/esp32/firmware.elf`

### Platform Configuration
All platform-specific settings are in [platformio.ini](firmware/Tamagotchi32/platformio.ini):
- Common build flags in `[env]` section
- Platform-specific overrides in `[env:platform_name]`
- Serial baud rate: 74880

## Architecture

### Emulation Core Structure

The codebase follows a layered architecture:

1. **TamaLib Layer** (`tamalib.c/h`) - Hardware-agnostic Tamagotchi P1 emulation
   - Provides high-level API: `tamalib_init()`, `tamalib_mainloop_step_by_step()`
   - Delegates to CPU and hardware layers

2. **CPU Layer** (`cpu.c/h`) - Emulates the Tamagotchi's E0C6S46 processor
   - Core structure: `cpu_state_t` (PC, registers, memory, interrupts)
   - Memory layout: RAM (0x000-0x280), Display buffers (0xE00, 0xE80), I/O (0xF00)
   - Key functions: `cpu_step()`, `cpu_get_state()`, `cpu_set_state()`

3. **Hardware Layer** (`hw.c/h`) - Hardware peripherals (display, buttons, sound)
   - Manages LCD matrix updates and icon rendering
   - Button input handling via `hw_set_button()`

4. **HAL Layer** (`hal.h`) - Hardware Abstraction Layer interface
   - Defines `hal_t` structure with function pointers for platform-specific implementations
   - Implemented in `main.cpp` for each platform

5. **Platform Implementation** (`main.cpp`)
   - Implements HAL functions for specific hardware
   - Manages display (U8g2 library for SSD1306 OLED)
   - Handles button debouncing and long-press detection
   - ESP32-specific: buzzer via Tone32 library, deep sleep management

### State Persistence

State management through `savestate.cpp/h`:
- **Auto-save**: Periodically saves to EEPROM (controlled by `AUTO_SAVE_MINUTES`)
- **State structure**: Entire `cpu_state_t` is serialized
- **EEPROM magic number**: 0x12 for validation
- **Load on boot**: If valid EEPROM data exists, restores last state
- **Hardcoded state**: Fallback pre-initialized state available

### Key Build Flags

Defined in `platformio.ini`, these control major features:
- `ENABLE_AUTO_SAVE_STATUS` - Enable periodic auto-save
- `ENABLE_LOAD_STATE_FROM_EEPROM` - Load saved state on boot
- `AUTO_SAVE_MINUTES` - Auto-save interval (default: 2 minutes)
- `TAMA_DISPLAY_FRAMERATE` - Display refresh rate (8 for ESP32, 3 for ATmega328)
- `ENABLE_TAMA_SOUND` - Enable buzzer sound
- `ENABLE_SERIAL_DEBUG_INPUT` - Enable serial button simulation
- `ENABLE_DEEPSLEEP` - Enable deep sleep mode (ESP32 only)
- `DEEPSLEEP_INTERVAL` - Deep sleep wakeup interval in seconds
- `SPEED_DIVIDER` - Simulation speed divider (1 for normal, 2 for slower)

### Hardware Pin Configuration

Pins are defined at the top of [main.cpp](firmware/Tamagotchi32/src/main.cpp):

**ESP32** (primary):
- **Display**: I2C SSD1306 (SDA=GPIO21, SCL=GPIO22)
- **Buttons**: LEFT=GPIO18, MIDDLE=GPIO19, RIGHT=GPIO23
- **Buzzer**: GPIO15

**ESP8266**:
- **Buttons**: LEFT=GPIO12, MIDDLE=GPIO13, RIGHT=GPIO15
- **Buzzer**: GPIO2

**Arduino Nano**:
- **Buttons**: LEFT=D2, MIDDLE=D3, RIGHT=D4
- **Buzzer**: D9

Buttons require pull-up resistors (connect to GND when pressed, as `BUTTON_VOLTAGE_LEVEL_PRESSED=LOW`).

### Button Interactions

- **Short press**: Regular Tamagotchi button actions
- **Middle button long press** (duration controlled by `AUTO_SAVE_MINUTES`): Reset to egg state (erases EEPROM and restarts)
- **Left button long press** (duration controlled by `AUTO_SAVE_MINUTES`): Enter deep sleep mode
- **Right button long press** (duration controlled by `AUTO_SAVE_MINUTES`): Upload state (placeholder function)
- Serial debug: When `ENABLE_SERIAL_DEBUG_INPUT` is defined, send '1'/'2' for LEFT button press/release, '3'/'4' for MIDDLE, '5'/'6' for RIGHT

## Display System

- Library: U8g2 for SSD1306 128x64 OLED
- Display modes: Normal, Rotate 180°, Mirror (horizontal flip)
- Change mode by uncommenting defines in [main.cpp](firmware/Tamagotchi32/src/main.cpp:37-39):
  - `U8G2_LAYOUT_NORMAL` (default)
  - `U8G2_LAYOUT_ROTATE_180`
  - `U8G2_LAYOUT_MIRROR`
- Rendering: Double-buffered using `matrix_buffer[LCD_HEIGHT][LCD_WIDTH/8]` and `icon_buffer[ICON_NUM]`
- Display update flow: TamaLib calls `hal_update_screen()` → `displayTama()` → renders matrix and icons using U8g2 page buffer mode

## Deep Sleep (ESP32 Only)

When enabled via `ENABLE_DEEPSLEEP`:
- Timer-based wakeup every `DEEPSLEEP_INTERVAL` seconds
- Saves state before sleep
- Restores state after wakeup
- Reduces power consumption significantly
- Requires hardware support (ESP32 only, ESP8266 needs RST-D0 connection)

## Important Implementation Notes

- **Memory constraints**: Original TamaLib heavily optimized for Arduino UNO's 2KB RAM
- **ROM data**: Tamagotchi ROM embedded in [rom_12bit.h](firmware/Tamagotchi32/src/rom_12bit.h) as 12-bit data
- **Timing critical**: Emulation depends on accurate timestamp handling via `hal_get_timestamp()`, which returns `millis() * (1000 / SPEED_DIVIDER)` microseconds
- **State size**: Full `cpu_state_t` structure is ~1KB, fits in EEPROM
- **Frame rate**: Platform-dependent (ESP32: 8 fps, ATmega328: 3 fps) controlled by `TAMA_DISPLAY_FRAMERATE`
- **ESP32 tone generation**: Uses custom `esp32_tone()`/`esp32_noTone()` functions with LEDC (not standard `tone()`)
- **Button active level**: Buttons are active-low (`BUTTON_VOLTAGE_LEVEL_PRESSED=LOW`) requiring pull-up resistors

## Code Structure Reference

Key files to understand:
- [main.cpp](firmware/Tamagotchi32/src/main.cpp) - HAL implementation and platform-specific code
- [tamalib.c/h](firmware/Tamagotchi32/src/tamalib.c) - Main emulation coordinator
- [cpu.c/h](firmware/Tamagotchi32/src/cpu.c) - E0C6S46 CPU emulation
- [hw.c/h](firmware/Tamagotchi32/src/hw.c) - Hardware peripherals (display, buttons, sound)
- [hal.h](firmware/Tamagotchi32/src/hal.h) - HAL interface definition
- [savestate.cpp/h](firmware/Tamagotchi32/src/savestate.cpp) - EEPROM state management
- [platformio.ini](firmware/Tamagotchi32/platformio.ini) - Build configuration
