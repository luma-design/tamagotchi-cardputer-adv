# Build Instructions for M5Stack Cardputer

## Quick Start

### 1. Build in VS Code (Recommended)
1. Open PlatformIO sidebar (alien icon)
2. Expand **"m5cardputer"** environment
3. Click **"Build"** or press `Ctrl+Alt+B`
4. Click **"Upload"** to flash your device

### 2. Build via Command Line
```bash
cd firmware/Tamagotchi32
pio run -e m5cardputer           # Build
pio run -e m5cardputer -t upload # Upload to device
```

## M5Stack Cardputer Controls

### Button Mapping
The Tamagotchi has 3 buttons. On the M5Stack Cardputer keyboard (bottom row arrow keys):
- **, key** (comma) = Left button / Left arrow
- **. key** (period) = Middle button / Down arrow
- **/ key** (slash) = Right button / Right arrow

### Long Press Actions (Hold for 2 seconds)
- **Hold . (period/down arrow)** = Reset Tamagotchi (erase save & restart)
- **Hold / (slash/right arrow)** = Upload state (placeholder)
- **Hold , (comma/left arrow)** = Enter deep sleep mode

## Hardware Configuration

### Display
- **Type**: ST7789 TFT LCD (240x135 pixels)
- **Scaling**: 3x upscale from 32x16 Tamagotchi screen
- **Framerate**: 4 fps (slower, authentic Tamagotchi speed)

### Audio
- **Buzzer Pin**: GPIO10
- **Method**: ESP32-S3 LEDC PWM

### Processor
- **MCU**: ESP32-S3 (via M5StampS3)
- **Speed**: 240 MHz
- **Deep Sleep**: Supported (10 minute intervals)
- **Clock Fix**: CPU_SPEED_RATIO=12 + TICK_SCALE_DIVIDER=12 for accurate timing

## Customization

### Change Key Mapping
Edit [src/main.cpp](firmware/Tamagotchi32/src/main.cpp:63-65):
```cpp
#define KEY_BTN_L ','  // Left arrow key (comma)
#define KEY_BTN_M '.'  // Down arrow key (period)
#define KEY_BTN_R '/'  // Right arrow key (slash)
// Try 'a', 's', 'd' or '1', '2', '3' for different keys
```

### Adjust Display Scale
Edit [src/main.cpp](firmware/Tamagotchi32/src/main.cpp:362):
```cpp
uint8_t scale = 3;  // Try 4 or 5 for larger display
```

### Change Buzzer Pin
Edit [platformio.ini](firmware/Tamagotchi32/platformio.ini:87):
```ini
-D PIN_BUZZER=10  # Try GPIO12, GPIO17, or GPIO18
```

### Adjust Framerate
Edit [platformio.ini](firmware/Tamagotchi32/platformio.ini:86):
```ini
-D TAMA_DISPLAY_FRAMERATE=4  # Try 8, 15, or 30 for faster updates
```

## Build Warnings (Safe to Ignore)

You may see warnings about redefined macros:
- `SCREEN_WIDTH redefined` - Normal when overriding defaults
- `SCREEN_HEIGHT redefined` - Normal when overriding defaults
- `TAMA_DISPLAY_FRAMERATE redefined` - Normal when overriding defaults

These warnings are expected and do not affect functionality.

## Troubleshooting

### Keys Not Responding
- Make sure `M5Cardputer.update()` is called in both `hal_handler()` and `loop()`
- Check serial monitor for debug output

### Display Not Working
- Verify M5Unified/M5GFX/M5Cardputer libraries installed correctly
- Check display rotation is set to landscape (rotation 1)

### No Sound
- Try different GPIO pins (avoid GPIO1-2, GPIO3-15, GPIO33-38, GPIO43, GPIO46)
- Verify ENABLE_TAMA_SOUND is defined in build flags

### Upload Failed
- Ensure USB-C cable is data-capable (not charge-only)
- Hold BOOT button (G0) while uploading if needed
- Try different upload speeds in platformio.ini

## State Persistence

- **Auto-save**: Every 2 minutes to EEPROM
- **Save on deep sleep**: State saved before entering sleep
- **Load on boot**: Automatically restores last saved state

## Serial Debug

Serial commands still work (74880 baud):
- `1` = Press Left button
- `2` = Release Left button
- `3` = Press Middle button
- `4` = Release Middle button
- `5` = Press Right button
- `6` = Release Right button
