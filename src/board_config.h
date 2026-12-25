// LOLIN / WEMOS S3 Mini Pro  (ESP32-S3FH4R2: 4 MB flash, 2 MB PSRAM, 0.85" 128x128 LCD)
// Pins checked on the hardware.
#pragma once

// ---- LCD (SPI) --------------------------------------------------------------------------
#define LCD_SCLK   40
#define LCD_MOSI   38
#define LCD_CS     35
#define LCD_DC     36
#define LCD_RST    34
#define LCD_BL     33          // backlight, HIGH = on
#define LCD_SPI_HZ 40000000    // 40 MHz is the safe start

// Panel window offset inside the controller's GRAM, and scan direction.
// If the picture is shifted by a pixel or two, or has a stripe on one edge: change LCD_X_OFF / LCD_Y_OFF.
// If it is mirrored or upside-down: change LCD_MADCTL (0x00 normal, 0x40 mirror X, 0x80 mirror Y, 0xC0 both = 180 deg).
// If red and blue are swapped: use 0xC8 (adds the BGR bit).
#define LCD_X_OFF   2
#define LCD_Y_OFF   1
#define LCD_MADCTL  0xC8
#define LCD_INVERT  1          // this panel needs colour inversion ON

// ---- user buttons (active low) ----------------------------------------------------------
#define BTN_LEFT    0
#define BTN_MIDDLE  47
#define BTN_RIGHT   48

// ---- RGB LED (WS2812): data pin, and a pin that must be HIGH to power it -----------------
#define LED_DATA    8
#define LED_POWER   7
#define LED_LEVEL   0.12f      // 0..1 brightness scale for the mood colour

// ---- behaviour ---------------------------------------------------------------------------
#define FRAME_MS          33   // frame cap (about 30 fps)
#define AUTOPILOT_RESUME  45000 // ms of quiet after a button press before autopilot resumes
