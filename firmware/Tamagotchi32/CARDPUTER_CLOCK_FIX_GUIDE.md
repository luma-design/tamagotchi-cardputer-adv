# CardPuter Clock Speed Fix Guide

## Problem Description
The M5Stack CardPuter build of the Tamagotchi P1 emulator runs with the internal game clock running 12x too fast. This causes the Tamagotchi to age, get hungry, and require attention 12x faster than it should, making the game unplayable.

## Root Cause Analysis

### The Issue
The emulator uses a `tick_counter` that accumulates CPU instruction cycles. When this counter reaches certain thresholds (32,768 ticks for 1 second), timer interrupts fire to advance the game's internal clock.

The problem occurs because:
1. The CPU emulation loop runs as fast as possible when `CPU_SPEED_RATIO=0`
2. Instructions execute extremely quickly on the ESP32
3. The `tick_counter` accumulates 32,768 ticks in approximately 1/12th of a second instead of 1 second
4. This causes the 1Hz timer interrupt (which controls aging, hunger, etc.) to fire 12x too often

### Why It Affects CardPuter Specifically
The ESP32-S3 in the CardPuter is significantly faster than other supported platforms, causing the tick accumulation to be disproportionately fast compared to real-time.

## Solution Overview

The fix requires TWO changes working together:

1. **CPU_SPEED_RATIO=12**: Slows down CPU execution to maintain proper framerate and screen updates
2. **TICK_SCALE_DIVIDER=12**: Scales down tick accumulation to fix the internal game clock

## Implementation Steps

### Step 1: Make CPU_SPEED_RATIO Configurable

**File:** `src/cpu.c`
**Location:** Around line 31

**Change:**
```cpp
// BEFORE:
#define CPU_SPEED_RATIO      0
#define TICK_FREQUENCY        32768 // Hz

// AFTER:
#ifndef CPU_SPEED_RATIO
#define CPU_SPEED_RATIO      0
#endif
#define TICK_FREQUENCY        32768 // Hz
```

**Explanation:** This allows CPU_SPEED_RATIO to be overridden via compile-time defines in platformio.ini, while maintaining the default value of 0 for other platforms.

### Step 2: Implement Tick Scaling

**File:** `src/cpu.c`
**Location:** In the `wait_for_cycles()` function (around line 1800-1815)

**Change:**
```cpp
// BEFORE:
static timestamp_t wait_for_cycles(timestamp_t since, u8_t cycles) {
  timestamp_t deadline;

  tick_counter += cycles;

  if (CPU_SPEED_RATIO == 0) {
    /* Emulation will be as fast as possible */
    return g_hal->get_timestamp();
  }

  deadline = since + (cycles * ts_freq)/(TICK_FREQUENCY * CPU_SPEED_RATIO);
  g_hal->sleep_until(deadline);

  return deadline;
}

// AFTER:
static timestamp_t wait_for_cycles(timestamp_t since, u8_t cycles) {
  timestamp_t deadline;

#ifdef TICK_SCALE_DIVIDER
  /* Scale down tick accumulation for platforms that run too fast */
  tick_counter += cycles / TICK_SCALE_DIVIDER;
#else
  tick_counter += cycles;
#endif

  if (CPU_SPEED_RATIO == 0) {
    /* Emulation will be as fast as possible */
    return g_hal->get_timestamp();
  }

  deadline = since + (cycles * ts_freq)/(TICK_FREQUENCY * CPU_SPEED_RATIO);
  g_hal->sleep_until(deadline);

  return deadline;
}
```

**Explanation:**
- When `TICK_SCALE_DIVIDER` is defined, each instruction's cycles are divided by that value before adding to `tick_counter`
- This slows down tick accumulation without affecting actual CPU execution speed
- Integer division is used (e.g., 6 cycles / 12 = 0, 12 cycles / 12 = 1)
- Over time, this averages out to accumulating ticks at 1/12th the normal rate

### Step 3: Configure CardPuter Build

**File:** `platformio.ini`
**Location:** In the `[env:m5stack-cardputer]` section (around line 85-90)

**Change:**
```ini
# BEFORE:
	-D ENABLE_SERIAL_DEBUG_INPUT
	-D BUTTON_VOLTAGE_LEVEL_PRESSED=LOW
	-D SPEED_DIVIDER=1
	-D DEEPSLEEP_INTERVAL=600

# AFTER:
	-D ENABLE_SERIAL_DEBUG_INPUT
	-D BUTTON_VOLTAGE_LEVEL_PRESSED=LOW
	-D SPEED_DIVIDER=1
	-D CPU_SPEED_RATIO=12
	-D TICK_SCALE_DIVIDER=12
	-D DEEPSLEEP_INTERVAL=600
```

**Explanation:**
- `CPU_SPEED_RATIO=12`: Enables timing control in the emulation loop, adding delays to maintain proper execution speed
- `TICK_SCALE_DIVIDER=12`: Divides tick accumulation by 12 to compensate for the 12x speed issue

## How the Fix Works

### CPU_SPEED_RATIO=12
When set to a non-zero value, the emulator calculates a deadline timestamp for each instruction based on how many cycles it should take:

```cpp
deadline = since + (cycles * ts_freq)/(TICK_FREQUENCY * CPU_SPEED_RATIO);
```

With `CPU_SPEED_RATIO=12`, this creates delays that:
- Maintain smooth framerate (screen updates at correct speed)
- Prevent the emulator from running flat-out at maximum speed
- Keep the overall execution timing reasonable

### TICK_SCALE_DIVIDER=12
This divides the tick accumulation rate:

```cpp
tick_counter += cycles / TICK_SCALE_DIVIDER;
```

**Example:**
- Normal: 10 instructions × 6 cycles = 60 ticks accumulated
- With divider: 10 instructions × 6 cycles / 12 = 5 ticks accumulated

This means:
- The 1Hz timer (32,768 ticks) now takes ~12 seconds of instructions instead of ~1 second
- But with `CPU_SPEED_RATIO=12` slowing execution, those 12 seconds of instructions take ~1 real-time second
- Result: The internal clock runs at correct real-time speed

## Why Both Are Needed

- **CPU_SPEED_RATIO alone**: Slows framerate and execution but ticks still accumulate too fast
- **TICK_SCALE_DIVIDER alone**: Slows internal clock but framerate becomes sluggish
- **Both together**: Proper framerate AND correct internal clock speed

## Verification

After applying the fix, verify:
1. ✅ Screen updates smoothly at ~8 FPS (TAMA_DISPLAY_FRAMERATE)
2. ✅ Buttons respond correctly (left/middle/right with ,/./keys)
3. ✅ Internal clock runs at normal speed (Tamagotchi ages at correct rate)
4. ✅ Hunger, happiness, and other timers progress normally

## Troubleshooting

### Buttons Don't Work
- Ensure `TICK_SCALE_DIVIDER` uses integer division (`cycles / TICK_SCALE_DIVIDER`)
- Do NOT use a fractional accumulator approach as it can break interrupt timing
- Button inputs use hardware interrupts that fire independently of tick timing

### Still Running Too Fast/Slow
- Adjust both values proportionally (e.g., 10 for both if 12 is too much)
- The ratio between CPU_SPEED_RATIO and TICK_SCALE_DIVIDER should be 1:1
- Test different values: 6, 8, 10, 12, 15, etc.

### Boot Loop
- If using `CPU_SPEED_RATIO=1`, it may cause boot loops on CardPuter
- Higher values (12+) provide more stable timing
- The ESP32 needs sufficient delay between operations

## Additional Notes

- This fix is CardPuter-specific and should NOT be applied to other platforms
- Other environments (ESP32, Arduino, etc.) work fine with default settings
- The `#ifdef` guards ensure the fix only applies when explicitly enabled
- SPEED_DIVIDER=1 should remain unchanged (controls a different aspect of timing)

## Summary of Files Changed

1. **src/cpu.c**:
   - Made CPU_SPEED_RATIO configurable
   - Added TICK_SCALE_DIVIDER logic to wait_for_cycles()

2. **platformio.ini**:
   - Added CPU_SPEED_RATIO=12 to CardPuter build flags
   - Added TICK_SCALE_DIVIDER=12 to CardPuter build flags

Total lines changed: ~10 lines across 2 files

## Credits

This fix addresses the inherent timing mismatch between the original Tamagotchi hardware (which ran at a specific clock speed) and the much faster ESP32-S3 processor in the M5Stack CardPuter.
