# Build Instructions for Tamagotchi ESP32

## Prerequisites

### Option 1: VS Code with PlatformIO Extension (Recommended)

1. Install [Visual Studio Code](https://code.visualstudio.com/)
2. Install the [PlatformIO IDE extension](https://marketplace.visualstudio.com/items?itemName=platformio.platformio-ide)
3. Restart VS Code

### Option 2: PlatformIO Core CLI

1. Install Python 3.6 or later from [python.org](https://www.python.org/downloads/)
2. Install PlatformIO Core:
   ```bash
   pip install -U platformio
   ```

## Building the Project

### Using VS Code + PlatformIO Extension

1. Open VS Code
2. Click `File` → `Open Folder`
3. Navigate to and open: `f:\Coding\New folder (2)\TamagotchiESP32\firmware\Tamagotchi32`
4. Wait for PlatformIO to initialize (bottom toolbar will appear)
5. Click the **checkmark icon** (✓) in the bottom toolbar to build
6. Or press `Ctrl+Alt+B`

### Using PlatformIO CLI

```bash
cd "f:\Coding\New folder (2)\TamagotchiESP32\firmware\Tamagotchi32"

# Build for ESP32 (default)
pio run -e esp32

# Build for ESP8266
pio run -e esp8266

# Build for Arduino Nano
pio run -e nanoatmega328
```

## Uploading to Device

### Using VS Code
1. Connect your ESP32 via USB
2. Click the **right arrow icon** (→) in the bottom toolbar
3. Or press `Ctrl+Alt+U`

### Using CLI
```bash
# Upload to ESP32
pio run -e esp32 -t upload

# Upload and monitor serial output
pio run -e esp32 -t upload -t monitor
```

## Running in Wokwi Simulator

### Prerequisites
- Install [Wokwi for VS Code](https://marketplace.visualstudio.com/items?itemName=wokwi.wokwi-vscode) extension

### Steps
1. Build the project first (see above)
2. Press `F1` in VS Code
3. Type and select: `Wokwi: Start Simulator`
4. The simulator will open with your circuit

## Build Outputs

After building, firmware files will be in:
- `.pio/build/esp32/firmware.bin` - Binary firmware
- `.pio/build/esp32/firmware.elf` - ELF file (for debugging/Wokwi)

## Fixed Issues

✅ Fixed `#ifndef` missing condition in `enter_deepsleep()`
✅ Fixed nested preprocessor directives for pin definitions
✅ Fixed `PIN_BT_L` typo → `PIN_BTN_L`
✅ Fixed missing closing brace in `loop()` function

## Circuit Configuration

The project is configured for:
- **Display**: SSD1306 OLED (128x64) on I2C pins D21 (SDA) and D22 (SCL)
- **Buttons**: D18 (Left), D19 (Middle), D23 (Right)
- **Buzzer**: D15
- **Power**: 3.3V and GND

## Troubleshooting

### "Command not found: pio"
Install PlatformIO Core or use the VS Code extension instead.

### "Upload failed"
- Check USB cable connection
- Ensure correct COM port is selected
- Try holding BOOT button while uploading (some ESP32 boards)

### Build errors
- Clean the build: `pio run -t clean`
- Delete `.pio` folder and rebuild
- Check that all dependencies are installed
