/*
 * ArduinoGotchi - A real Tamagotchi emulator for Arduino ESP32
 *
 * Copyright (C) 2022 Gary Kwok - Arduino Uno Implementation
 * Copyright (C) 2022 Marcel Ochsendorf - ESP32 Plattform Support
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 */

#ifdef M5CARDPUTER
#include "M5Cardputer.h"
#else
#include <U8g2lib.h>
#include <Wire.h>
#endif

#include "tamalib.h"
#include "hw.h"
#include "bitmaps.h"
#if defined(ENABLE_AUTO_SAVE_STATUS) || defined(ENABLE_LOAD_STATE_FROM_EEPROM)
#include "savestate.h"
#endif

#if defined(ESP32) && !defined(M5CARDPUTER)
#include "Tone32.h"
#endif

/***** Set display orientation, U8G2_MIRROR_VERTICAL is not supported *****/
#ifndef M5CARDPUTER
#define U8G2_LAYOUT_NORMAL
// #define U8G2_LAYOUT_ROTATE_180
// #define U8G2_LAYOUT_MIRROR
/**************************************************************************/

#ifdef U8G2_LAYOUT_NORMAL
U8G2_SSD1306_128X64_NONAME_2_HW_I2C display(U8G2_R0);
#endif

#ifdef U8G2_LAYOUT_ROTATE_180
U8G2_SSD1306_128X64_NONAME_2_HW_I2C display(U8G2_R2);
#endif

#ifdef U8G2_LAYOUT_MIRROR
U8G2_SSD1306_128X64_NONAME_2_HW_I2C display(U8G2_MIRROR);
#endif
#endif // M5CARDPUTER

#ifdef M5CARDPUTER
// M5Cardputer uses keyboard instead of buttons
// Define keys for button mapping (bottom row arrow keys)
#define KEY_BTN_L ','  // Left button mapped to ',' key (left arrow)
#define KEY_BTN_M '.'  // Middle button mapped to '.' key (down arrow)
#define KEY_BTN_R '/'  // Right button mapped to '/' key (right arrow)
// PIN_BUZZER defined in platformio.ini
#define BUZZER_CHANNEL 0
#define TONE_CHANNEL 15
#elif defined(ESP32)
#define PIN_BTN_L 18
#define PIN_BTN_M 19
#define PIN_BTN_R 23
#define PIN_BUZZER 15
#define BUZZER_CHANNEL 0
#define TONE_CHANNEL 15
#elif defined(ESP8266)
#define PIN_BTN_L 12
#define PIN_BTN_M 13
#define PIN_BTN_R 15
#define PIN_BUZZER 2
#else
#define PIN_BTN_L 2
#define PIN_BTN_M 3
#define PIN_BTN_R 4
#define PIN_BUZZER 9
#endif

#if defined(ESP32) || defined(M5CARDPUTER)
void esp32_noTone(uint8_t pin, uint8_t channel)
{
  ledcDetachPin(pin);
  ledcWrite(channel, 0);
}

void esp32_tone(uint8_t pin, unsigned int frequency, unsigned long duration, uint8_t channel)
{
  if (!ledcRead(channel))
  {
    ledcAttachPin(pin, channel);
  }

  ledcWriteTone(channel, frequency);
}
#endif

void displayTama();
void enter_deepsleep(int _ms);
static timestamp_t hal_get_timestamp(void);

/**** TamaLib Specific Variables ****/
static uint16_t current_freq = 0;
static bool_t matrix_buffer[LCD_HEIGHT][LCD_WIDTH / 8] = {{0}};
// static byte runOnceBool = 0;
static bool_t icon_buffer[ICON_NUM] = {0};
static cpu_state_t cpuState;
static unsigned long lastSaveTimestamp = 0;
static long last_interaction = 0;
/************************************/

static void hal_halt(void)
{
  // Serial.println("Halt!");
}

static void hal_log(log_level_t level, char *buff, ...)
{
  Serial.println(buff);
}

static void hal_sleep_until(timestamp_t ts)
{
  int32_t remaining = (int32_t)(ts - hal_get_timestamp());
  if (remaining > 0)
  {
#ifdef ENABLE_DEEPSLEEP
    enter_deepsleep(remaining);
#endif
  }
}

static timestamp_t hal_get_timestamp(void)
{
  return millis() * (1000 / SPEED_DIVIDER);
}

static void hal_update_screen(void)
{
#ifdef M5CARDPUTER
  static unsigned long lastPrint = 0;
  if (millis() - lastPrint > 5000) {
    Serial.println("Display update");
    lastPrint = millis();
  }
#endif
  displayTama();
}

static void hal_set_lcd_matrix(u8_t x, u8_t y, bool_t val)
{
  uint8_t mask;
  if (val)
  {
    mask = 0b10000000 >> (x % 8);
    matrix_buffer[y][x / 8] = matrix_buffer[y][x / 8] | mask;
  }
  else
  {
    mask = 0b01111111;
    for (byte i = 0; i < (x % 8); i++)
    {
      mask = (mask >> 1) | 0b10000000;
    }
    matrix_buffer[y][x / 8] = matrix_buffer[y][x / 8] & mask;
  }
}

static void hal_set_lcd_icon(u8_t icon, bool_t val)
{
  icon_buffer[icon] = val;
}

static void hal_set_frequency(u32_t freq)
{
  current_freq = freq;
}

static void hal_play_frequency(bool_t en)
{
#ifdef ENABLE_TAMA_SOUND
  if (en)
  {

#if defined(ESP32)
    esp32_tone(PIN_BUZZER, current_freq, 500, BUZZER_CHANNEL);
#else
    tone(PIN_BUZZER, current_freq);
#endif
  }
  else
  {
#if defined(ESP32)
    esp32_noTone(PIN_BUZZER, BUZZER_CHANNEL);
#else
    noTone(PIN_BUZZER);
#ifdef ENABLE_TAMA_SOUND_ACTIVE_LOW
    digitalWrite(PIN_BUZZER, HIGH);
#endif
#endif
  }
#endif
}

static bool_t button4state = 0;

static int hal_handler(void)
{
#ifdef ENABLE_SERIAL_DEBUG_INPUT
  if (Serial.available() > 0)
  {
    int incomingByte = Serial.read();
    Serial.println(incomingByte, DEC);
    if (incomingByte == 49)
    {
      hw_set_button(BTN_LEFT, BTN_STATE_PRESSED);
    }
    else if (incomingByte == 50)
    {
      hw_set_button(BTN_LEFT, BTN_STATE_RELEASED);
    }
    else if (incomingByte == 51)
    {
      hw_set_button(BTN_MIDDLE, BTN_STATE_PRESSED);
    }
    else if (incomingByte == 52)
    {
      hw_set_button(BTN_MIDDLE, BTN_STATE_RELEASED);
    }
    else if (incomingByte == 53)
    {
      hw_set_button(BTN_RIGHT, BTN_STATE_PRESSED);
    }
    else if (incomingByte == 54)
    {
      hw_set_button(BTN_RIGHT, BTN_STATE_RELEASED);
    }
  }
#endif

#ifdef M5CARDPUTER
  // M5Cardputer keyboard handling - direct pass-through
  M5Cardputer.update();

  // Check key states directly
  bool leftPressed = M5Cardputer.Keyboard.isKeyPressed(KEY_BTN_L);
  bool middlePressed = M5Cardputer.Keyboard.isKeyPressed(KEY_BTN_M);
  bool rightPressed = M5Cardputer.Keyboard.isKeyPressed(KEY_BTN_R);

  // Debug output
  static bool lastLeft = false;
  static bool lastMiddle = false;
  static bool lastRight = false;

  if (leftPressed != lastLeft) {
    Serial.printf("LEFT: %s\n", leftPressed ? "PRESSED" : "RELEASED");
    lastLeft = leftPressed;
  }
  if (middlePressed != lastMiddle) {
    Serial.printf("MIDDLE: %s\n", middlePressed ? "PRESSED" : "RELEASED");
    lastMiddle = middlePressed;
  }
  if (rightPressed != lastRight) {
    Serial.printf("RIGHT: %s\n", rightPressed ? "PRESSED" : "RELEASED");
    lastRight = rightPressed;
  }

  // Set button states directly
  hw_set_button(BTN_LEFT, leftPressed ? BTN_STATE_PRESSED : BTN_STATE_RELEASED);
  hw_set_button(BTN_MIDDLE, middlePressed ? BTN_STATE_PRESSED : BTN_STATE_RELEASED);
  hw_set_button(BTN_RIGHT, rightPressed ? BTN_STATE_PRESSED : BTN_STATE_RELEASED);
#else
  if (digitalRead(PIN_BTN_L) == BUTTON_VOLTAGE_LEVEL_PRESSED)
  {
    hw_set_button(BTN_LEFT, BTN_STATE_PRESSED);
  }
  else
  {
    hw_set_button(BTN_LEFT, BTN_STATE_RELEASED);
  }

  if (digitalRead(PIN_BTN_M) == BUTTON_VOLTAGE_LEVEL_PRESSED)
  {
    hw_set_button(BTN_MIDDLE, BTN_STATE_PRESSED);
  }
  else
  {
    hw_set_button(BTN_MIDDLE, BTN_STATE_RELEASED);
  }

  if (digitalRead(PIN_BTN_R) == BUTTON_VOLTAGE_LEVEL_PRESSED)
  {
    hw_set_button(BTN_RIGHT, BTN_STATE_PRESSED);
  }
  else
  {
    hw_set_button(BTN_RIGHT, BTN_STATE_RELEASED);
  }
#endif
  return 0;
}

static hal_t hal = {
    .halt = &hal_halt,
    .log = &hal_log,
    .sleep_until = &hal_sleep_until,
    .get_timestamp = &hal_get_timestamp,
    .update_screen = &hal_update_screen,
    .set_lcd_matrix = &hal_set_lcd_matrix,
    .set_lcd_icon = &hal_set_lcd_icon,
    .set_frequency = &hal_set_frequency,
    .play_frequency = &hal_play_frequency,
    .handler = &hal_handler,
};

#ifdef M5CARDPUTER
// M5GFX-based rendering functions
void drawTriangle_M5(uint8_t x, uint8_t y)
{
  M5Cardputer.Display.drawLine(x + 1, y + 1, x + 5, y + 1, TFT_WHITE);
  M5Cardputer.Display.drawLine(x + 2, y + 2, x + 4, y + 2, TFT_WHITE);
  M5Cardputer.Display.drawLine(x + 3, y + 3, x + 3, y + 3, TFT_WHITE);
}

void drawTamaRow_M5(uint8_t tamaLCD_y, uint8_t ActualLCD_y, uint8_t thick, uint8_t scale)
{
  uint8_t i;
  for (i = 0; i < LCD_WIDTH; i++)
  {
    uint8_t mask = 0b10000000;
    mask = mask >> (i % 8);
    if ((matrix_buffer[tamaLCD_y][i / 8] & mask) != 0)
    {
      M5Cardputer.Display.fillRect(i * scale + 32, ActualLCD_y, scale - 1, thick, TFT_WHITE);
    }
  }
}

void drawTamaSelection_M5(uint8_t y, uint8_t scale)
{
  uint8_t i;
  for (i = 0; i < 7; i++)
  {
    if (icon_buffer[i])
      drawTriangle_M5(i * 16 * scale / 3 + 5 + 32, y);
    // Draw icon bitmaps scaled
    for (uint8_t by = 0; by < 9; by++) {
      for (uint8_t bx = 0; bx < 16; bx++) {
        if (bitmaps[i * 18 + by * 2 + bx / 8] & (0x80 >> (bx % 8))) {
          M5Cardputer.Display.fillRect(i * 16 * scale / 3 + bx * scale / 3 + 4 + 32,
                                       y + 6 + by * scale / 3,
                                       scale / 3, scale / 3, TFT_WHITE);
        }
      }
    }
  }
  if (icon_buffer[7])
  {
    drawTriangle_M5(7 * 16 * scale / 3 + 5 + 32, y);
    for (uint8_t by = 0; by < 9; by++) {
      for (uint8_t bx = 0; bx < 16; bx++) {
        if (bitmaps[7 * 18 + by * 2 + bx / 8] & (0x80 >> (bx % 8))) {
          M5Cardputer.Display.fillRect(7 * 16 * scale / 3 + bx * scale / 3 + 4 + 32,
                                       y + 6 + by * scale / 3,
                                       scale / 3, scale / 3, TFT_WHITE);
        }
      }
    }
  }
}

void displayTama_M5()
{
  uint8_t j;
  uint8_t scale = 3; // 3x scaling for 96x48 display area (fits in 240x135)

  M5Cardputer.Display.fillScreen(TFT_BLACK);

  // Draw the matrix buffer
  for (j = 0; j < LCD_HEIGHT; j++)
  {
    drawTamaRow_M5(j, j * scale, scale - 1, scale);
  }

  // Draw the icon selection bar
  drawTamaSelection_M5(LCD_HEIGHT * scale + 10, scale);
}
#else
// Original U8g2-based rendering functions
void drawTriangle(uint8_t x, uint8_t y)
{
  // display.drawLine(x,y,x+6,y);
  display.drawLine(x + 1, y + 1, x + 5, y + 1);
  display.drawLine(x + 2, y + 2, x + 4, y + 2);
  display.drawLine(x + 3, y + 3, x + 3, y + 3);
}
#endif

#ifndef M5CARDPUTER
void drawTamaRow(uint8_t tamaLCD_y, uint8_t ActualLCD_y, uint8_t thick)
{
  uint8_t i;
  for (i = 0; i < LCD_WIDTH; i++)
  {
    uint8_t mask = 0b10000000;
    mask = mask >> (i % 8);
    if ((matrix_buffer[tamaLCD_y][i / 8] & mask) != 0)
    {
      display.drawBox(i + i + i + 16, ActualLCD_y, 2, thick);
    }
  }
}

void drawTamaSelection(uint8_t y)
{
  uint8_t i;
  for (i = 0; i < 7; i++)
  {
    if (icon_buffer[i])
      drawTriangle(i * 16 + 5, y);
    display.drawXBMP(i * 16 + 4, y + 6, 16, 9, bitmaps + i * 18);
  }
  if (icon_buffer[7])
  {
    drawTriangle(7 * 16 + 5, y);
    display.drawXBMP(7 * 16 + 4, y + 6, 16, 9, bitmaps + 7 * 18);
  }
}
#endif

void displayTama()
{
#ifdef M5CARDPUTER
  displayTama_M5();
#else
  uint8_t j;
  display.firstPage();
#ifdef U8G2_LAYOUT_ROTATE_180
  drawTamaSelection(49);
  display.nextPage();

  for (j = 11; j < LCD_HEIGHT; j++)
  {
    drawTamaRow(j, j + j + j, 2);
  }
  display.nextPage();

  for (j = 5; j <= 10; j++)
  {
    if (j == 5)
    {
      drawTamaRow(j, j + j + j + 1, 1);
    }
    else
    {
      drawTamaRow(j, j + j + j, 2);
    }
  }
  display.nextPage();

  for (j = 0; j <= 5; j++)
  {
    if (j == 5)
    {
      drawTamaRow(j, j + j + j, 1);
    }
    else
    {
      drawTamaRow(j, j + j + j, 2);
    }
  }
  display.nextPage();
#else
  for (j = 0; j < LCD_HEIGHT; j++)
  {
    if (j != 5)
      drawTamaRow(j, j + j + j, 2);
    if (j == 5)
    {
      drawTamaRow(j, j + j + j, 1);
      display.nextPage();
      drawTamaRow(j, j + j + j + 1, 1);
    }
    if (j == 10)
      display.nextPage();
  }
  display.nextPage();
  drawTamaSelection(49);
  display.nextPage();
#endif
#endif // M5CARDPUTER
}

#ifdef ENABLE_DUMP_STATE_TO_SERIAL_WHEN_START
void dumpStateToSerial()
{
  uint16_t i, count = 0;
  char tmp[10];
  cpu_get_state(&cpuState);
  u4_t *memTemp = cpuState.memory;
  uint8_t *cpuS = (uint8_t *)&cpuState;

  Serial.println("");
  Serial.println("static const uint8_t hardcodedState[] PROGMEM = {");
  for (i = 0; i < sizeof(cpu_state_t); i++, count++)
  {
    sprintf(tmp, "0x%02X,", cpuS[i]);
    Serial.print(tmp);
    if ((count % 16) == 15)
      Serial.println("");
  }
  for (i = 0; i < MEMORY_SIZE; i++, count++)
  {
    sprintf(tmp, "0x%02X,", memTemp[i]);
    Serial.print(tmp);
    if ((count % 16) == 15)
      Serial.println("");
  }
  Serial.println("};");
  /*
    Serial.println("");
    Serial.println("static const uint8_t bitmaps[] PROGMEM = {");
    for(i=0;i<144;i++) {
      sprintf(tmp, "0x%02X,", bitmaps_raw[i]);
      Serial.print(tmp);
      if ((i % 18)==17) Serial.println("");
    }
    Serial.println("};");  */
}
#endif

uint8_t reverseBits(uint8_t num)
{
  uint8_t reverse_num = 0;
  uint8_t i;
  for (i = 0; i < 8; i++)
  {
    if ((num & (1 << i)))
      reverse_num |= 1 << ((8 - 1) - i);
  }
  return reverse_num;
}

void setup()
{
#ifdef M5CARDPUTER
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);
  M5Cardputer.Display.setRotation(1); // Landscape mode
  M5Cardputer.Display.setTextSize(1);
  M5Cardputer.Display.fillScreen(TFT_BLACK);

  // Initialize buzzer pin
  ledcSetup(BUZZER_CHANNEL, 1000, 8);
  ledcAttachPin(PIN_BUZZER, BUZZER_CHANNEL);

  Serial.begin(SERIAL_BAUD);
#else
  Serial.begin(SERIAL_BAUD);

  pinMode(PIN_BTN_L, INPUT);
  pinMode(PIN_BTN_M, INPUT);
  pinMode(PIN_BTN_R, INPUT);

#if defined(ESP32)
  ledcSetup(BUZZER_CHANNEL, NOTE_C4, 8);
#endif

  display.begin();
#endif

  tamalib_register_hal(&hal);
  tamalib_set_framerate(TAMA_DISPLAY_FRAMERATE);
  tamalib_init(1000000);

#if defined(ENABLE_AUTO_SAVE_STATUS) || defined(ENABLE_LOAD_STATE_FROM_EEPROM)
  initEEPROM();
#endif

#ifdef ENABLE_LOAD_STATE_FROM_EEPROM
  if (validEEPROM())
  {
    loadStateFromEEPROM(&cpuState);
  }
  else
  {
    Serial.println(F("No magic number in state, skipping state restore"));
  }
#elif ENABLE_LOAD_HARCODED_STATE_WHEN_START
  loadHardcodedState();
#endif

#ifdef ENABLE_DUMP_STATE_TO_SERIAL_WHEN_START
  dumpStateToSerial();
#endif
}

uint32_t right_long_press_started = 0;

void upload_state()
{
}

void enter_deepsleep(int _ms)
{
#ifndef ENABLE_DEEPSLEEP
  return;
#endif
  // save CURRENT STATE
  saveStateToEEPROM(&cpuState);

  //DISABLE DISPLAY
#ifdef M5CARDPUTER
  M5Cardputer.Display.fillScreen(TFT_BLACK);
  M5Cardputer.Display.sleep();
#else
  display.clear();
#endif

  // ENTER DEEPSLEEP
#if defined(ESP32) || defined(M5CARDPUTER)
  esp_sleep_enable_timer_wakeup(_ms * 1000);
  esp_deep_sleep_start();
#elif defined(ESP8266)
  ESP.deepSleep(_ms * 1000);
  yield();
#endif
}

void loop()
{
#ifdef M5CARDPUTER
  // Update M5Cardputer including keyboard for long-press detection
  M5Cardputer.update();
#endif

  tamalib_mainloop_step_by_step();
#ifdef ENABLE_AUTO_SAVE_STATUS
  if ((millis() - lastSaveTimestamp) > (AUTO_SAVE_MINUTES * 60 * 1000))
  {
    lastSaveTimestamp = millis();
    saveStateToEEPROM(&cpuState);
  }

#ifdef M5CARDPUTER
  // M5Cardputer keyboard long-press handling (update() called at loop start)
  if (M5Cardputer.Keyboard.isKeyPressed(KEY_BTN_M))
  {
    if (millis() - right_long_press_started > AUTO_SAVE_MINUTES * 1000)
    {
      eraseStateFromEEPROM();
      ESP.restart();
    }
  }
  else if (M5Cardputer.Keyboard.isKeyPressed(KEY_BTN_R))
  {
    if (millis() - right_long_press_started > AUTO_SAVE_MINUTES * 1000)
    {
      upload_state();
    }
  }
  else if (M5Cardputer.Keyboard.isKeyPressed(KEY_BTN_L))
  {
    if (millis() - right_long_press_started > AUTO_SAVE_MINUTES * 1000)
    {
      enter_deepsleep(DEEPSLEEP_INTERVAL * 1000);
    }
  }
  else
  {
    right_long_press_started = millis();
  }
#else
  // GPIO button long-press handling
  if (digitalRead(PIN_BTN_M) == BUTTON_VOLTAGE_LEVEL_PRESSED)
  {
    if (millis() - right_long_press_started > AUTO_SAVE_MINUTES * 1000)
    {
      eraseStateFromEEPROM();
#if defined(ESP8266) || defined(ESP32)
      ESP.restart();
#endif
    }
  }
  else if (digitalRead(PIN_BTN_R) == BUTTON_VOLTAGE_LEVEL_PRESSED)
  {
    if (millis() - right_long_press_started > AUTO_SAVE_MINUTES * 1000)
    {
#if defined(ESP8266) || defined(ESP32)
      upload_state();
#endif
    }
  }
  else if (digitalRead(PIN_BTN_L) == BUTTON_VOLTAGE_LEVEL_PRESSED)
  {
    if (millis() - right_long_press_started > AUTO_SAVE_MINUTES * 1000)
    {
      enter_deepsleep(DEEPSLEEP_INTERVAL * 1000);
    }
  }
  else
  {
    right_long_press_started = millis();
  }
#endif // M5CARDPUTER
#endif // ENABLE_AUTO_SAVE_STATUS
}