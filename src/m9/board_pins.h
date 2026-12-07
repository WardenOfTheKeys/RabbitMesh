// Elecrow ThinkNode M9 pin map.
//
// Taken from the two firmwares that run on real M9s: MeshCore's thinknode_m9 variant
// (MIT) and Meshtastic's ELECROW-ThinkNode-M9 variant (GPL-3.0). Where they disagree,
// the note says which one is followed. Not yet run on an M9 by this project.

#pragma once

#define BOARD_NAME     "ThinkNode M9"

// ---- What this board has. Shared code checks these, never the board name. ----
#define SCREEN_W               320
#define SCREEN_H               240
#define BOARD_HAS_SIDE_BUTTON  0    // no side button: Time on the keypad locks (rotary.h)
#define BOARD_HAS_POWER_OFF    0
#define BOARD_HAS_HAPTIC       0
#define BOARD_HAS_RTC          1    // PCF8563 on the second I2C bus (rtc.h)
#define BOARD_HAS_CHARGER_IC   0    // battery is an ADC reading
#define BOARD_HAS_EXT_HEADER   0
#define BOARD_HAS_KB_BACKLIGHT 1    // one LED pin under the keys (keyboard.h)
#define BOARD_HAS_TOUCH        0    // no touchscreen: keypad arrows and Enter drive the UI
#define BOARD_ROW_H            28
#ifndef BOARD_ASYNC_PUSH
#define BOARD_ASYNC_PUSH        1
#endif
#define BOARD_FADE_BY_CLOCK     1
#define BOARD_HAS_TRACKBALL     1    // the four arrow keys move like the T-Deck's ball (rotary.h)
#define BOARD_SCENE_STEP_MS     96
#define BOARD_FX_FRAME_MS       24
#ifndef BOARD_FRAME_MS
#define BOARD_FRAME_MS          33
#endif
#define BOARD_HOME_DASHBOARD   1
#define BOARD_SMOOTH_SHAPES    1
#define BOARD_BL_ACTIVE_LOW    1    // the screen light is on when its pin is LOW (both firmwares)

// Wi-Fi updates for the M9 come from their own folder and must name "thinknode-m9" in
// their signature (ota.cpp): T-Deck or pager firmware can never be installed on it.
#define OTA_SUBDIR             "thinknode-m9/"
#define RABBIT_DEVICE          "Elecrow ThinkNode M9"   // in RabbitMesh's User-Agent
#define OTA_BOARD              "thinknode-m9"
#define BOARD_HAS_REPORTS      0
#define BOARD_GPS_SLEEP_BY_COMMAND 0  // the GPS has an enable pin (io_expander.h)
#define BOARD_SLOW_CPU_WHEN_DARK   1
#define BOARD_RADIO_ONLY_WHEN_DARK 1
#define BOARD_BATT_UNSEEN_ON_USB 1
#define BOARD_BATTERY_FROM_VOLTAGE 1
#define REPORT_BOARD           "thinknode-m9"

// ---- Power: the screen's supply (VEXT), on when LOW ------------------------------
#define PIN_VEXT       18

// ---- Shared SPI bus: LoRa, display and microSD ----------------------------------
#define PIN_SPI_SCK    40
#define PIN_SPI_MOSI   47
#define PIN_SPI_MISO   38

// ---- I2C 0: the keypad's STC8H controller (0x6C on v1 boards, 0x6D on v2) ---------
#define PIN_I2C_SDA    20
#define PIN_I2C_SCL    21
// ---- I2C 1: the clock (PCF8563, 0x51) and the compass ------------------------------
#define PIN_I2C1_SDA   7
#define PIN_I2C1_SCL   6
#define ADDR_PCF8563   0x51

// ---- LoRa radio (LR1110) --------------------------------------------------------
#define PIN_LORA_CS    39
#define PIN_LORA_DIO1  42
#define PIN_LORA_BUSY  41
#define PIN_LORA_RST   45

// ---- Display: ST7789, 240x320 portrait, run landscape ----------------------------
#define PIN_TFT_CS     16
#define PIN_TFT_DC     15
#define PIN_TFT_RST    14
#define PIN_TFT_BL     17
#define PIN_TFT_TE     19

// ---- microSD (shared SPI bus) ---------------------------------------------------
#define PIN_SD_CS      48

// ---- Keypad ----------------------------------------------------------------------
#define ADDR_M9_KB_V1  0x6C
#define ADDR_M9_KB_V2  0x6D
#define PIN_KB_INT     12   // rests LOW, goes HIGH when a key is pressed
#define PIN_KB_BL      46
#define PIN_KEY_WAKE_HIGH PIN_KB_INT   // a key waiting wakes the chip from a nap (cpu_sleep.cpp)

// GPIO0 is the BOOT button (held for download mode). Shared code reads "the button"
// at start-up (self test, starting on a flat battery) by these names.
#define PIN_BUTTON       0
#define PIN_ROTARY_A     (-1)
#define PIN_ROTARY_B     (-1)
#define PIN_ROTARY_PRESS PIN_BUTTON

// ---- GPS, UART: an L76K at 9600 on v1 boards, an AG3352 at 115200 on v2 ---------
#define PIN_GPS_RX     2    // ESP32 receives here (Meshtastic GPS_RX_PIN)
#define PIN_GPS_TX     3
#define PIN_GPS_PPS    4
#define PIN_GPS_EN     11   // on when LOW on v1 boards, HIGH on v2 (io_expander.h)
#define PIN_GPS_RESET  5
#define PIN_GPS_WAKE   10   // the AG3352's idle line: rests HIGH
#define GPS_BAUD       115200
#define GPS_BAUD_ALT   9600

// ---- Buzzer: a plain piezo, no amplifier -------------------------------------------
#define PIN_BUZZER     9

// ---- Battery: half the cell voltage on GPIO13; the charger's two status lines --------
// (MeshCore's M9 variant): GPIO1 LOW while charging, GPIO8 LOW once charged. Both are
// open-drain and float high with no USB power, so either LOW means USB is in.
#define PIN_BAT_ADC    13
#define BAT_DIVIDER    2.0f
#define PIN_EXT_PWR    1
#define PIN_CHG_DONE   8

// Where MeshCore keeps its store on an M9 (default_16MB.csv, as on the T-Deck): read
// out at first start before formatting (fsmigrate.h).
#define MESHCORE_FS_OFFSET 0xC90000
#define MESHCORE_FS_SIZE   0x360000

// ---- Parts the pager has and this board doesn't ----------------------------------
// Shared code still names them; these values are never driven on a T-Deck.
#define PIN_NFC_CS     (-1)
#define PIN_NFC_INT    (-1)
#define PIN_EXT_IO0    (-1)
#define PIN_RTC_INT    (-1)
#define EXP_DRV_EN     0
#define EXP_AMP_EN     1
#define EXP_KB_RST     2
#define EXP_LORA_EN    3
#define EXP_GPS_EN     4
#define EXP_NFC_EN     5
#define EXP_GPS_RST    7
#define EXP_KB_EN      8
#define EXP_GPIO_EN    9
#define EXP_SD_DET     10
#define EXP_SD_PULLEN  11
#define EXP_SD_EN      12
