#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME680.h>
#include <RTClib.h>
#include <WiFi.h>
#include <Preferences.h>
#include <math.h>
#include <time.h>
#include <sys/time.h>

// display and peripheral pins (Seeed XIAO ESP32-C3)
#define PIN_DC      6
#define PIN_CS      7
#define PIN_SCL     9
#define PIN_SDA     10
#define PIN_RST     -1
#define PIN_BL      -1

#define PIN_B_SDA   21
#define PIN_B_SCL   8

#define PIN_SW1     5
#define PIN_SW2     4
#define PIN_SW3     3
#define PIN_SW4     2

#define PIN_BUZZER  20

// day/night hours and button timing
#define DAY_START_HR        6
#define NIGHT_START_HR      19
#define BUZZER_FREQ         2700
#define CHORD_WINDOW_MS     55
#define BTN_DEBOUNCE_MS     260
#define SEA_LEVEL_HPA       1013.25f
#define BME_POLL_MS         3000UL

// inactivity timeouts per screen (ms)
#define IDLE_ATMOS_TIMEOUT_MS   600000UL
#define IDLE_EXAM_TIMEOUT_MS    300000UL
#define IDLE_APP_TIMEOUT_MS     180000UL
#define IDLE_OVER_TIMEOUT_MS    120000UL
#define IDLE_MENU_TIMEOUT_MS    90000UL
#define IDLE_TONE_TIMEOUT_MS    45000UL
#define IDLE_TORCH_TIMEOUT_MS   180000UL

// optional wifi ntp sync
#define ENABLE_WIFI false
const char* ssid               = "insert_ssid_of_wifi";
const char* password           = "insert_password_of_wifi";
const char* ntpServer          = "pool.ntp.org";
const long  gmtOffset_sec      = 20700; // Nepal GMT+5:45
const int   daylightOffset_sec = 0;

// bikram sambat calendar tables (2080 - 2091) (NEpali calender)
const char* DAYS_SHORT[7]    = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
const char* BS_MONTHS_EN[12] = {"BAI", "JES", "ASH", "SHR", "BHA", "ASW",
                                "KAR", "MAN", "POU", "MAG", "FAL", "CHA"};

const uint8_t BS_MONTH_DAYS[12][12] = {
  {31, 32, 31, 32, 31, 30, 30, 30, 29, 30, 29, 30}, // 2080
  {31, 32, 31, 32, 31, 30, 30, 30, 29, 30, 30, 30}, // 2081
  {31, 31, 32, 31, 31, 31, 30, 29, 30, 29, 30, 30}, // 2082
  {31, 31, 32, 31, 31, 31, 30, 29, 30, 29, 30, 30}, // 2083
  {31, 32, 31, 32, 31, 30, 30, 30, 29, 30, 30, 30}, // 2084
  {31, 32, 31, 32, 31, 30, 30, 30, 29, 30, 30, 30}, // 2085
  {31, 31, 32, 31, 31, 31, 30, 29, 30, 29, 30, 30}, // 2086
  {31, 32, 31, 32, 31, 30, 30, 30, 29, 30, 30, 30}, // 2087
  {31, 32, 31, 32, 31, 30, 30, 30, 29, 30, 30, 30}, // 2088
  {31, 31, 32, 31, 31, 31, 30, 29, 30, 29, 30, 30}, // 2089
  {31, 32, 31, 32, 31, 30, 30, 30, 29, 30, 30, 30}, // 2090
  {31, 32, 31, 32, 31, 30, 30, 30, 29, 30, 30, 30}  // 2091
};

struct ToneStep {
  uint16_t freq;
  uint16_t ms;
};

struct BSDate {
  int year;
  int month;
  int day;
};

// 16x24 devanagari digits (0 to 9)
const uint8_t DEV_DIGITS[10][48] PROGMEM = {
  {0x00,0x00,0x00,0x00,0x00,0x00,0x03,0xC0,0x0F,0xF0,0x1C,0x38,0x18,0x18,0x18,0x18,
   0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x18,
   0x1C,0x38,0x0F,0xF0,0x03,0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
  {0x00,0x00,0x00,0x00,0x07,0xC0,0x1F,0xF0,0x38,0x38,0x30,0x18,0x30,0x18,0x38,0x38,
   0x1F,0xF8,0x07,0xF8,0x00,0x38,0x00,0x38,0x00,0x70,0x00,0xE0,0x01,0xC0,0x03,0x80,
   0x03,0x00,0x01,0xC0,0x00,0xF0,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
  {0x00,0x00,0x00,0x00,0x07,0xC0,0x1F,0xF0,0x38,0x38,0x30,0x18,0x00,0x18,0x00,0x38,
   0x00,0x70,0x01,0xE0,0x07,0x80,0x1E,0x00,0x3C,0x00,0x3E,0x00,0x1F,0x80,0x07,0xE0,
   0x01,0xF0,0x00,0x78,0x00,0x3C,0x00,0x1C,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
  {0x00,0x00,0x00,0x00,0x07,0xC0,0x1F,0xF0,0x38,0x38,0x30,0x18,0x00,0x38,0x01,0xF0,
   0x07,0xE0,0x01,0xF0,0x00,0x38,0x00,0x18,0x30,0x18,0x38,0x38,0x1F,0xF0,0x07,0xE0,
   0x01,0xC0,0x00,0xE0,0x00,0x70,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
  {0x00,0x00,0x00,0x00,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x1C,0x38,
   0x0F,0xF0,0x03,0xC0,0x07,0xE0,0x0E,0x70,0x1C,0x38,0x38,0x1C,0x30,0x0C,0x30,0x0C,
   0x38,0x1C,0x1F,0xF8,0x07,0xE0,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
  {0x00,0x00,0x00,0x00,0x18,0x00,0x18,0x00,0x18,0x00,0x18,0x00,0x19,0xE0,0x1F,0xF8,
   0x1C,0x38,0x00,0x18,0x00,0x18,0x00,0x38,0x01,0xF0,0x07,0xE0,0x03,0x80,0x01,0xC0,
   0x00,0xE0,0x00,0x70,0x00,0x38,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
  {0x00,0x00,0x00,0x00,0x07,0xE0,0x1F,0xF8,0x38,0x18,0x30,0x00,0x38,0x00,0x1F,0x80,
   0x07,0xE0,0x1F,0x80,0x38,0x00,0x30,0x00,0x30,0x18,0x38,0x38,0x1F,0xF0,0x07,0xE0,
   0x01,0xC0,0x00,0xE0,0x00,0x70,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
  {0x00,0x00,0x00,0x00,0x07,0xC0,0x1F,0xF0,0x38,0x38,0x30,0x18,0x38,0x38,0x1F,0xF8,
   0x07,0xF8,0x00,0x38,0x00,0x18,0x00,0x18,0x00,0x18,0x00,0x38,0x18,0x70,0x3F,0xE0,
   0x1F,0x80,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
  {0x00,0x00,0x00,0x00,0x00,0x38,0x00,0x70,0x00,0xE0,0x01,0xC0,0x03,0x80,0x07,0x00,
   0x0E,0x00,0x1C,0x00,0x38,0x00,0x30,0x00,0x30,0x00,0x38,0x00,0x1E,0x00,0x0F,0x80,
   0x03,0xF0,0x00,0x78,0x00,0x18,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
  {0x00,0x00,0x00,0x00,0x07,0xC0,0x1F,0xF0,0x38,0x38,0x30,0x18,0x38,0x38,0x1F,0xF8,
   0x07,0xF8,0x00,0x18,0x00,0x18,0x00,0x18,0x00,0x18,0x00,0x38,0x00,0x70,0x01,0xE0,
   0x07,0x80,0x1E,0x00,0x38,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}
};

// 64x12 bitmap for "शुभबिहानी"
const uint8_t DEV_SHUVABIHANI[96] PROGMEM = {
  0x00, 0x00, 0x00, 0x0F, 0x80, 0x00, 0x00, 0xF8,
  0x00, 0x00, 0x00, 0x10, 0x40, 0x00, 0x01, 0x04,
  0x00, 0x00, 0x00, 0x10, 0x40, 0x00, 0x01, 0x04,
  0x3F, 0xF0, 0xFF, 0x3F, 0xFC, 0xFF, 0xCF, 0xFE,
  0x18, 0x63, 0x86, 0x30, 0x18, 0x18, 0xC0, 0xCC,
  0x0E, 0x61, 0xFE, 0x31, 0xF8, 0x7C, 0xC7, 0xCC,
  0x1C, 0x61, 0x86, 0x33, 0xD8, 0x7E, 0xCE, 0xCC,
  0x04, 0x61, 0x86, 0x31, 0xF8, 0x66, 0xC0, 0xCC,
  0x02, 0x60, 0x06, 0x30, 0x18, 0x3C, 0xC0, 0xCC,
  0x00, 0xE0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x03, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

// time-of-day alarm messages
const char* MSG_DAWN[4] = {
  "RISE & SHINE! FRESH START",
  "NEW DAWN, NEW ENERGY",
  "EARLY BIRD WINS TODAY",
  "WAKE UP & CONQUER DAY"
};
const char* MSG_MORNING[4] = {
  "GOOD MORNING! STAY SHARP",
  "MORNING FOCUS MODE ON",
  "SEIZE THE DAY AHEAD",
  "TIME TO MOVE & CREATE"
};
const char* MSG_AFTERNOON[4] = {
  "AFTERNOON RESET & FOCUS",
  "KEEP MOMENTUM GOING",
  "MIDDAY: STAY HYDRATED",
  "POWER THROUGH TODAY"
};
const char* MSG_EVENING[4] = {
  "GOOD EVENING! WIND DOWN",
  "GOLDEN HOUR: WRAP UP",
  "EVENING RECHARGE TIME",
  "REVIEW & PLAN TOMORROW"
};
const char* MSG_NIGHT[4] = {
  "NIGHT CHECK-IN! REST UP",
  "LATE HOUR: TIME TO SLEEP",
  "QUIET NIGHT REMINDER",
  "RECHARGE FOR TOMORROW"
};

const char* pickContextualAlarmMessage(int hr, int seedVal) {
  int idx = abs(seedVal) % 4;
  if (hr >= 4 && hr < 8)   return MSG_DAWN[idx];
  if (hr >= 8 && hr < 12)  return MSG_MORNING[idx];
  if (hr >= 12 && hr < 17) return MSG_AFTERNOON[idx];
  if (hr >= 17 && hr < 21) return MSG_EVENING[idx];
  return MSG_NIGHT[idx];
}

// display color themes (high-contrast LIGHT_THEME for easy reading)
struct HUDTheme {
  const char* name;
  uint16_t bg;
  uint16_t card;
  uint16_t border;
  uint16_t accent;
  uint16_t accentSec;
  uint16_t textMain;
  uint16_t textDim;
  uint16_t ok;
  uint16_t warn;
  uint16_t danger;
};

const HUDTheme DARK_THEME = {
  "DARK", 0x0000, 0x0861, 0x1926, 0x07FF, 0xF81F,
  0xFFFF, 0x6B6D, 0x07E0, 0xFD20, 0xF800
};

const HUDTheme LIGHT_THEME = {
  "LIGHT", 0xFFFF, 0xE73C, 0x8410, 0x001F, 0x780F,
  0x0000, 0x39E7, 0x03E0, 0x9960, 0x9800
};

const HUDTheme NOIR_THEME = {
  "NOIR", 0x0000, 0x0000, 0x3180, 0xFD20, 0xF800,
  0xFDE0, 0x7300, 0x05E0, 0xFFE0, 0xF800
};

enum ThemeMode {
  THEME_AUTO  = 0,
  THEME_DARK  = 1,
  THEME_LIGHT = 2,
  THEME_NOIR  = 3,
  THEME_MODE_COUNT = 4
};
const char* THEME_MODE_LABELS[THEME_MODE_COUNT] = {"AUTO", "DARK", "LIGHT", "NOIR"};

enum WatchFace { FACE_CYBER = 0, FACE_NEPALI = 1, FACE_CHRONO = 2, FACE_ANALOG = 3, FACE_COUNT = 4 };
enum HUDPage {
  PAGE_FACE = 0,
  PAGE_ATMOS = 1,
  PAGE_EXAM = 2,
  PAGE_BREATHE = 3,
  PAGE_JUKEBOX = 4,
  PAGE_ARCADE = 5,
  PAGE_BILLBOARD = 6,
  PAGE_COUNT = 7
};

const char* FACE_NAMES[FACE_COUNT] = {"CYBER", "NEPALI", "CHRONO", "ANALOG"};
const char* PAGE_NAMES[PAGE_COUNT] = {"CLOCK", "CLIMATE", "EXAM", "BREATHE", "JUKEBOX", "ARCADE", "VISUALS"};
const int BRIGHT_LEVELS[5] = {20, 40, 60, 80, 100};

int themeMode = THEME_AUTO;
int activeFace = FACE_CYBER;
int activePage = PAGE_FACE;
int brightnessIdx = 4;
bool nightCap80 = true;
bool flipScreen = false;
bool pocketMode = false;
bool torchMode = false;
bool muteKeyBeeps = false; // SW1+SW2+SW3+SW4 toggles key beeps (never mutes alarm/3h TEET)

bool is24Hour = true;
float tempOffset = 0.0f;
bool quietHoursOn = true;
int quietStartHr = 22;
int quietEndHr   = 6;
int chimeMode    = 1;
const HUDTheme* th = &DARK_THEME;

// alarm slots and melodies
#define MAX_ALARMS 10
enum RoutineType {
  RT_DAILY = 0, RT_WEEKDAYS = 1, RT_NEPAL = 2, RT_WEEKEND = 3,
  RT_SAT_ONLY = 4, RT_ONCE = 5, RT_CUSTOM = 6, RT_COUNT = 7
};
const char* ROUTINE_NAMES[RT_COUNT] = {
  "DAILY", "MON-FRI", "SUN-FRI", "WEEKEND", "SAT ONLY", "ONCE", "CUSTOM"
};

#define NOTE_A3  220
#define NOTE_B3  247
#define NOTE_C4  262
#define NOTE_CS4 277
#define NOTE_D4  294
#define NOTE_DS4 311
#define NOTE_E4  330
#define NOTE_F4  349
#define NOTE_FS4 370
#define NOTE_G4  392
#define NOTE_GS4 415
#define NOTE_A4  440
#define NOTE_AS4 466
#define NOTE_B4  494
#define NOTE_C5  523
#define NOTE_CS5 554
#define NOTE_D5  587
#define NOTE_DS5 622
#define NOTE_E5  659
#define NOTE_F5  698
#define NOTE_FS5 740
#define NOTE_G5  784
#define NOTE_A5  880



struct MelodyEntry {
  const ToneStep* steps;
  uint8_t count;
};

#define TONE_COUNT 30
#define PLAYABLE_TONE_COUNT (TONE_COUNT - 1)
const char* TONE_NAMES[TONE_COUNT] = {
  "CYBER PULSE", "NEPAL DHUN", "TOKYO DRIFT", "INTERSTELLAR",
  "GIGACHAD", "MARIO 1-UP", "MEGALOVANIA", "IMPERIAL",
  "NOKIA TUNE", "ZEN BOWL", "RED ALERT",
  "EUTA MANCHHE", "KEHI MITHO", "PARKHAI MA", "MUTU MATHI",
  "PEHLA NASHA", "PAPA KEHTE", "90S ROMANTIC", "CHAND CHHUPA",
  "RESHAM FIRIRI", "JHYAURE 6/8", "RAGA YAMAN",
  "LO-FI CHILL", "SYNTH PULSE", "SOFT JAZZ", "CHIPTUNE 8BIT",
  "FUR ELISE", "AURORA CHIME", "TETRIS KOROB",
  "RANDOM DAY"
};

// Narayan Gopal (indices 11 - 14)
const ToneStep MEL_NG_EUTA[] = {
  {NOTE_E4, 280}, {NOTE_FS4, 220}, {NOTE_G4, 360}, {NOTE_FS4, 240},
  {NOTE_E4, 260}, {NOTE_D4, 320}, {NOTE_E4, 420}, {0, 180},
  {NOTE_G4, 260}, {NOTE_A4, 240}, {NOTE_B4, 380}, {NOTE_A4, 240},
  {NOTE_G4, 300}, {NOTE_FS4, 420}, {0, 280}
};

const ToneStep MEL_NG_KEHI[] = {
  {NOTE_D4, 260}, {NOTE_E4, 240}, {NOTE_FS4, 360}, {NOTE_A4, 340},
  {NOTE_G4, 240}, {NOTE_FS4, 260}, {NOTE_E4, 400}, {0, 180},
  {NOTE_FS4, 240}, {NOTE_G4, 240}, {NOTE_A4, 380}, {NOTE_FS4, 260},
  {NOTE_E4, 260}, {NOTE_D4, 440}, {0, 280}
};

const ToneStep MEL_NG_PARKHAI[] = {
  {NOTE_A4, 300}, {NOTE_G4, 240}, {NOTE_FS4, 320}, {NOTE_E4, 380},
  {NOTE_D4, 260}, {NOTE_E4, 280}, {NOTE_FS4, 420}, {0, 200},
  {NOTE_E4, 260}, {NOTE_D4, 260}, {NOTE_B3, 340}, {NOTE_D4, 280},
  {NOTE_E4, 440}, {0, 300}
};

const ToneStep MEL_NG_MUTU[] = {
  {NOTE_E4, 320}, {NOTE_G4, 280}, {NOTE_A4, 400}, {NOTE_G4, 260},
  {NOTE_E4, 300}, {NOTE_D4, 340}, {NOTE_B3, 420}, {0, 200},
  {NOTE_D4, 280}, {NOTE_E4, 280}, {NOTE_G4, 380}, {NOTE_FS4, 280},
  {NOTE_E4, 460}, {0, 300}
};

// Udit Narayan (indices 15 - 18)
const ToneStep MEL_UN_PEHLA[] = {
  {NOTE_G4, 180}, {NOTE_A4, 180}, {NOTE_B4, 260}, {NOTE_D5, 300},
  {NOTE_C5, 200}, {NOTE_B4, 200}, {NOTE_A4, 320}, {0, 140},
  {NOTE_A4, 180}, {NOTE_B4, 180}, {NOTE_C5, 280}, {NOTE_B4, 200},
  {NOTE_A4, 220}, {NOTE_G4, 380}, {0, 260}
};

const ToneStep MEL_UN_PAPA[] = {
  {NOTE_C4, 180}, {NOTE_E4, 180}, {NOTE_G4, 240}, {NOTE_G4, 180},
  {NOTE_A4, 220}, {NOTE_G4, 220}, {NOTE_E4, 300}, {0, 120},
  {NOTE_D4, 180}, {NOTE_F4, 180}, {NOTE_A4, 240}, {NOTE_G4, 220},
  {NOTE_F4, 200}, {NOTE_E4, 340}, {0, 240}
};

const ToneStep MEL_UN_MOHAB[] = {
  {NOTE_D4, 190}, {NOTE_FS4, 190}, {NOTE_A4, 260}, {NOTE_B4, 220},
  {NOTE_A4, 220}, {NOTE_FS4, 240}, {NOTE_E4, 320}, {0, 140},
  {NOTE_E4, 190}, {NOTE_G4, 190}, {NOTE_B4, 260}, {NOTE_A4, 220},
  {NOTE_G4, 220}, {NOTE_FS4, 360}, {0, 240}
};

const ToneStep MEL_UN_CHAND[] = {
  {NOTE_E4, 220}, {NOTE_FS4, 200}, {NOTE_GS4, 280}, {NOTE_B4, 300},
  {NOTE_A4, 220}, {NOTE_GS4, 220}, {NOTE_FS4, 340}, {0, 150},
  {NOTE_FS4, 200}, {NOTE_GS4, 200}, {NOTE_A4, 280}, {NOTE_GS4, 220},
  {NOTE_FS4, 220}, {NOTE_E4, 380}, {0, 260}
};

// Nepali folk & classical (indices 19 - 21)
const ToneStep MEL_RESHAM[] = {
  {NOTE_G4, 200}, {NOTE_A4, 160}, {NOTE_B4, 260}, {NOTE_D5, 280},
  {NOTE_B4, 180}, {NOTE_A4, 180}, {NOTE_G4, 320}, {0, 130},
  {NOTE_E4, 180}, {NOTE_G4, 180}, {NOTE_A4, 260}, {NOTE_G4, 180},
  {NOTE_E4, 220}, {NOTE_D4, 340}, {0, 220}
};

const ToneStep MEL_JHYAURE[] = {
  {NOTE_G4, 220}, {NOTE_A4, 110}, {NOTE_B4, 220}, {NOTE_A4, 110},
  {NOTE_G4, 220}, {NOTE_E4, 110}, {NOTE_D4, 300}, {0, 120},
  {NOTE_E4, 220}, {NOTE_G4, 110}, {NOTE_A4, 220}, {NOTE_G4, 110},
  {NOTE_E4, 320}, {0, 200}
};

const ToneStep MEL_YAMAN[] = {
  {NOTE_B3, 240}, {NOTE_D4, 240}, {NOTE_FS4, 280}, {NOTE_A4, 300},
  {NOTE_G4, 240}, {NOTE_FS4, 240}, {NOTE_E4, 260}, {NOTE_D4, 380}, {0, 220}
};

// All-genre tunes (indices 22 - 26)
const ToneStep MEL_LOFI[] = {
  {NOTE_F4, 240}, {NOTE_A4, 240}, {NOTE_C5, 240}, {NOTE_E5, 360},
  {NOTE_D5, 240}, {NOTE_A4, 240}, {NOTE_C5, 420}, {0, 220}
};

const ToneStep MEL_SYNTH[] = {
  {NOTE_A3, 130}, {NOTE_E4, 130}, {NOTE_A4, 130}, {NOTE_C5, 130},
  {NOTE_B4, 130}, {NOTE_G4, 130}, {NOTE_E4, 220}, {0, 140}
};

const ToneStep MEL_JAZZ[] = {
  {NOTE_D4, 220}, {NOTE_F4, 160}, {NOTE_A4, 220}, {NOTE_C5, 300},
  {NOTE_B4, 200}, {NOTE_G4, 260}, {NOTE_E4, 340}, {0, 240}
};

const ToneStep MEL_CHIP[] = {
  {NOTE_C5, 100}, {NOTE_E5, 100}, {NOTE_G5, 100}, {NOTE_E5, 100},
  {NOTE_F5, 100}, {NOTE_A5, 140}, {NOTE_G5, 220}, {0, 140}
};

const ToneStep MEL_FURELISE[] = {
  {NOTE_E5, 160}, {NOTE_DS5, 160}, {NOTE_E5, 160}, {NOTE_DS5, 160},
  {NOTE_E5, 160}, {NOTE_B4, 160}, {NOTE_D5, 160}, {NOTE_C5, 160},
  {NOTE_A4, 340}, {0, 120},
  {NOTE_C4, 160}, {NOTE_E4, 160}, {NOTE_A4, 160}, {NOTE_B4, 340}, {0, 220}
};

// Cool alarm & retro hooks (indices 27 - 28)
const ToneStep MEL_AURORA[] = {
  {NOTE_D5, 260}, {NOTE_A4, 220}, {NOTE_E5, 320}, {0, 120},
  {NOTE_FS5, 260}, {NOTE_A5, 340}, {NOTE_E5, 260}, {NOTE_D5, 420}, {0, 280}
};

const ToneStep MEL_TETRIS[] = {
  {NOTE_E5, 240}, {NOTE_B4, 130}, {NOTE_C5, 130}, {NOTE_D5, 240},
  {NOTE_C5, 130}, {NOTE_B4, 130}, {NOTE_A4, 260}, {0, 90},
  {NOTE_A4, 130}, {NOTE_C5, 130}, {NOTE_E5, 240}, {NOTE_D5, 130},
  {NOTE_C5, 130}, {NOTE_B4, 300}, {0, 220}
};

#define MEL_ENTRY(arr) { arr, (uint8_t)(sizeof(arr) / sizeof(arr[0])) }
const MelodyEntry EXTRA_MELODIES[PLAYABLE_TONE_COUNT - 11] = {
  MEL_ENTRY(MEL_NG_EUTA),
  MEL_ENTRY(MEL_NG_KEHI),
  MEL_ENTRY(MEL_NG_PARKHAI),
  MEL_ENTRY(MEL_NG_MUTU),
  MEL_ENTRY(MEL_UN_PEHLA),
  MEL_ENTRY(MEL_UN_PAPA),
  MEL_ENTRY(MEL_UN_MOHAB),
  MEL_ENTRY(MEL_UN_CHAND),
  MEL_ENTRY(MEL_RESHAM),
  MEL_ENTRY(MEL_JHYAURE),
  MEL_ENTRY(MEL_YAMAN),
  MEL_ENTRY(MEL_LOFI),
  MEL_ENTRY(MEL_SYNTH),
  MEL_ENTRY(MEL_JAZZ),
  MEL_ENTRY(MEL_CHIP),
  MEL_ENTRY(MEL_FURELISE),
  MEL_ENTRY(MEL_AURORA),
  MEL_ENTRY(MEL_TETRIS)
};

struct Ghanti {
  uint8_t hour;
  uint8_t minute;
  bool active;
  uint8_t routine;
  uint8_t dayMask;
  uint8_t toneId;
  bool gradual;
};
Ghanti alarms[MAX_ALARMS];

enum State {
  CLOCK_VIEW,
  MENU_SELECT_ITEM,
  MENU_ALM_HR, MENU_ALM_MIN, MENU_ALM_AMPM, MENU_ALM_ROUTINE, MENU_ALM_DAYS,
  MENU_ALM_TONE, MENU_ALM_GRADUAL, MENU_ALM_ACTION,
  MENU_CLOCK_HR, MENU_CLOCK_MIN, MENU_CLOCK_DAY, MENU_CLOCK_MON, MENU_CLOCK_YR,
  MENU_TEMP_OFFSET, MENU_QUIET_MODE, MENU_CHIME_MODE, MENU_DELETE_ALL
};
State currentState = CLOCK_VIEW;

#define MENU_ITEM_COUNT 22
int currindex = 0;
int editDayCursor = 0;
int tempClockHr = 12, tempClockMin = 0, tempClockDay = 5, tempClockMon = 12, tempClockYr = 2026;
bool confirmDeleteAll = false;

// runtime flags and button debounce
bool ring = false;
bool snooze = false;
int ringingAlarmIdx = -1;
int activeToneId = 0;
const char* activeAlarmQuote = "GOOD MORNING! STAY SHARP";
unsigned long alarmStartMs = 0;
int snoozetar_hr = -1, snoozetar_min = -1;
int curr_ring_min = -1, curr_sec = -1;
int lastChimeHour = -1;
unsigned long teetFlashUntilMs = 0;
uint16_t lastPlayedFreq = 0;

unsigned long lastActivityMs = 0;
unsigned long lastBtnMs = 0;
unsigned long chordStartMs = 0;
bool comboLock = false;

// exam countdown state
#define EXAM_PRESET_COUNT 7
const char* EXAM_NAMES[EXAM_PRESET_COUNT] = {
  "POMODORO 25M", "BREAK 5M", "LECTURE 45M", "EXAM 60M", "BOARD 180M", "CUSTOM TIME", "STOPWATCH"
};
const int EXAM_MINS[EXAM_PRESET_COUNT] = {25, 5, 45, 60, 180, 30, 0};
int examPresetIdx = 0;
int customExamMins = 30;
int examRemainSec = 25 * 60;
unsigned long stopwatchSec = 0;
bool examRunning = false;
bool examSilentMode = true;
unsigned long lastExamTickMs = 0;
int examFlashCount = 0;

// box breathing state
bool breatheRunning = false;
bool breatheTickSound = true;
unsigned long breatheStartMs = 0;
int lastBreathePhase = -1;

// jukebox state
int jukeboxTrack = 2;
bool jukeboxPlaying = false;

// arcade mini-games state (6 games: Reflex & Vault removed, Pong & Snake added)
enum ArcadeGame {
  GAME_DINO = 0, GAME_STAR = 1, GAME_PONG = 2, GAME_SNAKE = 3,
  GAME_COUNT = 4
};
const char* GAME_NAMES[GAME_COUNT] = {"DINO RUN", "STAR FIGHTER", "SOLO PONG", "NEON SNAKE"};
int selectedGame = 0;
bool inGame = false;
unsigned long lastGameFrameMs = 0;

// Dino state
float dinoY = 50.0f, dinoVelY = 0.0f;
int cactusX = 280, cactusH = 14, cactusPattern = 0;
int dinoScore = 0, dinoHigh = 0;
bool dinoOver = false;

// Star Fighter state
int shipY = 40;
int bulletX[4] = {-1, -1, -1, -1}, bulletY[4];
int enemyX[4]  = {290, 345, 400, 455}, enemyY[4] = {18, 34, 48, 26};
int starScore = 0, starHigh = 0;
bool starOver = false;

// Solo Pong state
int paddleY = 34;
float ballX = 142.0f, ballY = 42.0f, ballVX = -3.4f, ballVY = 2.1f;
int pongScore = 0, pongHigh = 0;
bool pongOver = false;

// Snake state
int snakeLen = 4;
int snakeX[36], snakeY[36];
int snakeDir = 0; // 0=R, 1=D, 2=L, 3=U
int foodX = 180, foodY = 40;
int snakeScore = 0, snakeHigh = 0;
bool snakeOver = false;

// billboards and visuals gallery (22 modes: 18 original + 4 new)
#define VISUAL_COUNT 22
#define VISUAL_STAY_MS 18000UL
int visualIdx = 0;
bool visualAutoCycle = true;
unsigned long lastVisualSwitchMs = 0;
int factIndex = 0;
int marqueeScrollX = 0;
unsigned long lastMarqueeStepMs = 0;

const char* PERSONAL_MARQUEE_STR =
  "   BIRAJ BHATTARAI  *  CUSTOM PCB & EMBEDDED C++  *  github.com/birbh  *  POKHARA & KATHMANDU   ";

const char* RANDOM_FACTS[] = {
  "LIGHT TAKES 8M 20S TO TRAVEL SUN TO EARTH",
  "SAGARMATHA RISES 8,848.86M ABOVE SEA LEVEL",
  "A DAY ON VENUS IS LONGER THAN ITS YEAR",
  "NEUTRON STARS SPIN UP TO 716 TIMES / SEC",
  "PIEZO CRYSTALS GENERATE VOLTAGE UNDER STRESS",
  "SPEED OF SOUND IN AIR: ~343 M/S AT 20 C",
  "APOLLO 11 GUIDANCE COMPUTER HAD 4KB RAM",
  "VOYAGER 1 IS OVER 24 BILLION KM FROM EARTH"
};
#define FACT_COUNT 8

uint8_t rainY[28];
float starX[28], starY[28], starZ[28];
float eqLevels[16] = {8, 14, 22, 18, 28, 32, 24, 16, 20, 30, 26, 19, 14, 22, 12, 8};
float eqPeaks[16]  = {10, 16, 24, 20, 30, 34, 26, 18, 22, 32, 28, 21, 16, 24, 14, 10};
int ecgWave[68];
int ecgHead = 0;

// display, framebuffer, and sensors
#define TFT_SPI_MODE SPI_MODE0
Adafruit_ST7789 tft = Adafruit_ST7789(PIN_CS, PIN_DC, PIN_RST);
GFXcanvas16 canvas(284, 76);
Adafruit_BME680 bme;
RTC_DS3231 rtc;
Preferences prefs;
bool bmeOk = false;
bool rtcOk = false;

float rawTempC = 0.0f, calTempC = 0.0f, calHumPct = 0.0f;
float pressHpa = 1013.25f, prevPressHpa = 1013.25f, altitudeM = 0.0f;
unsigned long lastPressSampleMs = 0;
unsigned long lastBmePollMs = 0;
float gasKOhm = 50.0f, gasBaselineKOhm = 80.0f;
int iaqScore = 50;
unsigned long lastGasPulseMs = 0;

// buzzer helpers
void setBuzzerFreq(uint16_t freq) {
  if (freq == lastPlayedFreq) return;
  lastPlayedFreq = freq;
  if (freq > 0) tone(PIN_BUZZER, freq);
  else noTone(PIN_BUZZER);
}

void stopBuzzer() {
  lastPlayedFreq = 0;
  noTone(PIN_BUZZER);
}

uint16_t sampleMelodyStep(const ToneStep* steps, uint8_t count, unsigned long elapsed) {
  unsigned long totalMs = 0;
  for (uint8_t i = 0; i < count; i++) totalMs += steps[i].ms;
  if (totalMs == 0) return 0;

  unsigned long pos = elapsed % totalMs;
  for (uint8_t i = 0; i < count; i++) {
    if (pos < steps[i].ms) {
      if (steps[i].freq == 0) return 0;
      if (steps[i].ms > 35 && pos >= (unsigned long)(steps[i].ms - 25)) return 0;
      return steps[i].freq;
    }
    pos -= steps[i].ms;
  }
  return 0;
}

// brightness and theme helpers
bool isNightHour(int hr) {
  return (hr >= NIGHT_START_HR || hr < DAY_START_HR);
}

int getEffectiveBrightness(int hr = 12, bool *isCappedOut = nullptr) {
  if (isCappedOut) *isCappedOut = false;
  if (torchMode) return 100;
  if (pocketMode) return 12;
  int userPct = BRIGHT_LEVELS[constrain(brightnessIdx, 0, 4)];
  if (nightCap80 && isNightHour(hr) && userPct > 80) {
    if (isCappedOut) *isCappedOut = true;
    return 80;
  }
  return userPct;
}

void applyHardwareBrightness(int hr = 12) {
  if (PIN_BL >= 0) {
    int duty = map(getEffectiveBrightness(hr), 0, 100, 0, 255);
    analogWrite(PIN_BL, duty);
  }
}

uint16_t dimCol(uint16_t color, int pct) {
  if (pct >= 100 || color == 0x0000) return color;
  uint16_t r = (((color >> 11) & 0x1F) * pct) / 100;
  uint16_t g = (((color >> 5)  & 0x3F) * pct) / 100;
  uint16_t b = ((color         & 0x1F) * pct) / 100;
  return (r << 11) | (g << 5) | b;
}

void resolveActiveTheme(int hr) {
  if (themeMode == THEME_AUTO) {
    th = isNightHour(hr) ? &DARK_THEME : &LIGHT_THEME;
  } else if (themeMode == THEME_DARK) {
    th = &DARK_THEME;
  } else if (themeMode == THEME_LIGHT) {
    th = &LIGHT_THEME;
  } else {
    th = &NOIR_THEME;
  }
}

void cycleThemeMode(struct tm *timeinfo) {
  themeMode = (themeMode + 1) % THEME_MODE_COUNT;
  prefs.putInt("tmode", themeMode);
  resolveActiveTheme(timeinfo->tm_hour);
  applyHardwareBrightness(timeinfo->tm_hour);
}

// AD to BS date conversion
BSDate convertToBS(int gYear, int gMonth, int gDay) {
  struct tm anchor = {0};
  anchor.tm_year = 2023 - 1900; anchor.tm_mon = 3; anchor.tm_mday = 14;
  struct tm target = {0};
  target.tm_year = gYear - 1900; target.tm_mon = gMonth - 1; target.tm_mday = gDay;
  long diffDays = (long)((mktime(&target) - mktime(&anchor)) / 86400L);
  if (diffDays < 0) return {2080, 1, 1};
  for (int y = 0; y < 12; y++) {
    for (int m = 0; m < 12; m++) {
      int mDays = BS_MONTH_DAYS[y][m];
      if (diffDays < mDays) return {2080 + y, m + 1, 1 + (int)diffDays};
      diffDays -= mDays;
    }
  }
  return {2091, 12, 30};
}

// read bme680 sensor and compensate humidity for temp offset
void readBME680Accurate(bool forceGas = false) {
  if (!bmeOk) return;
  lastBmePollMs = millis();
  bme.setGasHeater(0, 0);
  if (!bme.performReading()) return;

  rawTempC = bme.temperature;
  float rawH = bme.humidity;
  pressHpa = bme.pressure / 100.0f;
  altitudeM = 44330.0f * (1.0f - powf(pressHpa / SEA_LEVEL_HPA, 0.1903f));

  if (lastPressSampleMs == 0 || (millis() - lastPressSampleMs > 10800000UL)) {
    prevPressHpa = pressHpa;
    lastPressSampleMs = millis();
  }

  calTempC = rawTempC + tempOffset;
  float esRaw = 6.112f * expf((17.67f * rawTempC) / (rawTempC + 243.5f));
  float actualVP = (rawH / 100.0f) * esRaw;
  float esCal = 6.112f * expf((17.67f * calTempC) / (calTempC + 243.5f));
  calHumPct = constrain((actualVP / esCal) * 100.0f, 1.0f, 100.0f);

  if (forceGas || (millis() - lastGasPulseMs > 30000UL)) {
    lastGasPulseMs = millis();
    bme.setGasHeater(320, 150);
    if (bme.performReading() && bme.gas_resistance > 1000.0f) {
      gasKOhm = bme.gas_resistance / 1000.0f;
      if (gasKOhm > gasBaselineKOhm) {
        gasBaselineKOhm = gasKOhm;
        prefs.putFloat("g_base", gasBaselineKOhm);
      } else {
        gasBaselineKOhm = gasBaselineKOhm * 0.999f + gasKOhm * 0.001f;
      }
    }
    bme.setGasHeater(0, 0);
  }

  float humScore = (calHumPct >= 38.0f && calHumPct <= 42.0f) ? 25.0f :
                   (calHumPct < 38.0f) ? (25.0f * calHumPct / 38.0f) :
                   (25.0f * (100.0f - calHumPct) / 58.0f);
  float gasRatio = constrain(gasKOhm / max(15.0f, gasBaselineKOhm), 0.05f, 1.0f);
  iaqScore = (int)((100.0f - constrain(humScore + gasRatio * 75.0f, 0.0f, 100.0f)) * 5.0f);
}

const char* getTempComfortWord() {
  if (calTempC < 15.0f) return "CHILLY";
  if (calTempC <= 26.0f) return "COMFY";
  if (calTempC <= 31.0f) return "WARM";
  return "HOT";
}
const char* getHumidityComfortWord() {
  if (calHumPct < 35.0f) return "DRY";
  if (calHumPct <= 65.0f) return "IDEAL";
  return "HUMID";
}
const char* getAirQualityWord() {
  if (iaqScore <= 75)  return "FRESH";
  if (iaqScore <= 150) return "GOOD";
  if (iaqScore <= 240) return "STUFFY";
  return "POOR";
}
const char* getWeatherOutlookWord() {
  float delta = pressHpa - prevPressHpa;
  if (delta <= -2.5f) return "RAIN SOON";
  if (delta >= 2.0f)  return "CLEAR SKY";
  return "STEADY";
}

// nvs flash storage for alarms
uint8_t defaultMaskForRoutine(uint8_t r) {
  switch (r) {
    case RT_DAILY:    return 0x7F;
    case RT_WEEKDAYS: return 0x3E;
    case RT_NEPAL:    return 0x3F;
    case RT_WEEKEND:  return 0x41;
    case RT_SAT_ONLY: return 0x40;
    default:          return 0x7F;
  }
}

void saveAlarmToFlash(int i) {
  if (i < 0 || i >= MAX_ALARMS) return;
  char k[8];
  sprintf(k, "a%d_h", i); prefs.putUChar(k, alarms[i].hour);
  sprintf(k, "a%d_m", i); prefs.putUChar(k, alarms[i].minute);
  sprintf(k, "a%d_a", i); prefs.putBool(k, alarms[i].active);
  sprintf(k, "a%d_r", i); prefs.putUChar(k, alarms[i].routine);
  sprintf(k, "a%d_d", i); prefs.putUChar(k, alarms[i].dayMask);
  sprintf(k, "a%d_t", i); prefs.putUChar(k, alarms[i].toneId);
  sprintf(k, "a%d_g", i); prefs.putBool(k, alarms[i].gradual);
}

void resetAlarmSlot(int i) {
  alarms[i] = {(uint8_t)((6 + i) % 24), 0, false, RT_DAILY, 0x7F, (uint8_t)(i % (TONE_COUNT - 1)), false};
  saveAlarmToFlash(i);
}

void loadAlarmsFromFlash() {
  for (int i = 0; i < MAX_ALARMS; i++) {
    char k[8];
    sprintf(k, "a%d_h", i); alarms[i].hour    = constrain(prefs.getUChar(k, (6 + i) % 24), 0, 23);
    sprintf(k, "a%d_m", i); alarms[i].minute  = constrain(prefs.getUChar(k, 0), 0, 59);
    sprintf(k, "a%d_a", i); alarms[i].active  = prefs.getBool(k, false);
    sprintf(k, "a%d_r", i); alarms[i].routine = constrain(prefs.getUChar(k, RT_DAILY), 0, RT_COUNT - 1);
    sprintf(k, "a%d_d", i); alarms[i].dayMask = prefs.getUChar(k, 0x7F);
    sprintf(k, "a%d_t", i); alarms[i].toneId  = constrain(prefs.getUChar(k, i % (TONE_COUNT - 1)), 0, TONE_COUNT - 1);
    sprintf(k, "a%d_g", i); alarms[i].gradual = prefs.getBool(k, false);
  }
}

// misc utility helpers
bool isQuietNow(int hr) {
  if (!quietHoursOn) return false;
  return (hr >= quietStartHr || hr < quietEndHr);
}

// Key/UI beeps respect muteKeyBeeps (toggled by SW1+SW2+SW3+SW4).
// Alarms and 3-hour TEET chimes intentionally bypass muteKeyBeeps.
void beepKey(int hr = 12, uint16_t freq = BUZZER_FREQ, uint16_t dur = 26) {
  if (muteKeyBeeps || jukeboxPlaying || ring) return;
  lastPlayedFreq = 0;
  if (isQuietNow(hr)) tone(PIN_BUZZER, 2200, 10);
  else tone(PIN_BUZZER, freq, dur);
}

int daysInMonth(int year, int month) {
  const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month == 2) return ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0)) ? 29 : 28;
  return days[constrain(month, 1, 12) - 1];
}

int toDisplayHour(int hr24, bool *isPM = nullptr) {
  if (isPM) *isPM = (hr24 >= 12);
  if (is24Hour) return hr24;
  int h = hr24 % 12;
  return (h == 0) ? 12 : h;
}

// non-blocking alarm & jukebox melody player
void updateAlarmAudio(bool isPreview = false) {
  unsigned long elapsed = millis() - alarmStartMs;
  bool gentlePhase = (!isPreview && ringingAlarmIdx >= 0 && alarms[ringingAlarmIdx].gradual && elapsed < 15000UL);

  if (gentlePhase) {
    setBuzzerFreq(((elapsed % 1500) < 80) ? BUZZER_FREQ : 0);
    return;
  }

  unsigned long t = elapsed % 2200;
  uint16_t freq = 0;

  if (activeToneId >= 11 && activeToneId < PLAYABLE_TONE_COUNT) {
    const MelodyEntry& m = EXTRA_MELODIES[activeToneId - 11];
    freq = sampleMelodyStep(m.steps, m.count, elapsed);
  } else {
    switch (activeToneId) {
      case 1:
        if      (t < 210)  freq = 1175;
        else if (t >= 230 && t < 440)  freq = 1319;
        else if (t >= 460 && t < 670)  freq = 1568;
        else if (t >= 690 && t < 930)  freq = 1760;
        else if (t >= 950 && t < 1160) freq = 1568;
        else if (t >= 1180 && t < 1390) freq = 1319;
        else if (t >= 1410 && t < 1720) freq = 1175;
        break;
      case 2:
        if      (t < 150)  freq = 932;
        else if (t >= 200 && t < 350)  freq = 932;
        else if (t >= 400 && t < 550)  freq = 932;
        else if (t >= 600 && t < 750)  freq = 932;
        else if (t >= 800 && t < 980)  freq = 988;
        else if (t >= 1010 && t < 1260) freq = 1245;
        else if (t >= 1310 && t < 1470) freq = 932;
        else if (t >= 1520 && t < 1700) freq = 932;
        break;
      case 3:
        if      (t < 140)  freq = 880;  else if (t >= 155 && t < 295)  freq = 1319;
        else if (t >= 310 && t < 450)  freq = 880;  else if (t >= 465 && t < 605)  freq = 1319;
        else if (t >= 620 && t < 760)  freq = 988;  else if (t >= 775 && t < 915)  freq = 1319;
        else if (t >= 930 && t < 1070) freq = 988;  else if (t >= 1085 && t < 1225) freq = 1319;
        else if (t >= 1240 && t < 1380) freq = 1047; else if (t >= 1395 && t < 1535) freq = 1319;
        else if (t >= 1550 && t < 1690) freq = 1175; else if (t >= 1705 && t < 1845) freq = 1319;
        else if (t >= 1860 && t < 2000) freq = 1047; else if (t >= 2015 && t < 2160) freq = 988;
        break;
      case 4:
        if      (t < 160)  freq = 1319;
        else if (t >= 200 && t < 360)  freq = 1319;
        else if (t >= 400 && t < 560)  freq = 1319;
        else if (t >= 600 && t < 740)  freq = 1175;
        else if (t >= 770 && t < 930)  freq = 1319;
        else if (t >= 960 && t < 1200) freq = 1568;
        else if (t >= 1240 && t < 1400) freq = 1319;
        else if (t >= 1430 && t < 1590) freq = 1175;
        else if (t >= 1620 && t < 1780) freq = 1047;
        else if (t >= 1810 && t < 2020) freq = 988;
        break;
      case 5:
        if      (t < 120)  freq = 659;
        else if (t >= 135 && t < 255)  freq = 784;
        else if (t >= 270 && t < 390)  freq = 1319;
        else if (t >= 405 && t < 525)  freq = 1047;
        else if (t >= 540 && t < 660)  freq = 1175;
        else if (t >= 675 && t < 920)  freq = 1568;
        break;
      case 6:
        if      (t < 105)  freq = 587;
        else if (t >= 125 && t < 230)  freq = 587;
        else if (t >= 250 && t < 460)  freq = 1175;
        else if (t >= 485 && t < 740)  freq = 880;
        else if (t >= 780 && t < 950)  freq = 831;
        else if (t >= 990 && t < 1160) freq = 784;
        else if (t >= 1200 && t < 1390) freq = 698;
        else if (t >= 1420 && t < 1540) freq = 587;
        else if (t >= 1560 && t < 1680) freq = 698;
        else if (t >= 1700 && t < 1860) freq = 784;
        break;
      case 7:
        if      (t < 260)  freq = 784;
        else if (t >= 300 && t < 560)  freq = 784;
        else if (t >= 600 && t < 860)  freq = 784;
        else if (t >= 900 && t < 1100) freq = 622;
        else if (t >= 1120 && t < 1230) freq = 932;
        else if (t >= 1250 && t < 1510) freq = 784;
        else if (t >= 1550 && t < 1750) freq = 622;
        else if (t >= 1770 && t < 1880) freq = 932;
        else if (t >= 1900 && t < 2150) freq = 784;
        break;
      case 8:
        if      (t < 130)  freq = 2637; else if (t < 260)  freq = 2349;
        else if (t < 480)  freq = 1480; else if (t < 700)  freq = 1661;
        else if (t < 830)  freq = 2217; else if (t < 960)  freq = 1976;
        else if (t < 1180) freq = 1175; else if (t < 1400) freq = 1319;
        else if (t < 1750) freq = 1976;
        break;
      case 9:
        if      (t < 280)  freq = 1046; else if (t < 560)  freq = 1318;
        else if (t < 840)  freq = 1568; else if (t < 1400) freq = 2093;
        break;
      case 10:
        if (t < 900) freq = 1100 + ((t / 25) * 45);
        else if (t >= 1050 && t < 1950) freq = 1100 + (((t - 1050) / 25) * 45);
        break;
      default:
        if ((t < 140) || (t >= 230 && t < 370) || (t >= 460 && t < 600)) freq = BUZZER_FREQ;
        break;
    }
  }

  setBuzzerFreq(freq);
}

// alarm and 3-hour TEET / chime checks
int getMinutesUntilNextAlarm(struct tm *now, int *nextIdxOut = nullptr) {
  int bestMins = 99999, bestIdx = -1;
  int nowTotalMin = now->tm_hour * 60 + now->tm_min;
  for (int i = 0; i < MAX_ALARMS; i++) {
    if (!alarms[i].active) continue;
    int almTotalMin = alarms[i].hour * 60 + alarms[i].minute;
    for (int dOffset = 0; dOffset < 7; dOffset++) {
      int wday = (now->tm_wday + dOffset) % 7;
      if (alarms[i].dayMask & (1 << wday)) {
        int diff = (dOffset * 1440) + (almTotalMin - nowTotalMin);
        if (diff <= 0) diff += 10080;
        if (diff < bestMins) { bestMins = diff; bestIdx = i; }
        break;
      }
    }
  }
  if (nextIdxOut) *nextIdxOut = bestIdx;
  return (bestIdx >= 0) ? bestMins : -1;
}

void triggerAlarm(int idx, struct tm *timeinfo) {
  pocketMode = false;
  torchMode = false;
  lastActivityMs = millis();
  ring = true; snooze = false; jukeboxPlaying = false;
  ringingAlarmIdx = idx;
  alarmStartMs = millis();
  uint8_t tChoice = (idx >= 0) ? alarms[idx].toneId : 0;
  activeToneId = (tChoice == TONE_COUNT - 1) ? ((timeinfo->tm_yday + idx) % (TONE_COUNT - 1)) : tChoice;
  activeAlarmQuote = pickContextualAlarmMessage(timeinfo->tm_hour, (int)millis() ^ timeinfo->tm_yday ^ (idx + 1));
}

void checkAlarms(struct tm *timeinfo) {
  if (ring) return;
  for (int i = 0; i < MAX_ALARMS; i++) {
    if (!alarms[i].active) continue;
    if ((alarms[i].dayMask & (1 << timeinfo->tm_wday)) && alarms[i].hour == timeinfo->tm_hour && alarms[i].minute == timeinfo->tm_min) {
      if (curr_ring_min != timeinfo->tm_min) {
        curr_ring_min = timeinfo->tm_min;
        if (alarms[i].routine == RT_ONCE) { alarms[i].active = false; saveAlarmToFlash(i); }
        triggerAlarm(i, timeinfo);
        return;
      }
    }
  }
  if (snooze && timeinfo->tm_hour == snoozetar_hr && timeinfo->tm_min == snoozetar_min && curr_ring_min != timeinfo->tm_min) {
    curr_ring_min = timeinfo->tm_min;
    triggerAlarm(ringingAlarmIdx, timeinfo);
  }
}

// 3-hour TEET and hourly chime (always plays even if key beeps are muted, unless in quiet hours)
void checkChimes(struct tm *timeinfo) {
  if (ring || jukeboxPlaying || chimeMode == 0 || isQuietNow(timeinfo->tm_hour)) return;
  bool isThreeHrTeet = ((timeinfo->tm_hour % 3 == 0) && (timeinfo->tm_min == 0));
  bool shouldChime = (chimeMode == 2) ? (timeinfo->tm_min == 0) : isThreeHrTeet;
  if (shouldChime && timeinfo->tm_sec <= 2) {
    if (lastChimeHour != timeinfo->tm_hour) {
      lastChimeHour = timeinfo->tm_hour;
      lastPlayedFreq = 0;
      if (isThreeHrTeet) {
        teetFlashUntilMs = millis() + 4000UL;
        tone(PIN_BUZZER, 2900, 120);
      } else {
        tone(PIN_BUZZER, BUZZER_FREQ, 75);
      }
    }
  } else if (timeinfo->tm_min != 0) {
    lastChimeHour = -1;
  }
}

// common ui drawing helpers
void drawHUDFrame(int x, int y, int w, int h, uint16_t fillCol, uint16_t frameCol, uint16_t cornerCol, int pct) {
  uint16_t fC = dimCol(fillCol, pct), bC = dimCol(frameCol, pct), cC = dimCol(cornerCol, pct);
  canvas.fillRect(x, y, w, h, fC);
  canvas.drawRect(x, y, w, h, bC);
  int c = 6;
  canvas.drawFastHLine(x, y, c, cC); canvas.drawFastVLine(x, y, c, cC);
  canvas.drawFastHLine(x + w - c, y, c, cC); canvas.drawFastVLine(x + w - 1, y, c, cC);
  canvas.drawFastHLine(x, y + h - 1, c, cC); canvas.drawFastVLine(x, y + h - c, c, cC);
  canvas.drawFastHLine(x + w - c, y + h - 1, c, cC); canvas.drawFastVLine(x + w - 1, y + h - c, c, cC);
}

void drawTopStatusBar(struct tm *timeinfo, BSDate bs, int pct, bool isCapped) {
  canvas.fillRect(0, 0, 284, 11, dimCol(th->bg, pct));
  canvas.setTextSize(1);

  canvas.setTextColor(dimCol(th->accent, pct));
  canvas.setCursor(3, 2);
  canvas.print(activePage == PAGE_FACE ? FACE_NAMES[activeFace] : PAGE_NAMES[activePage]);

  canvas.setTextColor(dimCol(th->accentSec, pct));
  canvas.setCursor(46, 2);
  canvas.print(THEME_MODE_LABELS[themeMode]);

  canvas.setTextColor(dimCol(muteKeyBeeps ? th->danger : (isCapped ? th->warn : th->textDim), pct));
  canvas.setCursor(80, 2);
  if (muteKeyBeeps) canvas.print("MUTE");
  else if (isCapped) canvas.printf("%d%%C", pct);
  else canvas.printf("%d%%", pct);

  if (millis() < teetFlashUntilMs) {
    canvas.setTextColor(dimCol(th->danger, pct));
    canvas.setCursor(108, 2);
    canvas.print("TEET!");
  } else {
    canvas.setTextColor(dimCol(th->warn, pct));
    canvas.setCursor(108, 2);
    canvas.printf("%d %s %02d %s", bs.year, BS_MONTHS_EN[bs.month - 1], bs.day, DAYS_SHORT[timeinfo->tm_wday]);
  }

  if (activePage == PAGE_FACE) {
    canvas.setTextColor(dimCol(th->textDim, pct));
    canvas.setCursor(236, 2);
    canvas.printf("T+%02dS", timeinfo->tm_sec);
  } else {
    bool isPM = false;
    int dispHr = toDisplayHour(timeinfo->tm_hour, &isPM);
    canvas.setTextColor(dimCol(th->textMain, pct));
    if (is24Hour) {
      canvas.setCursor(233, 2);
      canvas.printf("%02d:%02d:%02d", dispHr, timeinfo->tm_min, timeinfo->tm_sec);
    } else {
      canvas.setCursor(227, 2);
      canvas.printf("%02d:%02d:%02d%c", dispHr, timeinfo->tm_min, timeinfo->tm_sec, isPM ? 'P' : 'A');
    }
  }
}

void drawDynamicAlarmStrip(int x, int y, int w, struct tm *timeinfo, int pct) {
  if (snooze) {
    bool snzPM = false;
    int snzHr = toDisplayHour(snoozetar_hr, &snzPM);
    canvas.fillRoundRect(x, y, w, 14, 2, dimCol(th->warn, pct));
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->bg, pct)); canvas.setCursor(x + 12, y + 3);
    canvas.printf("SNOOZE >> %02d:%02d", snzHr, snoozetar_min);
    return;
  }
  int activeList[MAX_ALARMS], activeCount = 0;
  for (int i = 0; i < MAX_ALARMS; i++) if (alarms[i].active) activeList[activeCount++] = i;

  if (activeCount == 0) {
    canvas.drawRoundRect(x, y, w, 14, 2, dimCol(th->border, pct));
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(x + 10, y + 3);
    canvas.print("0 ALARMS | SW3:MENU");
  } else if (activeCount <= 5) {
    int pillW = (w - (activeCount - 1) * 3) / activeCount;
    for (int k = 0; k < activeCount; k++) {
      int idx = activeList[k];
      int px = x + k * (pillW + 3);
      canvas.fillRoundRect(px, y, pillW, 14, 2, dimCol(th->ok, pct));
      canvas.setTextSize(1); canvas.setTextColor(dimCol(th->bg, pct)); canvas.setCursor(px + 3, y + 3);
      if (activeCount <= 2) {
        bool aPM = false;
        int aHr = toDisplayHour(alarms[idx].hour, &aPM);
        canvas.printf("A%d %02d:%02d", idx + 1, aHr, alarms[idx].minute);
      } else canvas.printf("A%d", idx + 1);
    }
  } else {
    for (int i = 0; i < MAX_ALARMS; i++) {
      int bx = x + i * 10;
      if (alarms[i].active) canvas.fillRect(bx, y + 2, 8, 10, dimCol(th->ok, pct));
      else canvas.drawRect(bx, y + 2, 8, 10, dimCol(th->border, pct));
    }
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->accent, pct)); canvas.setCursor(x + 103, y + 3);
    canvas.printf("%d/10", activeCount);
  }
}

// watch faces (page 0)
void drawFaceCyber(struct tm *timeinfo, BSDate bs, int pct) {
  drawHUDFrame(2, 12, 146, 62, th->card, th->border, th->accent, pct);
  bool isPM = false;
  int dispHr = toDisplayHour(timeinfo->tm_hour, &isPM);
  canvas.setTextSize(4); canvas.setTextColor(dimCol(th->textMain, pct));
  canvas.setCursor(10, 18); canvas.printf("%02d", dispHr);
  canvas.setCursor(72, 18); canvas.printf("%02d", timeinfo->tm_min);

  bool pulse = (timeinfo->tm_sec % 2 == 0);
  canvas.fillRect(61, 24, 5, 5, dimCol(pulse ? th->accent : th->textDim, pct));
  canvas.fillRect(61, 36, 5, 5, dimCol(pulse ? th->accent : th->textDim, pct));

  canvas.setTextSize(1);
  canvas.setTextColor(dimCol(is24Hour ? th->textDim : th->accentSec, pct)); canvas.setCursor(124, 17);
  canvas.print(is24Hour ? "24H" : (isPM ? "PM" : "AM"));
  canvas.setTextColor(dimCol(th->accent, pct)); canvas.setCursor(125, 27); canvas.printf("%02d", timeinfo->tm_sec);
  canvas.drawRect(129, 37, 5, 14, dimCol(th->border, pct));
  int fillH = map(timeinfo->tm_sec, 0, 59, 1, 12);
  canvas.fillRect(130, 50 - fillH, 3, fillH, dimCol(th->accent, pct));

  drawDynamicAlarmStrip(8, 55, 134, timeinfo, pct);

  drawHUDFrame(152, 12, 130, 62, th->card, th->border, th->accentSec, pct);
  if (bmeOk) {
    canvas.setTextSize(2); canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(158, 17); canvas.print(calTempC, 1);
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->accent, pct)); canvas.print((char)247); canvas.print("C");
    canvas.setTextSize(2); canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(234, 17); canvas.printf("%2.0f", calHumPct);
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->accentSec, pct)); canvas.print("%");
    canvas.drawFastHLine(158, 36, 118, dimCol(th->border, pct));
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(158, 40); canvas.print("AIR:");
    canvas.setTextColor(dimCol(iaqScore <= 150 ? th->ok : th->warn, pct)); canvas.print(getAirQualityWord());

    int bars = constrain(map(iaqScore, 300, 20, 1, 5), 1, 5);
    uint16_t iaqCol = dimCol((iaqScore <= 150) ? th->ok : ((iaqScore <= 240) ? th->warn : th->danger), pct);
    canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(158, 56); canvas.print("IAQ");
    for (int b = 0; b < 5; b++) {
      int bx = 180 + b * 11;
      if (b < bars) canvas.fillRect(bx, 54, 9, 11, iaqCol);
      else canvas.drawRect(bx, 54, 9, 11, dimCol(th->border, pct));
    }
    canvas.setTextColor(iaqCol); canvas.setCursor(238, 56); canvas.print(getTempComfortWord());
  } else {
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->danger, pct)); canvas.setCursor(166, 36); canvas.print("BME680 OFFLINE");
  }
}

void drawFaceNepali(struct tm *timeinfo, BSDate bs, int pct) {
  bool lightBg = (th == &LIGHT_THEME);
  uint16_t simrikRed = dimCol(lightBg ? 0x9800 : 0xE8A4, pct);
  uint16_t saffronGold = dimCol(lightBg ? 0x001F : 0xFD60, pct);
  uint16_t snowCap = dimCol(lightBg ? 0x03E0 : 0x5F7F, pct);
  drawHUDFrame(2, 12, 280, 62, th->card, lightBg ? 0x9800 : 0xE8A4, lightBg ? 0x001F : 0xFD60, pct);

  canvas.drawLine(152, 68, 168, 46, saffronGold); canvas.drawLine(168, 46, 184, 68, saffronGold);
  canvas.drawLine(163, 53, 168, 46, snowCap); canvas.drawLine(168, 46, 173, 53, snowCap);
  canvas.drawLine(176, 68, 189, 52, simrikRed); canvas.drawLine(189, 52, 202, 68, simrikRed);

  bool isPM = false;
  int dispHr = toDisplayHour(timeinfo->tm_hour, &isPM);
  canvas.drawBitmap(10, 20, DEV_DIGITS[dispHr / 10], 16, 24, dimCol(th->textMain, pct));
  canvas.drawBitmap(28, 20, DEV_DIGITS[dispHr % 10], 16, 24, dimCol(th->textMain, pct));
  canvas.fillCircle(49, 27, 2, simrikRed); canvas.fillCircle(49, 37, 2, simrikRed);
  canvas.drawBitmap(55, 20, DEV_DIGITS[timeinfo->tm_min / 10], 16, 24, dimCol(th->textMain, pct));
  canvas.drawBitmap(73, 20, DEV_DIGITS[timeinfo->tm_min % 10], 16, 24, dimCol(th->textMain, pct));

  canvas.setTextSize(1); canvas.setTextColor(saffronGold); canvas.setCursor(98, 22); canvas.printf("BS %d", bs.year);
  canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(98, 34); canvas.printf("%s %02d", BS_MONTHS_EN[bs.month - 1], bs.day);
  drawDynamicAlarmStrip(8, 55, 134, timeinfo, pct);

  canvas.setTextColor(saffronGold); canvas.setCursor(154, 18); canvas.printf("NEPAL // %s", DAYS_SHORT[timeinfo->tm_wday]);
  canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(154, 30); canvas.printf("AD %04d-%02d-%02d", timeinfo->tm_year + 1900, timeinfo->tm_mon + 1, timeinfo->tm_mday);
  if (bmeOk) { canvas.setTextColor(dimCol(th->ok, pct)); canvas.setCursor(208, 57); canvas.printf("%.1fC %.0fm", calTempC, altitudeM); }
}

// Chrono: AD date placed directly below the big HH:MM time in the free lower-left area
void drawFaceChrono(struct tm *timeinfo, BSDate bs, int pct) {
  drawHUDFrame(2, 12, 280, 62, th->card, th->border, th->accent, pct);
  bool isPM = false;
  int dispHr = toDisplayHour(timeinfo->tm_hour, &isPM);
  canvas.setTextSize(4); canvas.setTextColor(dimCol(th->textMain, pct));
  canvas.setCursor(12, 16); canvas.printf("%02d", dispHr);
  canvas.setCursor(74, 16); canvas.printf("%02d", timeinfo->tm_min);
  bool pulse = (timeinfo->tm_sec % 2 == 0);
  canvas.fillRect(63, 22, 5, 5, dimCol(pulse ? th->accent : th->textDim, pct));
  canvas.fillRect(63, 34, 5, 5, dimCol(pulse ? th->accent : th->textDim, pct));

  // AD date below time
  canvas.setTextSize(1); canvas.setTextColor(dimCol(th->warn, pct));
  canvas.setCursor(12, 56);
  canvas.printf("AD %04d-%02d-%02d", timeinfo->tm_year + 1900, timeinfo->tm_mon + 1, timeinfo->tm_mday);

  int nextIdx = -1;
  int minsLeft = getMinutesUntilNextAlarm(timeinfo, &nextIdx);
  canvas.drawFastVLine(146, 16, 54, dimCol(th->border, pct));
  canvas.setTextSize(1); canvas.setTextColor(dimCol(th->accentSec, pct)); canvas.setCursor(154, 18);
  if (minsLeft >= 0) {
    bool aPM = false;
    int aHr = toDisplayHour(alarms[nextIdx].hour, &aPM);
    canvas.printf("NEXT: A%d (%02d:%02d)", nextIdx + 1, aHr, alarms[nextIdx].minute);
    canvas.setTextSize(2); canvas.setTextColor(dimCol(th->ok, pct)); canvas.setCursor(154, 31);
    canvas.printf("IN %02dH %02dM", minsLeft / 60, minsLeft % 60);
  } else {
    canvas.print("ALARM ROUTINE");
    canvas.setTextSize(2); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(154, 31); canvas.print("ALL MUTED");
  }
  canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(154, 56);
  if (bmeOk) canvas.printf("%.1fC | %.0f%% | %.0fm", calTempC, calHumPct, altitudeM);
  else canvas.printf("BS %d-%02d-%02d", bs.year, bs.month, bs.day);
}

// Analog: BS date replaced with AD date
void drawFaceAnalog(struct tm *timeinfo, BSDate bs, int pct) {
  (void)bs;
  drawHUDFrame(2, 12, 74, 62, th->card, th->border, th->accent, pct);
  int cx = 39, cy = 43, r = 26;
  canvas.drawCircle(cx, cy, r, dimCol(th->accent, pct));
  for (int i = 0; i < 12; i++) {
    float a = i * 30.0f * DEG_TO_RAD;
    canvas.drawPixel(cx + sinf(a) * (r - 3), cy - cosf(a) * (r - 3), dimCol(th->textDim, pct));
  }
  float hrAng = ((timeinfo->tm_hour % 12) + timeinfo->tm_min / 60.0f) * 30.0f * DEG_TO_RAD;
  float minAng = timeinfo->tm_min * 6.0f * DEG_TO_RAD;
  float secAng = timeinfo->tm_sec * 6.0f * DEG_TO_RAD;
  canvas.drawLine(cx, cy, cx + sinf(hrAng) * 13, cy - cosf(hrAng) * 13, dimCol(th->warn, pct));
  canvas.drawLine(cx, cy, cx + sinf(minAng) * 19, cy - cosf(minAng) * 19, dimCol(th->textMain, pct));
  canvas.drawLine(cx, cy, cx + sinf(secAng) * 21, cy - cosf(secAng) * 21, dimCol(th->accentSec, pct));
  canvas.fillCircle(cx, cy, 2, dimCol(th->accentSec, pct));

  drawHUDFrame(80, 12, 202, 62, th->card, th->border, th->accentSec, pct);
  bool isPM = false;
  int dispHr = toDisplayHour(timeinfo->tm_hour, &isPM);
  canvas.setTextSize(2); canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(88, 17); canvas.printf("%02d:%02d", dispHr, timeinfo->tm_min);
  canvas.setTextSize(1); canvas.setTextColor(dimCol(th->warn, pct)); canvas.setCursor(164, 21);
  canvas.printf("AD %04d-%02d-%02d", timeinfo->tm_year + 1900, timeinfo->tm_mon + 1, timeinfo->tm_mday);
  if (bmeOk) { canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(88, 39); canvas.printf("%.1fC | %s | %.0fm", calTempC, getAirQualityWord(), altitudeM); }
  drawDynamicAlarmStrip(88, 54, 186, timeinfo, pct);
}

// bme680 climate and altitude screen (page 1)
void drawPageAtmosLab(int pct) {
  if (!bmeOk) {
    drawHUDFrame(2, 12, 280, 62, th->card, th->border, th->danger, pct);
    canvas.setTextSize(2); canvas.setTextColor(dimCol(th->danger, pct)); canvas.setCursor(44, 34); canvas.print("SENSOR OFFLINE");
    return;
  }
  drawHUDFrame(2, 12, 138, 29, th->card, th->border, th->accent, pct);
  canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(8, 15); canvas.print("TEMP");
  canvas.setTextColor(dimCol(th->accent, pct)); canvas.setCursor(88, 15); canvas.print(getTempComfortWord());
  canvas.setTextSize(2); canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(8, 24); canvas.printf("%.1f%cC", calTempC, (char)247);

  drawHUDFrame(144, 12, 138, 29, th->card, th->border, th->accentSec, pct);
  canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(150, 15); canvas.print("HUMIDITY");
  canvas.setTextColor(dimCol(th->accentSec, pct)); canvas.setCursor(236, 15); canvas.print(getHumidityComfortWord());
  canvas.setTextSize(2); canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(150, 24); canvas.printf("%.0f%%", calHumPct);

  uint16_t airCol = (iaqScore <= 150) ? th->ok : ((iaqScore <= 240) ? th->warn : th->danger);
  drawHUDFrame(2, 44, 138, 30, th->card, th->border, airCol, pct);
  canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(8, 47); canvas.print("ROOM AIR");
  canvas.setTextColor(dimCol(airCol, pct)); canvas.setCursor(86, 47); canvas.printf("IAQ %d", iaqScore);
  canvas.setTextSize(2); canvas.setTextColor(dimCol(airCol, pct)); canvas.setCursor(8, 56); canvas.print(getAirQualityWord());

  drawHUDFrame(144, 44, 138, 30, th->card, th->border, th->warn, pct);
  canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(150, 47); canvas.print("ALTITUDE");
  canvas.setTextColor(dimCol(th->ok, pct)); canvas.setCursor(214, 47); canvas.printf("%.0fhPa", pressHpa);
  canvas.setTextSize(2); canvas.setTextColor(dimCol(th->warn, pct)); canvas.setCursor(150, 56); canvas.printf("%.0fm", altitudeM);
  canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(224, 60); canvas.print(getWeatherOutlookWord());
}

// exam and lecture timer screen (page 2)
void drawPageExamTimer(int pct) {
  drawHUDFrame(2, 12, 280, 62, th->card, th->border, examRunning ? th->ok : th->accent, pct);
  canvas.setTextSize(1);
  canvas.setTextColor(dimCol(th->accent, pct));
  canvas.setCursor(10, 16);
  canvas.print(EXAM_NAMES[examPresetIdx]);

  canvas.setTextColor(dimCol(examSilentMode ? th->warn : th->accentSec, pct));
  canvas.setCursor(184, 16);
  canvas.print(examSilentMode ? "[SILENT FLASH]" : "[BUZZER ON]");

  unsigned long dispSec = (examPresetIdx == 6) ? stopwatchSec : (unsigned long)max(0, examRemainSec);
  int hh = dispSec / 3600;
  int mm = (dispSec % 3600) / 60;
  int ss = dispSec % 60;

  canvas.setTextSize(3);
  canvas.setTextColor(dimCol(examRunning ? th->ok : th->textMain, pct));
  canvas.setCursor(10, 29);
  if (hh > 0) canvas.printf("%d:%02d:%02d", hh, mm, ss);
  else canvas.printf("%02d:%02d", mm, ss);

  canvas.setTextSize(1);
  canvas.setTextColor(dimCol(th->textDim, pct));
  if (!examRunning && examPresetIdx == 5) {
    canvas.setCursor(148, 31); canvas.print("[SW1] +5M   [SW2] -1M");
    canvas.setCursor(148, 44); canvas.print("[SW3] START [SW1+2] NEXT");
  } else {
    canvas.setCursor(148, 31); canvas.print(examRunning ? "[SW1] RESET" : "[SW1] PRESET");
    canvas.setCursor(148, 44); canvas.print("[SW2] SILENT/SOUND");
  }
  canvas.setCursor(148, 57);
  canvas.print("[SW3] RUN [SW3+4] HOME");
}

// 4-4-4-4 box breathing screen (page 3)
void drawPageBoxBreathing(int pct) {
  drawHUDFrame(2, 12, 280, 62, th->card, th->border, th->accentSec, pct);

  const char* phases[4] = {"INHALE SLOWLY", "HOLD BREATH", "EXHALE SLOWLY", "HOLD EMPTY"};
  uint16_t pCols[4] = {th->accent, th->warn, th->ok, th->accentSec};

  int phase = 0;
  float progress = 0.0f;
  int secLeft = 4;

  if (breatheRunning) {
    unsigned long cycleMs = (millis() - breatheStartMs) % 16000UL;
    phase = cycleMs / 4000UL;
    unsigned long inPhaseMs = cycleMs % 4000UL;
    secLeft = 4 - (inPhaseMs / 1000UL);
    float rawProg = inPhaseMs / 4000.0f;
    if (phase == 0) progress = rawProg;
    else if (phase == 1) progress = 1.0f;
    else if (phase == 2) progress = 1.0f - rawProg;
    else progress = 0.0f;

    if (phase != lastBreathePhase) {
      lastBreathePhase = phase;
      if (breatheTickSound && !muteKeyBeeps) {
        lastPlayedFreq = 0;
        tone(PIN_BUZZER, (phase == 0) ? 1800 : 1400, 14);
      }
    }
  }

  canvas.setTextSize(2);
  canvas.setTextColor(dimCol(breatheRunning ? pCols[phase] : th->textMain, pct));
  canvas.setCursor(10, 17);
  if (breatheRunning) canvas.printf("%s (%ds)", phases[phase], secLeft);
  else canvas.print("4-4-4-4 BOX BREATHE");

  int barW = 260, barH = 16, barX = 12, barY = 39;
  canvas.drawRect(barX, barY, barW, barH, dimCol(th->border, pct));
  int fillW = 12 + (int)(progress * (barW - 16));
  canvas.fillRect(barX + 2, barY + 2, fillW, barH - 4, dimCol(breatheRunning ? pCols[phase] : th->accent, pct));

  canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(10, 60);
  canvas.printf("[SW1] %s  [SW2] TICK:%s  [SW3+4] HOME",
                breatheRunning ? "PAUSE" : "START", breatheTickSound ? "ON" : "OFF");
}

// melody jukebox screen (page 4)
void drawPageJukebox(int pct) {
  drawHUDFrame(2, 12, 280, 62, th->card, th->border, jukeboxPlaying ? th->ok : th->accent, pct);

  canvas.setTextSize(1);
  canvas.setTextColor(dimCol(jukeboxPlaying ? th->ok : th->textDim, pct));
  canvas.setCursor(10, 16);
  canvas.printf("SHUVABIHANI JUKEBOX [%02d/%02d]", jukeboxTrack + 1, PLAYABLE_TONE_COUNT);

  canvas.setTextSize(2);
  canvas.setTextColor(dimCol(th->accentSec, pct));
  canvas.setCursor(10, 29);
  canvas.print(TONE_NAMES[jukeboxTrack]);

  for (int b = 0; b < 8; b++) {
    int bx = 196 + b * 10;
    int h = jukeboxPlaying ? (4 + ((millis() / 60 + b * 7) % 24)) : 3;
    canvas.fillRect(bx, 46 - h, 7, h, dimCol(jukeboxPlaying ? th->ok : th->border, pct));
  }

  canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(10, 56);
  canvas.printf("[SW1/2] TRACK  [SW3] %s  [SW3+4] HOME", jukeboxPlaying ? "STOP" : "PLAY");
}

// arcade mini-games screen (page 5) - Dino, Star Fighter, Solo Pong, Neon Snake
void resetGame(int g) {
  if (g == GAME_DINO) {
    dinoY = 50.0f; dinoVelY = 0.0f; cactusX = 280; cactusH = 14; cactusPattern = 0; dinoScore = 0; dinoOver = false;
  } else if (g == GAME_STAR) {
    shipY = 40; starScore = 0; starOver = false;
    for (int i = 0; i < 4; i++) { bulletX[i] = -1; enemyX[i] = 280 + i * 55; enemyY[i] = 18 + (i * 13) % 44; }
  } else if (g == GAME_PONG) {
    paddleY = 34; ballX = 142.0f; ballY = 40.0f; ballVX = -3.4f; ballVY = 2.0f; pongScore = 0; pongOver = false;
  } else {
    snakeLen = 4; snakeDir = 0; snakeScore = 0; snakeOver = false;
    for (int i = 0; i < snakeLen; i++) { snakeX[i] = 80 - i * 8; snakeY[i] = 40; }
    foodX = 188; foodY = 40;
  }
}

void drawArcadeLobby(int pct) {
  drawHUDFrame(2, 12, 280, 62, th->card, th->border, th->warn, pct);
  canvas.setTextSize(1); canvas.setTextColor(dimCol(th->warn, pct)); canvas.setCursor(10, 16);
  canvas.printf("SHUVABIHANI ARCADE [%d/%d]", selectedGame + 1, GAME_COUNT);

  canvas.setTextSize(2); canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(10, 29);
  canvas.print(GAME_NAMES[selectedGame]);

  canvas.setTextSize(1); canvas.setTextColor(dimCol(th->ok, pct)); canvas.setCursor(184, 33);
  if (selectedGame == GAME_DINO) canvas.printf("BEST: %d", dinoHigh);
  else if (selectedGame == GAME_STAR) canvas.printf("BEST: %d", starHigh);
  else if (selectedGame == GAME_PONG) canvas.printf("BEST: %d", pongHigh);
  else canvas.printf("BEST: %d", snakeHigh);

  canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(10, 56);
  canvas.print("[SW1/2] GAME  [SW3] PLAY  [SW3+4] HOME");
}

void drawPixelDino(int x, int y, bool legStep, int pct) {
  uint16_t col = dimCol(th->ok, pct);
  // tail + body + neck + head
  canvas.fillRect(x, y + 6, 4, 4, col);
  canvas.fillRect(x + 3, y + 4, 7, 7, col);
  canvas.fillRect(x + 7, y + 1, 4, 5, col);
  canvas.fillRect(x + 8, y, 7, 5, col);
  // eye
  canvas.drawPixel(x + 12, y + 1, dimCol(th->bg, pct));
  // animated legs
  if (legStep) {
    canvas.fillRect(x + 4, y + 11, 2, 4, col);
    canvas.fillRect(x + 8, y + 11, 2, 2, col);
  } else {
    canvas.fillRect(x + 4, y + 11, 2, 2, col);
    canvas.fillRect(x + 8, y + 11, 2, 4, col);
  }
}

void drawCactusObstacle(int x, int h, int pat, int pct) {
  uint16_t col = dimCol(th->danger, pct);
  int baseY = 66;
  canvas.fillRect(x + 3, baseY - h, 4, h, col);
  canvas.fillRect(x, baseY - h + 4, 3, 2, col);
  canvas.drawFastVLine(x, baseY - h + 1, 4, col);
  canvas.fillRect(x + 7, baseY - h + 6, 3, 2, col);
  canvas.drawFastVLine(x + 9, baseY - h + 3, 4, col);
  if (pat == 1) {
    canvas.fillRect(x + 12, baseY - h + 3, 3, h - 3, col);
  }
}

void stepAndDrawGame(bool bt1, bool bt2, bool bt3, int pct) {
  if (selectedGame == GAME_DINO) {
    if (dinoOver) {
      if (bt1 || bt3) { resetGame(GAME_DINO); lastBtnMs = millis(); lastActivityMs = millis(); }
    } else {
      lastActivityMs = millis();
      if ((bt1 || bt3) && dinoY >= 49.5f) {
        dinoVelY = -6.5f;
        beepKey(12, 1650, 18);
      }
      dinoY += dinoVelY;
      dinoVelY += 0.58f;
      if (dinoY >= 50.0f) { dinoY = 50.0f; dinoVelY = 0.0f; }

      int speed = 5 + min(7, dinoScore / 150);
      cactusX -= speed;
      if (cactusX < -16) {
        cactusX = 284 + random(0, 45);
        cactusH = random(12, 18);
        cactusPattern = random(0, 2);
        dinoScore += 10;
      }
      dinoScore++;

      int obsW = (cactusPattern == 1) ? 15 : 10;
      if (cactusX < 40 && cactusX + obsW > 27 && (dinoY + 15) > (66 - cactusH)) {
        dinoOver = true;
        lastActivityMs = millis();
        if (dinoScore > dinoHigh) { dinoHigh = dinoScore; prefs.putInt("g_dino", dinoHigh); }
        beepKey(12, 620, 120);
      }
    }

    canvas.drawFastHLine(0, 66, 284, dimCol(th->accent, pct));
    for (int gx = (millis() / 30) % 12; gx < 284; gx += 12) {
      canvas.drawPixel(gx, 69, dimCol(th->textDim, pct));
    }
    drawPixelDino(26, (int)dinoY, ((millis() / 110) % 2 == 0), pct);
    drawCactusObstacle(cactusX, cactusH, cactusPattern, pct);
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(6, 14);
    canvas.printf("DINO // SCORE:%d  HI:%d", dinoScore, dinoHigh);
    if (dinoOver) {
      canvas.setTextSize(2); canvas.setTextColor(dimCol(th->danger, pct)); canvas.setCursor(36, 30); canvas.print("CRASHED! SW3:RETRY");
    }
  } else if (selectedGame == GAME_STAR) {
    if (starOver) {
      if (bt1 || bt3) { resetGame(GAME_STAR); lastBtnMs = millis(); lastActivityMs = millis(); }
    } else {
      lastActivityMs = millis();
      if (bt1 && shipY > 16) shipY -= 4;
      if (bt2 && shipY < 62) shipY += 4;
      if (bt3) {
        for (int i = 0; i < 4; i++) {
          if (bulletX[i] < 0) { bulletX[i] = 28; bulletY[i] = shipY + 4; beepKey(12, 2400, 10); break; }
        }
      }
      for (int i = 0; i < 4; i++) {
        if (bulletX[i] >= 0) { bulletX[i] += 9; if (bulletX[i] > 284) bulletX[i] = -1; }
        enemyX[i] -= (3 + min(4, starScore / 100));
        if (enemyX[i] < 14) {
          starOver = true;
          lastActivityMs = millis();
          if (starScore > starHigh) { starHigh = starScore; prefs.putInt("g_star", starHigh); }
          beepKey(12, 580, 140);
        }
        for (int b = 0; b < 4; b++) {
          if (bulletX[b] >= 0 && abs(bulletX[b] - enemyX[i]) < 11 && abs(bulletY[b] - enemyY[i]) < 9) {
            bulletX[b] = -1;
            enemyX[i] = 284 + random(10, 70);
            enemyY[i] = random(18, 60);
            starScore += 10;
            beepKey(12, 1250, 15);
          }
        }
      }
    }

    for (int s = 0; s < 12; s++) {
      canvas.drawPixel((s * 27 + (millis() / 25)) % 284, 16 + (s * 9) % 54, dimCol(th->textDim, pct));
    }
    // fighter craft
    canvas.fillTriangle(10, shipY, 10, shipY + 10, 25, shipY + 5, dimCol(th->accent, pct));
    canvas.fillRect(12, shipY + 3, 6, 4, dimCol(th->warn, pct));
    for (int i = 0; i < 4; i++) {
      if (bulletX[i] >= 0) canvas.fillRect(bulletX[i], bulletY[i], 7, 2, dimCol(th->warn, pct));
      canvas.fillRect(enemyX[i], enemyY[i], 10, 8, dimCol(th->danger, pct));
      canvas.fillRect(enemyX[i] + 2, enemyY[i] + 2, 4, 4, dimCol(th->accentSec, pct));
    }
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(6, 14);
    canvas.printf("FIGHTER // KILLS:%d  HI:%d", starScore, starHigh);
    if (starOver) {
      canvas.setTextSize(2); canvas.setTextColor(dimCol(th->danger, pct)); canvas.setCursor(32, 30); canvas.print("BREACHED! SW3:RETRY");
    }
  } else if (selectedGame == GAME_PONG) {
    if (pongOver) {
      if (bt1 || bt3) { resetGame(GAME_PONG); lastBtnMs = millis(); lastActivityMs = millis(); }
    } else {
      lastActivityMs = millis();
      if (bt1 && paddleY > 14) paddleY -= 4;
      if (bt2 && paddleY < 56) paddleY += 4;

      ballX += ballVX;
      ballY += ballVY;
      if (ballY <= 14) { ballY = 14; ballVY = fabsf(ballVY); beepKey(12, 1500, 10); }
      if (ballY >= 71) { ballY = 71; ballVY = -fabsf(ballVY); beepKey(12, 1500, 10); }
      if (ballX >= 278) { ballX = 278; ballVX = -fabsf(ballVX); beepKey(12, 1700, 10); }

      if (ballVX < 0 && ballX <= 22 && ballX >= 14 && ballY >= paddleY - 2 && ballY <= paddleY + 18) {
        ballX = 23;
        ballVX = fabsf(ballVX) + 0.15f;
        pongScore += 10;
        if (pongScore > pongHigh) { pongHigh = pongScore; prefs.putInt("g_pong", pongHigh); }
        beepKey(12, 2100, 14);
      }
      if (ballX < 6) {
        pongOver = true;
        beepKey(12, 650, 120);
      }
    }

    canvas.drawRect(8, 12, 274, 62, dimCol(th->border, pct));
    canvas.fillRect(14, paddleY, 4, 16, dimCol(th->accent, pct));
    canvas.fillCircle((int)ballX, (int)ballY, 3, dimCol(th->warn, pct));
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(100, 15);
    canvas.printf("PONG // PTS:%d  HI:%d", pongScore, pongHigh);
    if (pongOver) {
      canvas.setTextSize(2); canvas.setTextColor(dimCol(th->danger, pct)); canvas.setCursor(44, 32); canvas.print("MISSED! SW3:RETRY");
    }
  } else { // NEON SNAKE
    if (snakeOver) {
      if (bt1 || bt3) { resetGame(GAME_SNAKE); lastBtnMs = millis(); lastActivityMs = millis(); }
    } else {
      lastActivityMs = millis();
      if (bt1) { snakeDir = (snakeDir + 3) % 4; lastBtnMs = millis(); }
      else if (bt2) { snakeDir = (snakeDir + 1) % 4; lastBtnMs = millis(); }

      int nx = snakeX[0], ny = snakeY[0];
      if (snakeDir == 0) nx += 7;
      else if (snakeDir == 1) ny += 7;
      else if (snakeDir == 2) nx -= 7;
      else ny -= 7;

      if (nx < 8 || nx > 272 || ny < 15 || ny > 66) {
        snakeOver = true;
        beepKey(12, 600, 120);
      } else {
        bool ate = (abs(nx - foodX) < 6 && abs(ny - foodY) < 6);
        int newLen = ate ? min(36, snakeLen + 1) : snakeLen;
        for (int i = newLen - 1; i > 0; i--) { snakeX[i] = snakeX[i - 1]; snakeY[i] = snakeY[i - 1]; }
        snakeX[0] = nx; snakeY[0] = ny; snakeLen = newLen;
        if (ate) {
          snakeScore += 10;
          if (snakeScore > snakeHigh) { snakeHigh = snakeScore; prefs.putInt("g_snk", snakeHigh); }
          foodX = 20 + random(0, 34) * 7;
          foodY = 20 + random(0, 6) * 7;
          beepKey(12, 2200, 18);
        }
      }
    }

    canvas.drawRect(6, 13, 272, 60, dimCol(th->border, pct));
    canvas.fillRect(foodX, foodY, 6, 6, dimCol(th->danger, pct));
    for (int i = 0; i < snakeLen; i++) {
      canvas.fillRect(snakeX[i], snakeY[i], 6, 6, dimCol((i == 0) ? th->warn : th->ok, pct));
    }
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(12, 15);
    canvas.printf("SNAKE // SCORE:%d  HI:%d", snakeScore, snakeHigh);
    if (snakeOver) {
      canvas.setTextSize(2); canvas.setTextColor(dimCol(th->danger, pct)); canvas.setCursor(38, 32); canvas.print("GAME OVER! SW3:RETRY");
    }
  }
}

// 22-mode full-screen billboards and visuals gallery (page 6, runs indefinitely)
void drawBillboardOverlayTime(struct tm *timeinfo, int pct) {
  bool isPM = false;
  int dispHr = toDisplayHour(timeinfo->tm_hour, &isPM);
  char hhmm[8];
  if (is24Hour) {
    snprintf(hhmm, sizeof(hhmm), "%02d:%02d", dispHr, timeinfo->tm_min);
  } else {
    snprintf(hhmm, sizeof(hhmm), "%02d:%02d%c", dispHr, timeinfo->tm_min, isPM ? 'P' : 'A');
  }

  int textW = strlen(hhmm) * 6;
  int boxW = textW + 8;
  int boxH = 12;
  int boxX = 284 - boxW - 3;
  int boxY = 3;

  canvas.fillRoundRect(boxX, boxY, boxW, boxH, 2, dimCol(0x0000, pct));
  canvas.drawRoundRect(boxX, boxY, boxW, boxH, 2, dimCol(0x4208, pct));
  canvas.setTextSize(1);
  canvas.setTextColor(dimCol(0xFFFF, pct));
  canvas.setCursor(boxX + 4, boxY + 2);
  canvas.print(hhmm);
}

void drawInstaIcon(int x, int y, uint16_t frameCol, uint16_t detailCol) {
  canvas.drawRoundRect(x, y, 10, 10, 3, frameCol);
  canvas.drawCircle(x + 5, y + 5, 2, detailCol);
  canvas.fillRect(x + 7, y + 2, 2, 2, detailCol);
}

void drawVisualsGallery(struct tm *timeinfo, int pct) {
  if (visualAutoCycle && (millis() - lastVisualSwitchMs > VISUAL_STAY_MS)) {
    lastVisualSwitchMs = millis();
    visualIdx = (visualIdx + 1) % VISUAL_COUNT;
    factIndex = (factIndex + 1) % FACT_COUNT;
    marqueeScrollX = 0;
  }

  float t = millis() * 0.004f;

  if (visualIdx == 0) {
    uint16_t pal[4] = {0x07FF, 0xF81F, 0x07E0, 0xFFE0};
    for (int x = 0; x < 284; x += 6) {
      for (int y = 0; y < 76; y += 5) {
        float v = sinf(x * 0.04f + t) + cosf(y * 0.11f - t * 1.3f);
        int idx = ((int)((v + 2.0f) * 2.0f)) & 3;
        canvas.fillRect(x, y, 6, 5, dimCol(pal[idx], pct));
      }
    }
    canvas.fillRect(4, 4, 88, 11, dimCol(0x0000, pct));
    canvas.setTextSize(1); canvas.setTextColor(dimCol(0x07FF, pct)); canvas.setCursor(7, 6);
    canvas.print("PLASMA MATRIX");
  }
  else if (visualIdx == 1) {
    drawHUDFrame(0, 0, 284, 76, 0x0000, th->border, th->accent, pct);
    for (int b = 0; b < 16; b++) {
      float target = jukeboxPlaying
        ? (12.0f + 46.0f * fabsf(sinf(t * 2.5f + b * 0.55f) * cosf(t * 1.3f - b * 0.3f)))
        : (8.0f + 42.0f * fabsf(sinf(t * 1.4f + b * 0.45f)));
      eqLevels[b] = eqLevels[b] * 0.55f + target * 0.45f;
      if (eqLevels[b] > eqPeaks[b]) eqPeaks[b] = eqLevels[b];
      else eqPeaks[b] = max(4.0f, eqPeaks[b] - 0.8f);

      int bx = 14 + b * 16;
      int h = (int)eqLevels[b];
      uint16_t barCol = (h > 40) ? 0xF800 : ((h > 25) ? 0xFFE0 : 0x07E0);
      canvas.fillRect(bx, 72 - h, 12, h, dimCol(barCol, pct));
      canvas.fillRect(bx, 70 - (int)eqPeaks[b], 12, 2, dimCol(0xFFFF, pct));
    }
    canvas.setTextSize(1); canvas.setTextColor(dimCol(0x07FF, pct)); canvas.setCursor(10, 6);
    canvas.print("16-BAND SPECTRUM EQ");
  }
  else if (visualIdx == 2) {
    canvas.fillRect(0, 0, 284, 18, dimCol(0x1008, pct));
    canvas.fillRect(0, 18, 284, 18, dimCol(0x6010, pct));
    canvas.fillRect(0, 36, 284, 18, dimCol(0xD260, pct));
    canvas.fillRect(0, 54, 284, 22, dimCol(0x0192, pct));

    canvas.fillCircle(225, 16, 6, dimCol(0xFFE0, pct));
    canvas.fillCircle(228, 14, 5, dimCol(0x1008, pct));
    canvas.fillCircle(142, 44, 14, dimCol(0xFD20, pct));
    for (int s = 0; s < 10; s++) canvas.drawPixel(14 + s * 24, 10 + (s % 3) * 4, dimCol(0xFFFF, pct));

    canvas.fillTriangle(10, 54, 72, 16, 134, 54, dimCol(0x2128, pct));
    canvas.fillTriangle(59, 24, 72, 16, 85, 24, dimCol(0xFFFF, pct));
    canvas.fillTriangle(92, 54, 164, 12, 236, 54, dimCol(0x18E6, pct));
    canvas.fillTriangle(147, 21, 164, 12, 181, 21, dimCol(0xFFFF, pct));
    canvas.fillTriangle(188, 54, 244, 24, 284, 54, dimCol(0x296A, pct));

    for (int r = 0; r < 5; r++) {
      int rw = 28 - r * 4;
      canvas.drawFastHLine(142 - rw / 2 + (int)(sinf(t * 2 + r) * 3), 57 + r * 3, rw, dimCol(0xFD20, pct));
    }
    canvas.setTextSize(1); canvas.setTextColor(dimCol(0xFFFF, pct)); canvas.setCursor(8, 6);
    canvas.print("HIMALAYA // DUSK");
  }
  else if (visualIdx == 3) {
    canvas.fillScreen(0x0000);
    for (int i = 0; i < 28; i++) {
      starZ[i] -= 1.8f;
      if (starZ[i] <= 1.0f) {
        starX[i] = random(-140, 140);
        starY[i] = random(-38, 38);
        starZ[i] = 60.0f;
      }
      int sx = 142 + (int)((starX[i] / starZ[i]) * 48.0f);
      int sy = 38 + (int)((starY[i] / starZ[i]) * 48.0f);
      if (sx >= 0 && sx < 284 && sy >= 0 && sy < 76) {
        uint16_t sCol = (starZ[i] < 22.0f) ? 0xFFFF : ((starZ[i] < 42.0f) ? 0x07FF : 0x6B6D);
        canvas.fillRect(sx, sy, (starZ[i] < 20.0f) ? 2 : 1, (starZ[i] < 20.0f) ? 2 : 1, dimCol(sCol, pct));
      }
    }
    canvas.setTextSize(1); canvas.setTextColor(dimCol(0x07FF, pct)); canvas.setCursor(8, 6);
    canvas.print("DEEP SPACE WARP");
  }
  else if (visualIdx == 4) {
    drawHUDFrame(0, 0, 284, 76, 0x0000, th->border, 0x07E0, pct);
    canvas.drawFastHLine(2, 38, 280, dimCol(0x0260, pct));
    canvas.drawFastVLine(142, 2, 72, dimCol(0x0260, pct));
    int prevX = -1, prevY = -1;
    for (int i = 0; i <= 72; i++) {
      float a = (i / 72.0f) * TWO_PI;
      int x = 142 + (int)(122.0f * sinf(3.0f * a + t));
      int y = 38 + (int)(29.0f * sinf(2.0f * a));
      if (prevX >= 0) canvas.drawLine(prevX, prevY, x, y, dimCol(0x07E0, pct));
      prevX = x; prevY = y;
    }
    canvas.setTextSize(1); canvas.setTextColor(dimCol(0x07E0, pct)); canvas.setCursor(10, 6);
    canvas.print("HARMONIC SCOPE 3:2");
  }
  else if (visualIdx == 5) {
    canvas.fillScreen(0x0000);
    canvas.setTextSize(1);
    for (int c = 0; c < 28; c++) {
      int x = c * 10 + 4;
      canvas.setTextColor(dimCol(0x03E0, pct));
      canvas.setCursor(x, max(0, (int)rainY[c] - 16)); canvas.print((char)random(33, 90));
      canvas.setTextColor(dimCol(0x07E0, pct));
      canvas.setCursor(x, max(0, (int)rainY[c] - 8));  canvas.print((char)random(33, 90));
      canvas.setTextColor(dimCol(0xFFFF, pct));
      canvas.setCursor(x, rainY[c]);                    canvas.print((char)random(33, 90));
      rainY[c] += 4;
      if (rainY[c] > 68) rainY[c] = 0;
    }
  }
  else if (visualIdx == 6) {
    drawHUDFrame(0, 0, 284, 76, th->card, th->border, th->warn, pct);
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->warn, pct)); canvas.setCursor(10, 10);
    canvas.printf("DID YOU KNOW? [%d/%d]", factIndex + 1, FACT_COUNT);
    canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(10, 32);
    canvas.print(RANDOM_FACTS[factIndex]);
    canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(10, 56);
    canvas.print("[SW1] NEXT VISUAL  [SW3] NEXT FACT");
  }
  else if (visualIdx == 7) {
    drawHUDFrame(0, 0, 284, 76, th->card, th->border, th->accent, pct);
    canvas.setTextSize(1);
    canvas.setTextColor(dimCol(th->accent, pct));
    canvas.setCursor(10, 8);
    canvas.print("MAKER//BIRAJ BHATTARAI ");
    canvas.setTextColor(dimCol(th->warn, pct));
    uint16_t igRed = dimCol(0xF800, pct);
    drawInstaIcon(149, 7, igRed, dimCol(th->accentSec, pct));
    canvas.setTextColor(dimCol(th->warn, pct));
    canvas.setCursor(162, 8);
    canvas.print("bir.__bht");

    canvas.fillRect(8, 22, 268, 25, dimCol(th->bg, pct));
    canvas.drawRect(8, 22, 268, 25, dimCol(th->border, pct));

    int len = strlen(PERSONAL_MARQUEE_STR);
    int totalW = len * 12;
    if (millis() - lastMarqueeStepMs >= 30UL) {
      lastMarqueeStepMs = millis();
      marqueeScrollX = (marqueeScrollX + 3) % totalW;
    }

    canvas.setTextSize(2);
    canvas.setTextColor(dimCol(th->textMain, pct));
    for (int i = 0; i < len; i++) {
      int cx = 12 + i * 12 - marqueeScrollX;
      if (cx < -12) cx += totalW;
      if (cx >= 10 && cx <= 262) {
        canvas.setCursor(cx, 27);
        canvas.print(PERSONAL_MARQUEE_STR[i]);
      }
    }

    const char* tags[4] = {"ESP32", "KICAD", "FUSION360", "NEPAL"};
    for (int k = 0; k < 4; k++) {
      int px = 8 + k * 68;
      canvas.fillRoundRect(px, 52, 64, 17, 2, dimCol(th->bg, pct));
      canvas.drawRoundRect(px, 52, 64, 17, 2, dimCol(th->accentSec, pct));
      canvas.setTextSize(1);
      canvas.setTextColor(dimCol(th->accentSec, pct));
      canvas.setCursor(px + 8, 57);
      canvas.print(tags[k]);
    }
  }
  else if (visualIdx == 8) {
    drawHUDFrame(0, 0, 88, 76, th->card, th->border, th->accentSec, pct);
    int cx = 44, cy = 28;
    canvas.drawRect(cx - 12, cy - 10, 24, 20, dimCol(th->accent, pct));
    canvas.fillRect(cx - 6, cy - 5, 12, 10, dimCol(th->accentSec, pct));
    for (int p = -7; p <= 7; p += 7) {
      canvas.drawFastHLine(cx - 17, cy + p, 5, dimCol(th->warn, pct));
      canvas.drawFastHLine(cx + 12, cy + p, 5, dimCol(th->warn, pct));
    }
    canvas.setTextSize(1);
    canvas.setTextColor(dimCol(th->textMain, pct));
    canvas.setCursor(26, 56);
    canvas.print("@birbh");

    drawHUDFrame(92, 0, 192, 76, th->card, th->border, th->accent, pct);
    canvas.setTextSize(1);
    canvas.setTextColor(dimCol(th->accent, pct));
    canvas.setCursor(100, 10);
    canvas.print("BIRAJ BHATTARAI [DEV]");

    canvas.drawFastHLine(100, 23, 174, dimCol(th->border, pct));

    canvas.setTextColor(dimCol(th->warn, pct));
    canvas.setCursor(100, 29);
    canvas.print("WEB:  github.com/birbh");

    canvas.setTextColor(dimCol(th->textMain, pct));
    canvas.setCursor(100, 44);
    canvas.print("TECH: ESP32 / KICAD / C++");

    canvas.setTextColor(dimCol(th->textDim, pct));
    canvas.setCursor(100, 59);
    canvas.print("LOC:  POKHARA - KATHMANDU");
  }
  else if (visualIdx == 9) {
    drawHUDFrame(0, 0, 284, 76, 0x0000, th->border, 0x07E0, pct);
    for (int gx = 16; gx < 282; gx += 20) canvas.drawFastVLine(gx, 2, 72, dimCol(0x0180, pct));
    for (int gy = 16; gy < 74; gy += 16) canvas.drawFastHLine(2, gy, 280, dimCol(0x0180, pct));

    int phase = ecgHead % 22;
    int val = 44;
    if (phase == 5) val = 38;
    else if (phase == 8) val = 50;
    else if (phase == 9) val = 18;
    else if (phase == 10) val = 64;
    else if (phase == 11) val = 42;
    else if (phase == 15) val = 34;
    ecgWave[ecgHead % 68] = val;
    ecgHead++;

    for (int i = 1; i < 68; i++) {
      int idxA = (ecgHead + i - 1) % 68;
      int idxB = (ecgHead + i) % 68;
      int x1 = 6 + (i - 1) * 4;
      int x2 = 6 + i * 4;
      uint16_t col = (i > 58) ? 0xFFFF : 0x07E0;
      canvas.drawLine(x1, ecgWave[idxA], x2, ecgWave[idxB], dimCol(col, pct));
    }
    canvas.setTextSize(1);
    canvas.setTextColor(dimCol(0x07E0, pct));
    canvas.setCursor(10, 6);
    canvas.print("ECG MONITOR // 72 BPM");
  }
  else if (visualIdx == 10) {
    drawHUDFrame(0, 0, 284, 76, 0x0000, th->border, 0x07E0, pct);
    int cx = 46, cy = 38, r = 29;
    canvas.drawCircle(cx, cy, r, dimCol(0x07E0, pct));
    canvas.drawCircle(cx, cy, 19, dimCol(0x03E0, pct));
    canvas.drawCircle(cx, cy, 9, dimCol(0x03E0, pct));
    canvas.drawFastHLine(cx - r, cy, r * 2, dimCol(0x0260, pct));
    canvas.drawFastVLine(cx, cy - r, r * 2, dimCol(0x0260, pct));

    float ang = t * 1.4f;
    canvas.drawLine(cx, cy, cx + cosf(ang) * r, cy + sinf(ang) * r, dimCol(0x07E0, pct));
    canvas.fillCircle(cx + 12, cy - 10, 2, dimCol(0xFFE0, pct));
    canvas.fillCircle(cx - 16, cy + 8, 2, dimCol(0x07FF, pct));

    canvas.setTextSize(1);
    canvas.setTextColor(dimCol(0x07E0, pct));
    canvas.setCursor(88, 12); canvas.print("RADAR SCAN // ACTIVE");
    canvas.setTextColor(dimCol(th->textMain, pct));
    canvas.setCursor(88, 28); canvas.print("COORDS: 28.20N 83.98E");
    canvas.setTextColor(dimCol(th->accent, pct));
    canvas.setCursor(88, 44); canvas.print("RANGE:  120 KM SWEEP");
    canvas.setTextColor(dimCol(th->warn, pct));
    canvas.setCursor(88, 60); canvas.print("TARGETS: 2 LOCKED");
  }
  else if (visualIdx == 11) {
    drawHUDFrame(0, 0, 284, 76, 0x0000, th->border, th->accentSec, pct);
    for (int i = 0; i < 22; i++) {
      int x = 14 + i * 12;
      float phase = t * 1.6f + i * 0.36f;
      int y1 = 40 + (int)(22.0f * sinf(phase));
      int y2 = 40 - (int)(22.0f * sinf(phase));
      canvas.drawFastVLine(x, min(y1, y2), abs(y1 - y2), dimCol(th->border, pct));
      canvas.fillRect(x - 1, y1 - 1, 3, 3, dimCol(0x07FF, pct));
      canvas.fillRect(x - 1, y2 - 1, 3, 3, dimCol(0xF81F, pct));
    }
    canvas.setTextSize(1);
    canvas.setTextColor(dimCol(0x07FF, pct));
    canvas.setCursor(10, 6);
    canvas.print("DNA HELIX // SEQ-2083");
  }
  else if (visualIdx == 12) {
    drawHUDFrame(0, 0, 284, 76, 0x0000, th->border, th->warn, pct);
    int cx = 74, cy = 38;
    canvas.fillCircle(cx, cy, 5, dimCol(0xFFE0, pct));
    int radii[4] = {12, 18, 24, 30};
    uint16_t pCols[4] = {0xBDF7, 0xFD20, 0x07FF, 0xF800};
    float speeds[4] = {2.4f, 1.7f, 1.2f, 0.8f};
    for (int p = 0; p < 4; p++) {
      canvas.drawCircle(cx, cy, radii[p], dimCol(0x2104, pct));
      float a = t * speeds[p] + p * 1.1f;
      int px = cx + (int)(cosf(a) * radii[p]);
      int py = cy + (int)(sinf(a) * radii[p]);
      canvas.fillCircle(px, py, 2, dimCol(pCols[p], pct));
    }
    canvas.setTextSize(1);
    canvas.setTextColor(dimCol(th->warn, pct));
    canvas.setCursor(124, 16); canvas.print("SOLAR SYSTEM ORRERY");
    canvas.setTextColor(dimCol(th->textMain, pct));
    canvas.setCursor(124, 34); canvas.print("INNER PLANETS: 4 ORBITS");
    canvas.setTextColor(dimCol(th->accent, pct));
    canvas.setCursor(124, 52); canvas.print("HELIOCENTRIC SIM // LIVE");
  }
  else if (visualIdx == 13) {
    drawHUDFrame(0, 0, 284, 76, th->card, th->border, th->accentSec, pct);
    canvas.drawBitmap(14, 10, DEV_SHUVABIHANI, 64, 12, dimCol(th->warn, pct));
    canvas.setTextSize(2);
    canvas.setTextColor(dimCol(th->textMain, pct));
    canvas.setCursor(14, 29);
    canvas.print("SHUVABIHANI");
    canvas.setTextSize(1);
    canvas.setTextColor(dimCol(th->accent, pct));
    canvas.setCursor(14, 54);
    canvas.print("SMART DESK CHRONOMETER // OS v6.0");
  }
  else if (visualIdx == 14) {
    uint32_t fTotal = (millis() / 40) % 450;
    canvas.fillScreen(0x0000);

    if (fTotal < 80) {
      for (int i = 0; i < 36; i++) {
        int sx = ((i * 79 + fTotal * (3 + (i % 4))) % 284);
        int sy = (i * 43) % 76;
        canvas.drawFastHLine(sx, sy, 5 + (i % 7), dimCol(0xCE79, pct));
      }
      canvas.setTextSize(2);
      canvas.setTextColor(dimCol(0x07FF, pct));
      canvas.setCursor(62, 22);
      canvas.print("ORBITAL 2086");
      canvas.setTextSize(1);
      canvas.setTextColor(dimCol(0xFFE0, pct));
      canvas.setCursor(74, 46);
      canvas.print("KATHMANDU -> LOW EARTH ORBIT");
    } else if (fTotal < 260) {
      int f = fTotal - 80;
      int rocketY = 66 - (f * 84) / 180;
      int rocketX = 142 + (int)(sinf(f * 0.18f) * 3.0f);

      canvas.fillTriangle(12, 76, 68, 30, 124, 76, dimCol(0x2128, pct));
      canvas.fillTriangle(56, 40, 68, 30, 80, 40, dimCol(0xFFFF, pct));
      canvas.fillTriangle(160, 76, 224, 24, 284, 76, dimCol(0x18E6, pct));
      canvas.fillTriangle(208, 36, 224, 24, 240, 36, dimCol(0xFFFF, pct));

      canvas.fillTriangle(rocketX, rocketY - 12, rocketX - 5, rocketY, rocketX + 5, rocketY, dimCol(0xF800, pct));
      canvas.fillRect(rocketX - 4, rocketY, 9, 14, dimCol(0xFFFF, pct));
      int flameH = 8 + (f % 6) * 2;
      canvas.fillTriangle(rocketX - 3, rocketY + 14, rocketX + 3, rocketY + 14, rocketX, rocketY + 14 + flameH, dimCol(0xFD20, pct));

      canvas.setTextSize(1);
      canvas.setTextColor(dimCol(0x07E0, pct));
      canvas.setCursor(8, 6);
      canvas.print("ACT I // STAGE 1 BURN: NOMINAL");
    } else if (fTotal < 390) {
      int f = fTotal - 260;
      int podX = 24 + (f * 172) / 130;
      int cy = 40;

      canvas.drawCircle(232, cy, 18, dimCol(0x07E0, pct));
      canvas.fillRect(229, cy - 30, 6, 60, dimCol(0xAD55, pct));
      canvas.drawFastHLine(204, cy, 14, dimCol(0xFFE0, pct));

      canvas.fillRoundRect(podX, cy - 5, 22, 10, 3, dimCol(0xFFFF, pct));
      if (f % 6 < 3) canvas.fillCircle(podX - 3, cy, 2, dimCol(0x07FF, pct));

      canvas.setTextSize(1);
      canvas.setTextColor(dimCol(f > 105 ? 0x07E0 : 0x07FF, pct));
      canvas.setCursor(8, 6);
      canvas.print(f > 105 ? "ACT II // HARD DOCK CONFIRMED!" : "ACT II // ALIGNING DOCKING PORT...");
    } else {
      canvas.setTextSize(2);
      canvas.setTextColor(dimCol(0x07FF, pct));
      canvas.setCursor(46, 22);
      canvas.print("MISSION COMPLETE");
      canvas.setTextSize(1);
      canvas.setTextColor(dimCol(0xFFE0, pct));
      canvas.setCursor(88, 46);
      canvas.print("github.com/birbh");
    }
  }
  else if (visualIdx == 15) {
    drawHUDFrame(0, 0, 284, 76, 0x0000, th->border, 0x07FF, pct);
    float s = sinf(t), c = cosf(t);
    float verts[8][3] = {
      {-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},
      {-1,-1, 1},{1,-1, 1},{1,1, 1},{-1,1, 1}
    };
    int px[8], py[8];
    for (int i = 0; i < 8; i++) {
      float x = verts[i][0] * c - verts[i][2] * s;
      float z = verts[i][0] * s + verts[i][2] * c;
      float y = verts[i][1] * c - z * s;
      float z2 = verts[i][1] * s + z * c + 3.4f;
      float scale = 58.0f / z2;
      px[i] = 142 + (int)(x * scale * 1.4f);
      py[i] = 38 + (int)(y * scale);
    }
    const uint8_t edges[12][2] = {
      {0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}
    };
    for (int e = 0; e < 12; e++) {
      canvas.drawLine(px[edges[e][0]], py[edges[e][0]], px[edges[e][1]], py[edges[e][1]], dimCol(0x07FF, pct));
    }
    canvas.setTextSize(1);
    canvas.setTextColor(dimCol(0xF81F, pct));
    canvas.setCursor(10, 6);
    canvas.print("3D TESSERACT // WIREFRAME");
  }
  else if (visualIdx == 16) {
    canvas.fillScreen(dimCol(0x0804, pct));
    int horizon = 42;
    canvas.fillCircle(142, horizon - 6, 26, dimCol(0xFD20, pct));
    for (int y = horizon - 22; y < horizon; y += 4) {
      canvas.drawFastHLine(112, y, 60, dimCol(0x0804, pct));
    }
    canvas.fillRect(0, horizon, 284, 76 - horizon, dimCol(0x1008, pct));
    canvas.drawFastHLine(0, horizon, 284, dimCol(0xF81F, pct));

    int scroll = (millis() / 45) % 10;
    for (int y = horizon + scroll; y < 76; y += 10) {
      canvas.drawFastHLine(0, y, 284, dimCol(0xF81F, pct));
    }
    for (int i = -5; i <= 5; i++) {
      canvas.drawLine(142 + i * 14, horizon, 142 + i * 44, 76, dimCol(0x07FF, pct));
    }
    canvas.setTextSize(1);
    canvas.setTextColor(dimCol(0x07FF, pct));
    canvas.setCursor(8, 6);
    canvas.print("SYNTHWAVE // 1986");
  }
  else if (visualIdx == 17) {
    canvas.fillScreen(dimCol(0x0008, pct));
    canvas.fillRect(10, 44, 24, 32, dimCol(0x10A2, pct));
    canvas.fillRect(42, 32, 30, 44, dimCol(0x18E3, pct));
    canvas.fillRect(80, 50, 26, 26, dimCol(0x10A2, pct));
    canvas.fillRect(114, 28, 34, 48, dimCol(0x18E3, pct));
    canvas.fillRect(158, 40, 28, 36, dimCol(0x10A2, pct));
    canvas.fillRect(196, 34, 32, 42, dimCol(0x18E3, pct));
    canvas.fillRect(236, 46, 36, 30, dimCol(0x10A2, pct));

    int shift = (millis() / 20) % 76;
    for (int r = 0; r < 34; r++) {
      int rx = (r * 29 + shift) % 284;
      int ry = (r * 17 + shift * 2) % 76;
      canvas.drawLine(rx, ry, rx - 3, ry + 7, dimCol(0x07FF, pct));
    }
    if ((millis() / 120) % 37 == 0) {
      canvas.drawLine(190, 0, 182, 18, dimCol(0xFFFF, pct));
      canvas.drawLine(182, 18, 192, 24, dimCol(0xFFFF, pct));
      canvas.drawLine(192, 24, 180, 42, dimCol(0xFFFF, pct));
    }
    canvas.setTextSize(1);
    canvas.setTextColor(dimCol(0x07FF, pct));
    canvas.setCursor(8, 6);
    canvas.print("NEON MONSOON // KTM");
  }
  else if (visualIdx == 18) {
    // 19. BINARY CLOCK MATRIX
    drawHUDFrame(0, 0, 284, 76, 0x0000, th->border, 0x07E0, pct);
    canvas.setTextSize(1); canvas.setTextColor(dimCol(0x07E0, pct)); canvas.setCursor(10, 6);
    canvas.print("BINARY MATRIX // BCD");
    int vals[3] = {timeinfo->tm_hour, timeinfo->tm_min, timeinfo->tm_sec};
    const char* lbls[3] = {"HR", "MN", "SC"};
    for (int c = 0; c < 3; c++) {
      int bx = 36 + c * 74;
      canvas.setTextColor(dimCol(th->warn, pct)); canvas.setCursor(bx + 12, 62); canvas.print(lbls[c]);
      for (int bit = 0; bit < 6; bit++) {
        bool on = (vals[c] >> (5 - bit)) & 1;
        int by = 18 + bit * 7;
        if (on) canvas.fillRect(bx, by, 34, 5, dimCol(c == 0 ? 0x07FF : (c == 1 ? 0x07E0 : 0xF81F), pct));
        else canvas.drawRect(bx, by, 34, 5, dimCol(th->border, pct));
      }
    }
  }
  else if (visualIdx == 19) {
    // 20. EXPANDING RADAR RINGS
    canvas.fillScreen(0x0000);
    int cx = 142, cy = 38;
    for (int ringIdx = 0; ringIdx < 4; ringIdx++) {
      int rad = 6 + ((int)(millis() / 35 + ringIdx * 18) % 68);
      uint16_t col = (ringIdx % 2 == 0) ? 0x07FF : 0xF81F;
      canvas.drawCircle(cx, cy, rad, dimCol(col, pct));
    }
    canvas.fillCircle(cx, cy, 3, dimCol(0xFFE0, pct));
    canvas.setTextSize(1); canvas.setTextColor(dimCol(0x07FF, pct)); canvas.setCursor(10, 6);
    canvas.print("PULSE SONAR // RING WAVE");
  }
  else if (visualIdx == 20) {
    // 21. CYBER SKYLINE WITH LIT WINDOWS
    canvas.fillScreen(dimCol(0x0006, pct));
    for (int b = 0; b < 14; b++) {
      int bx = b * 21;
      int bh = 22 + ((b * 13) % 34);
      int by = 76 - bh;
      canvas.fillRect(bx, by, 19, bh, dimCol(0x18E3, pct));
      for (int wy = by + 4; wy < 70; wy += 6) {
        for (int wx = bx + 3; wx < bx + 15; wx += 6) {
          if (((wx + wy + (int)(millis() / 400)) % 5) == 0) {
            canvas.fillRect(wx, wy, 3, 3, dimCol(0xFFE0, pct));
          }
        }
      }
    }
    canvas.setTextSize(1); canvas.setTextColor(dimCol(0xF81F, pct)); canvas.setCursor(10, 6);
    canvas.print("CYBER GRID // NIGHT CITY");
  }
  else {
    // 22. POKHARA <-> KATHMANDU FLIGHT ARC
    drawHUDFrame(0, 0, 284, 76, 0x0000, th->border, 0x07FF, pct);
    canvas.setTextSize(1); canvas.setTextColor(dimCol(0x07FF, pct)); canvas.setCursor(10, 6);
    canvas.print("ROUTE // PKR <-> KTM");
    int x1 = 44, y1 = 50, x2 = 236, y2 = 42;
    canvas.fillCircle(x1, y1, 4, dimCol(0x07E0, pct));
    canvas.setCursor(x1 - 10, y1 + 8); canvas.print("PKR");
    canvas.fillCircle(x2, y2, 4, dimCol(0xFD20, pct));
    canvas.setCursor(x2 - 10, y2 + 8); canvas.print("KTM");

    float prog = ((millis() / 25) % 100) / 100.0f;
    int px = x1 + (int)((x2 - x1) * prog);
    int py = y1 + (int)((y2 - y1) * prog) - (int)(sinf(prog * PI) * 24.0f);
    for (int k = 1; k <= 16; k++) {
      float pk = max(0.0f, prog - k * 0.02f);
      int tx = x1 + (int)((x2 - x1) * pk);
      int ty = y1 + (int)((y2 - y1) * pk) - (int)(sinf(pk * PI) * 24.0f);
      canvas.drawPixel(tx, ty, dimCol(0x07FF, pct));
    }
    canvas.fillTriangle(px - 4, py - 2, px - 4, py + 2, px + 5, py, dimCol(0xFFFF, pct));
  }

  drawBillboardOverlayTime(timeinfo, pct);
}

// alarm ringing screen matched to active watch face
void drawAlarmScreen(struct tm *timeinfo, bool pulse) {
  int pct = 100;
  bool isPM = false;
  int dispHr = toDisplayHour(timeinfo->tm_hour, &isPM);
  BSDate bs = convertToBS(timeinfo->tm_year + 1900, timeinfo->tm_mon + 1, timeinfo->tm_mday);

  canvas.fillScreen(th->bg);

  canvas.fillRect(0, 0, 284, 12, pulse ? th->danger : th->card);
  canvas.setTextSize(1);
  canvas.setTextColor(pulse ? 0xFFFF : th->danger);
  canvas.setCursor(4, 2);
  canvas.printf("ALARM %02d", (ringingAlarmIdx >= 0) ? (ringingAlarmIdx + 1) : 1);

  if (activeFace == FACE_NEPALI) {
    canvas.drawBitmap(110, 0, DEV_SHUVABIHANI, 64, 12, pulse ? 0xFFFF : th->warn);
  } else {
    canvas.setTextColor(pulse ? 0xFFFF : th->accent);
    canvas.setCursor(108, 2);
    canvas.print("SHUVABIHANI");
  }

  canvas.setTextColor(pulse ? 0xFFFF : th->textDim);
  canvas.setCursor(204, 2);
  canvas.print(TONE_NAMES[activeToneId]);

  if (activeFace == FACE_NEPALI) {
    bool lightBg = (th == &LIGHT_THEME);
    uint16_t simrikRed   = lightBg ? 0x9800 : 0xE8A4;
    uint16_t saffronGold = lightBg ? 0x001F : 0xFD60;
    uint16_t snowCap     = lightBg ? 0x03E0 : 0x5F7F;
    drawHUDFrame(2, 13, 280, 61, th->card, pulse ? simrikRed : saffronGold, pulse ? saffronGold : simrikRed, pct);

    canvas.drawLine(148, 68, 164, 46, saffronGold); canvas.drawLine(164, 46, 180, 68, saffronGold);
    canvas.drawLine(159, 53, 164, 46, snowCap);     canvas.drawLine(164, 46, 169, 53, snowCap);

    canvas.drawBitmap(8, 18, DEV_DIGITS[dispHr / 10], 16, 24, th->textMain);
    canvas.drawBitmap(26, 18, DEV_DIGITS[dispHr % 10], 16, 24, th->textMain);
    canvas.fillCircle(47, 25, 2, pulse ? simrikRed : saffronGold);
    canvas.fillCircle(47, 35, 2, pulse ? simrikRed : saffronGold);
    canvas.drawBitmap(53, 18, DEV_DIGITS[timeinfo->tm_min / 10], 16, 24, th->textMain);
    canvas.drawBitmap(71, 18, DEV_DIGITS[timeinfo->tm_min % 10], 16, 24, th->textMain);

    canvas.setTextSize(1);
    canvas.setTextColor(saffronGold);
    canvas.setCursor(93, 20);
    canvas.printf("BS %d", bs.year);
    canvas.setTextColor(th->textMain);
    canvas.setCursor(93, 32);
    canvas.printf("%s %02d", BS_MONTHS_EN[bs.month - 1], bs.day);

    canvas.drawBitmap(210, 16, DEV_SHUVABIHANI, 64, 12, saffronGold);
    canvas.setTextColor(th->warn);
    canvas.setCursor(136, 33);
    canvas.print(activeAlarmQuote);

    canvas.fillRoundRect(8, 54, 126, 15, 2, pulse ? simrikRed : th->bg);
    canvas.setTextColor(pulse ? 0xFFFF : simrikRed);
    canvas.setCursor(14, 58);
    canvas.print("[SW1+4] DISMISS");

    canvas.fillRoundRect(142, 54, 132, 15, 2, pulse ? th->bg : saffronGold);
    canvas.setTextColor(pulse ? saffronGold : th->bg);
    canvas.setCursor(148, 58);
    canvas.print("[SW2+3] SNOOZE +5M");
  }
  else if (activeFace == FACE_CHRONO) {
    drawHUDFrame(2, 13, 280, 61, th->card, pulse ? th->danger : th->accent, pulse ? th->warn : th->accentSec, pct);

    canvas.setTextSize(4);
    canvas.setTextColor(th->textMain);
    canvas.setCursor(10, 18); canvas.printf("%02d", dispHr);
    canvas.setCursor(72, 18); canvas.printf("%02d", timeinfo->tm_min);
    canvas.fillRect(61, 24, 5, 5, pulse ? th->danger : th->accent);
    canvas.fillRect(61, 36, 5, 5, pulse ? th->danger : th->accent);

    canvas.setTextSize(1);
    canvas.setTextColor(th->accent);
    canvas.setCursor(10, 56);
    canvas.print("SHUVABIHANI // CHRONO");

    canvas.drawFastVLine(142, 16, 54, th->border);

    canvas.setTextColor(th->warn);
    canvas.setCursor(148, 18);
    canvas.print(activeAlarmQuote);

    canvas.setTextColor(th->ok);
    canvas.setCursor(148, 34);
    canvas.printf("NEXT: %s %02d", BS_MONTHS_EN[bs.month - 1], bs.day);

    canvas.setTextColor(pulse ? th->danger : th->textMain);
    canvas.setCursor(148, 56);
    canvas.print("[1+4]STOP  [2+3]+5M");
  }
  else if (activeFace == FACE_ANALOG) {
    drawHUDFrame(2, 13, 74, 61, th->card, pulse ? th->danger : th->accent, th->warn, pct);
    int cx = 39, cy = 44, r = 23;
    canvas.drawCircle(cx, cy, r, pulse ? th->danger : th->accent);
    int bellShake = pulse ? 1 : -1;
    canvas.fillCircle(cx - 17 + bellShake, cy - 18, 4, th->warn);
    canvas.fillCircle(cx + 17 + bellShake, cy - 18, 4, th->warn);

    float hrAng = ((timeinfo->tm_hour % 12) + timeinfo->tm_min / 60.0f) * 30.0f * DEG_TO_RAD;
    float minAng = timeinfo->tm_min * 6.0f * DEG_TO_RAD;
    canvas.drawLine(cx, cy, cx + sinf(hrAng) * 11, cy - cosf(hrAng) * 11, th->warn);
    canvas.drawLine(cx, cy, cx + sinf(minAng) * 17, cy - cosf(minAng) * 17, th->textMain);
    canvas.fillCircle(cx, cy, 2, th->danger);

    drawHUDFrame(80, 13, 202, 61, th->card, th->border, pulse ? th->danger : th->accentSec, pct);
    canvas.setTextSize(2);
    canvas.setTextColor(th->textMain);
    canvas.setCursor(88, 17);
    canvas.printf("%02d:%02d", dispHr, timeinfo->tm_min);

    canvas.setTextSize(1);
    canvas.setTextColor(th->accentSec);
    canvas.setCursor(156, 21);
    canvas.print("SHUVABIHANI");

    canvas.setTextColor(th->warn);
    canvas.setCursor(88, 38);
    canvas.print(activeAlarmQuote);

    canvas.setTextColor(pulse ? th->danger : th->ok);
    canvas.setCursor(88, 56);
    canvas.print("[SW1+4] DISMISS  [SW2+3] +5M");
  }
  else {
    drawHUDFrame(2, 13, 146, 61, th->card, pulse ? th->danger : th->border, pulse ? th->warn : th->accent, pct);
    canvas.setTextSize(4);
    canvas.setTextColor(th->textMain);
    canvas.setCursor(10, 17); canvas.printf("%02d", dispHr);
    canvas.setCursor(72, 17); canvas.printf("%02d", timeinfo->tm_min);
    canvas.fillRect(61, 23, 5, 5, pulse ? th->danger : th->accent);
    canvas.fillRect(61, 35, 5, 5, pulse ? th->danger : th->accent);

    canvas.setTextSize(1);
    canvas.setTextColor(th->accentSec);
    canvas.setCursor(124, 18);
    canvas.print(is24Hour ? "24H" : (isPM ? "PM" : "AM"));

    canvas.fillRoundRect(8, 54, 134, 15, 2, pulse ? th->danger : th->accent);
    canvas.setTextColor(th->bg);
    canvas.setCursor(14, 58);
    canvas.print("SHUVABIHANI // WAKE");

    drawHUDFrame(152, 13, 130, 61, th->card, th->border, pulse ? th->danger : th->accentSec, pct);
    for (int b = 0; b < 10; b++) {
      int bx = 158 + b * 12;
      int bh = 4 + ((millis() / 45 + b * 5) % 14);
      canvas.fillRect(bx, 31 - bh, 8, bh, (b % 2 == 0) ? th->accent : th->accentSec);
    }
    canvas.setTextSize(1);
    canvas.setTextColor(th->warn);
    canvas.setCursor(157, 36);
    char shortQuote[21];
    strncpy(shortQuote, activeAlarmQuote, 20);
    shortQuote[20] = '\0';
    canvas.print(shortQuote);

    canvas.setTextColor(pulse ? th->danger : th->ok);
    canvas.setCursor(157, 56);
    canvas.print("[1+4]OFF  [2+3]+5M");
  }

  tft.drawRGBBitmap(0, 0, canvas.getBuffer(), 284, 76);
}

// master screen dispatcher
void renderActiveScreen(struct tm *timeinfo) {
  bool isCapped = false;
  int pct = getEffectiveBrightness(timeinfo->tm_hour, &isCapped);

  if (torchMode) {
    canvas.fillScreen(0xFFFF);
    tft.drawRGBBitmap(0, 0, canvas.getBuffer(), 284, 76);
    return;
  }

  if (pocketMode) {
    canvas.fillScreen(0x0000);
    bool isPM = false;
    int dispHr = toDisplayHour(timeinfo->tm_hour, &isPM);
    canvas.setTextSize(2);
    canvas.setTextColor(dimCol(0xFD20, 12));
    canvas.setCursor(18, 22);
    canvas.printf("%02d:%02d:%02d", dispHr, timeinfo->tm_min, timeinfo->tm_sec);
    canvas.setTextSize(1);
    canvas.setTextColor(dimCol(0x6B6D, 14));
    canvas.setCursor(18, 48);
    canvas.print("POCKET LOCK // PRESS [SW2+SW4] TO UNLOCK");
    tft.drawRGBBitmap(0, 0, canvas.getBuffer(), 284, 76);
    return;
  }

  if (activePage == PAGE_BILLBOARD) {
    drawVisualsGallery(timeinfo, pct);
    tft.drawRGBBitmap(0, 0, canvas.getBuffer(), 284, 76);
    return;
  }

  BSDate bs = convertToBS(timeinfo->tm_year + 1900, timeinfo->tm_mon + 1, timeinfo->tm_mday);
  canvas.fillScreen(dimCol(th->bg, pct));
  drawTopStatusBar(timeinfo, bs, pct, isCapped);

  if (activePage == PAGE_FACE) {
    if      (activeFace == FACE_CYBER)  drawFaceCyber(timeinfo, bs, pct);
    else if (activeFace == FACE_NEPALI) drawFaceNepali(timeinfo, bs, pct);
    else if (activeFace == FACE_CHRONO) drawFaceChrono(timeinfo, bs, pct);
    else                                drawFaceAnalog(timeinfo, bs, pct);
  } else if (activePage == PAGE_ATMOS) {
    drawPageAtmosLab(pct);
  } else if (activePage == PAGE_EXAM) {
    drawPageExamTimer(pct);
  } else if (activePage == PAGE_BREATHE) {
    drawPageBoxBreathing(pct);
  } else if (activePage == PAGE_JUKEBOX) {
    drawPageJukebox(pct);
  } else if (activePage == PAGE_ARCADE) {
    if (inGame) stepAndDrawGame(false, false, false, pct);
    else drawArcadeLobby(pct);
  }

  tft.drawRGBBitmap(0, 0, canvas.getBuffer(), 284, 76);
}

// per-screen inactivity timeout checks
void checkInactivityTimeout(struct tm *timeinfo) {
  if (ring || pocketMode) return;
  unsigned long idleMs = millis() - lastActivityMs;

  if (torchMode) {
    if (idleMs >= IDLE_TORCH_TIMEOUT_MS) {
      torchMode = false;
      applyHardwareBrightness(timeinfo->tm_hour);
      renderActiveScreen(timeinfo);
    }
    return;
  }

  if (currentState != CLOCK_VIEW) {
    unsigned long menuLimit = (currentState == MENU_ALM_TONE) ? IDLE_TONE_TIMEOUT_MS : IDLE_MENU_TIMEOUT_MS;
    if (idleMs >= menuLimit) {
      stopBuzzer();
      if (currindex < MAX_ALARMS) saveAlarmToFlash(currindex);
      currentState = CLOCK_VIEW;
      renderActiveScreen(timeinfo);
    }
    return;
  }

  if (activePage == PAGE_FACE || activePage == PAGE_BILLBOARD) return;

  if (activePage == PAGE_ATMOS) {
    if (idleMs >= IDLE_ATMOS_TIMEOUT_MS) {
      activePage = PAGE_FACE;
      renderActiveScreen(timeinfo);
    }
    return;
  }

  if (activePage == PAGE_EXAM) {
    if (examRunning) return;
    unsigned long examLimit = (examPresetIdx != 6 && examRemainSec == 0) ? IDLE_OVER_TIMEOUT_MS : IDLE_EXAM_TIMEOUT_MS;
    if (idleMs >= examLimit) {
      activePage = PAGE_FACE;
      renderActiveScreen(timeinfo);
    }
    return;
  }

  if (activePage == PAGE_BREATHE) {
    if (breatheRunning) return;
    if (idleMs >= IDLE_APP_TIMEOUT_MS) {
      activePage = PAGE_FACE;
      renderActiveScreen(timeinfo);
    }
    return;
  }

  if (activePage == PAGE_JUKEBOX) {
    if (jukeboxPlaying) return;
    if (idleMs >= IDLE_APP_TIMEOUT_MS) {
      stopBuzzer();
      activePage = PAGE_FACE;
      renderActiveScreen(timeinfo);
    }
    return;
  }

  if (activePage == PAGE_ARCADE) {
    if (inGame) {
      if ((selectedGame == GAME_DINO && !dinoOver) || (selectedGame == GAME_STAR && !starOver) ||
          (selectedGame == GAME_PONG && !pongOver) || (selectedGame == GAME_SNAKE && !snakeOver)) return;
      unsigned long gameLimit = IDLE_OVER_TIMEOUT_MS;
      if (idleMs >= gameLimit) {
        inGame = false;
        stopBuzzer();
        activePage = PAGE_FACE;
        renderActiveScreen(timeinfo);
      }
    } else if (idleMs >= IDLE_APP_TIMEOUT_MS) {
      activePage = PAGE_FACE;
      renderActiveScreen(timeinfo);
    }
    return;
  }
}

// 21-item settings menu (with live HH:MM:SS clock in top bar)
void drawKeycaps(int pct) {
  const char* labels[4] = {"SW1:UP", "SW2:DN", "SW3:OK", "SW4:BK"};
  for (int i = 0; i < 4; i++) {
    int kx = 4 + i * 70;
    canvas.fillRoundRect(kx, 61, 66, 13, 2, dimCol(th->card, pct));
    canvas.drawRoundRect(kx, 61, 66, 13, 2, dimCol(th->border, pct));
    canvas.setTextSize(1); canvas.setTextColor(dimCol(i == 2 ? th->accent : th->textDim, pct));
    canvas.setCursor(kx + 15, 64); canvas.print(labels[i]);
  }
}

void drawMenu(struct tm *timeinfo) {
  int hr = timeinfo->tm_hour;
  int pct = getEffectiveBrightness(hr);
  canvas.fillScreen(dimCol(th->bg, pct));
  canvas.fillRect(0, 0, 284, 13, dimCol(th->accent, pct));
  canvas.setTextSize(1); canvas.setTextColor(dimCol(th->bg, pct));
  canvas.setCursor(5, 3); canvas.print("SHUVABIHANI v6.0");

  bool nowPM = false;
  int nowDispHr = toDisplayHour(timeinfo->tm_hour, &nowPM);
  if (is24Hour) {
    canvas.setCursor(150, 3);
    canvas.printf("%02d:%02d:%02d", nowDispHr, timeinfo->tm_min, timeinfo->tm_sec);
  } else {
    canvas.setCursor(144, 3);
    canvas.printf("%02d:%02d:%02d%c", nowDispHr, timeinfo->tm_min, timeinfo->tm_sec, nowPM ? 'P' : 'A');
  }

  canvas.setCursor(236, 3); canvas.printf("[%02d/%02d]", currindex + 1, MENU_ITEM_COUNT);
  drawHUDFrame(4, 16, 276, 42, th->card, th->border, th->accent, pct);

  if (currentState == MENU_SELECT_ITEM) {
    if (currindex < MAX_ALARMS) {
      bool isPM = false;
      int dispHr = toDisplayHour(alarms[currindex].hour, &isPM);
      canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(12, 20);
      canvas.printf("ALARM %02d | %s | %s", currindex + 1, ROUTINE_NAMES[alarms[currindex].routine], TONE_NAMES[alarms[currindex].toneId]);
      canvas.setTextSize(2); canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(12, 33);
      canvas.printf("%02d:%02d%s", dispHr, alarms[currindex].minute, is24Hour ? "" : (isPM ? " PM" : " AM"));
      bool act = alarms[currindex].active;
      canvas.fillRoundRect(198, 27, 74, 20, 3, dimCol(act ? th->ok : th->border, pct));
      canvas.setTextColor(dimCol(act ? th->bg : th->textDim, pct)); canvas.setCursor(act ? 222 : 216, 30);
      canvas.print(act ? "ON" : "OFF");
    } else if (currindex == 10) {
      canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(12, 20); canvas.print("DS3231 + BIKRAM SAMBAT SYNC");
      canvas.setTextSize(2); canvas.setTextColor(dimCol(th->accent, pct)); canvas.setCursor(12, 33); canvas.print("SET CLOCK & DATE >>");
    } else if (currindex == 11) {
      canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(12, 20); canvas.print("ACTIVE WATCH FACE");
      canvas.setTextSize(2); canvas.setTextColor(dimCol(th->accentSec, pct)); canvas.setCursor(12, 33); canvas.printf("FACE: %s", FACE_NAMES[activeFace]);
    } else if (currindex == 12) {
      canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(12, 20); canvas.print("4-MODE DISPLAY COLOR THEME");
      canvas.setTextSize(2); canvas.setTextColor(dimCol(th->accent, pct)); canvas.setCursor(12, 33); canvas.printf("THEME: %s", THEME_MODE_LABELS[themeMode]);
    } else if (currindex == 13) {
      canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(12, 20); canvas.print("BASE DISPLAY LUMINANCE");
      canvas.setTextSize(2); canvas.setTextColor(dimCol(th->warn, pct)); canvas.setCursor(12, 33); canvas.printf("BRIGHTNESS: %d%%", BRIGHT_LEVELS[brightnessIdx]);
    } else if (currindex == 14) {
      canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(12, 20); canvas.print("AUTO CAP BRIGHTNESS AT NIGHT (19-06)");
      canvas.setTextSize(2); canvas.setTextColor(dimCol(nightCap80 ? th->ok : th->textDim, pct)); canvas.setCursor(12, 33); canvas.print(nightCap80 ? "NIGHT 80% CAP: ON" : "NIGHT 80% CAP: OFF");
    } else if (currindex == 15) {
      canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(12, 20); canvas.print("USB-C CABLE ORIENTATION");
      canvas.setTextSize(2); canvas.setTextColor(dimCol(th->accentSec, pct)); canvas.setCursor(12, 33); canvas.print(flipScreen ? "FLIP SCREEN: 180 DEG" : "FLIP SCREEN: NORMAL");
    } else if (currindex == 16) {
      canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(12, 20); canvas.print("TIME DISPLAY FORMAT");
      canvas.setTextSize(2); canvas.setTextColor(dimCol(th->accent, pct)); canvas.setCursor(12, 33); canvas.print(is24Hour ? "FORMAT: 24-HOUR" : "FORMAT: 12-HOUR");
    } else if (currindex == 17) {
      canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(12, 20); canvas.print("CALIBRATE ROOM TEMPERATURE");
      canvas.setTextSize(2); canvas.setTextColor(dimCol(th->warn, pct)); canvas.setCursor(12, 33); canvas.printf("TEMP OFFSET: %+.1fC", tempOffset);
    } else if (currindex == 18) {
      canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(12, 20); canvas.print("SLEEP CHIME SUPPRESSION (22-06)");
      canvas.setTextSize(2); canvas.setTextColor(dimCol(quietHoursOn ? th->ok : th->textDim, pct)); canvas.setCursor(12, 33); canvas.print(quietHoursOn ? "QUIET HOURS: ON" : "QUIET HOURS: OFF");
    } else if (currindex == 19) {
      canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(12, 20); canvas.print("TIMEKEEPER CHIME & 3H TEET");
      canvas.setTextSize(2); canvas.setTextColor(dimCol(th->accentSec, pct)); canvas.setCursor(12, 33); canvas.print(chimeMode == 0 ? "CHIME: OFF" : (chimeMode == 1 ? "CHIME: 3H TEET" : "CHIME: HOURLY"));
    } 
    else if (currindex == 20){
      canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textDim, pct)); canvas.setCursor(12, 20); canvas.print("BUTTON & UI BEEPS (ALARM/TEET SAFE)");
      canvas.setTextSize(2); canvas.setTextColor(dimCol(muteKeyBeeps ? th->danger : th->ok, pct)); canvas.setCursor(12, 33);
      canvas.print(muteKeyBeeps ? "KEY BEEPS: MUTED" : "KEY BEEPS: ON");
    }
    else {
      canvas.setTextSize(1); canvas.setTextColor(dimCol(th->danger, pct)); canvas.setCursor(12, 20); canvas.print("WIPE ALL 10 ALARM SLOTS");
      canvas.setTextSize(2); canvas.setTextColor(dimCol(th->danger, pct)); canvas.setCursor(12, 33); canvas.print("DELETE ALL ALARMS >>");
    }
  } else if (currentState == MENU_ALM_HR || currentState == MENU_ALM_MIN || currentState == MENU_ALM_AMPM) {
    bool isPM = false;
    int dispHr = toDisplayHour(alarms[currindex].hour, &isPM);
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->accent, pct)); canvas.setCursor(12, 20);
    if (currentState == MENU_ALM_HR)        canvas.printf("ALARM %02d >> SET HOUR", currindex + 1);
    else if (currentState == MENU_ALM_MIN)  canvas.printf("ALARM %02d >> SET MINUTE", currindex + 1);
    else                                    canvas.printf("ALARM %02d >> SET AM / PM", currindex + 1);

    canvas.setTextSize(3); canvas.setTextColor(dimCol(th->warn, pct)); canvas.setCursor(12, 31);
    if (currentState == MENU_ALM_HR)        canvas.printf("[%02d]:%02d", dispHr, alarms[currindex].minute);
    else if (currentState == MENU_ALM_MIN)  canvas.printf("%02d:[%02d]", dispHr, alarms[currindex].minute);
    else                                    canvas.printf("%02d:%02d", dispHr, alarms[currindex].minute);

    if (!is24Hour) {
      canvas.setTextSize(2);
      if (currentState == MENU_ALM_AMPM) {
        canvas.fillRoundRect(162, 30, 56, 22, 3, dimCol(th->warn, pct));
        canvas.setTextColor(dimCol(th->bg, pct));
        canvas.setCursor(168, 34);
        canvas.printf("[%s]", isPM ? "PM" : "AM");
      } else {
        canvas.setTextColor(dimCol(th->accentSec, pct));
        canvas.setCursor(168, 34);
        canvas.print(isPM ? "PM" : "AM");
      }
    }
  } else if (currentState == MENU_ALM_ROUTINE) {
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->accent, pct)); canvas.setCursor(12, 20); canvas.printf("ALARM %02d >> SMART ROUTINE", currindex + 1);
    canvas.setTextSize(2); canvas.setTextColor(dimCol(th->ok, pct)); canvas.setCursor(12, 33); canvas.printf("MODE: %s", ROUTINE_NAMES[alarms[currindex].routine]);
  } else if (currentState == MENU_ALM_DAYS) {
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->accent, pct)); canvas.setCursor(12, 20); canvas.print("CUSTOM DAYS (SW1:TOGGLE, SW3:NEXT)");
    const char* dLetters[7] = {"S", "M", "T", "W", "T", "F", "S"};
    for (int d = 0; d < 7; d++) {
      int dx = 14 + d * 36;
      bool en = (alarms[currindex].dayMask & (1 << d)) != 0;
      canvas.fillRoundRect(dx, 32, 28, 20, 2, dimCol(en ? th->ok : th->bg, pct));
      if (d == editDayCursor) canvas.drawRect(dx - 2, 30, 32, 24, dimCol(th->warn, pct));
      canvas.setTextSize(2); canvas.setTextColor(dimCol(en ? th->bg : th->textDim, pct)); canvas.setCursor(dx + 8, 35); canvas.print(dLetters[d]);
    }
  } else if (currentState == MENU_ALM_TONE) {
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->ok, pct)); canvas.setCursor(12, 20); canvas.printf("ALARM %02d >> LIVE MELODY PREVIEW", currindex + 1);
    canvas.setTextSize(2); canvas.setTextColor(dimCol(th->accentSec, pct)); canvas.setCursor(12, 33); canvas.print(TONE_NAMES[alarms[currindex].toneId]);
  } else if (currentState == MENU_ALM_GRADUAL) {
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->accent, pct)); canvas.setCursor(12, 20); canvas.printf("ALARM %02d >> ESCALATION STYLE", currindex + 1);
    canvas.setTextSize(2); canvas.setTextColor(dimCol(th->warn, pct)); canvas.setCursor(12, 33); canvas.print(alarms[currindex].gradual ? "GRADUAL RAMP: ON" : "GRADUAL RAMP: OFF");
  } else if (currentState == MENU_ALM_ACTION) {
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->accent, pct)); canvas.setCursor(12, 20); canvas.printf("ALARM %02d >> STATUS / DELETE", currindex + 1);
    canvas.setTextSize(2); canvas.setTextColor(dimCol(alarms[currindex].active ? th->ok : th->danger, pct)); canvas.setCursor(12, 33);
    canvas.print(alarms[currindex].active ? "[ ARMED / ON ]" : "[ OFF / DELETE ]");
  } else if (currentState >= MENU_CLOCK_HR && currentState <= MENU_CLOCK_YR) {
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->accent, pct)); canvas.setCursor(12, 20); canvas.print("SET SYSTEM DATE & TIME");
    canvas.setTextSize(2); canvas.setTextColor(dimCol(th->ok, pct)); canvas.setCursor(12, 33);
    canvas.printf("%02d:%02d | %02d/%02d/%04d", tempClockHr, tempClockMin, tempClockDay, tempClockMon, tempClockYr);
  } else if (currentState == MENU_TEMP_OFFSET) {
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->ok, pct)); canvas.setCursor(12, 20);
    if (bmeOk) canvas.printf("RAW: %.1fC  ->  LIVE: %.1fC", rawTempC, rawTempC + tempOffset);
    else canvas.print("BME680 SENSOR OFFLINE");
    canvas.setTextSize(2); canvas.setTextColor(dimCol(th->warn, pct)); canvas.setCursor(12, 33);
    canvas.printf("OFFSET: %+.1f%cC", tempOffset, (char)247);
  } else if (currentState == MENU_DELETE_ALL) {
    canvas.setTextSize(1); canvas.setTextColor(dimCol(th->danger, pct)); canvas.setCursor(12, 20); canvas.print("CONFIRM WIPE ALL 10 ALARMS?");
    canvas.setTextSize(2); canvas.setTextColor(dimCol(confirmDeleteAll ? th->danger : th->ok, pct)); canvas.setCursor(12, 33);
    canvas.print(confirmDeleteAll ? "[ YES - WIPE ALL ]" : "[ NO - CANCEL ]");
  }
  drawKeycaps(pct);
  tft.drawRGBBitmap(0, 0, canvas.getBuffer(), 284, 76);
}

// rtc and system time helpers (accurate compile epoch without +10s drift)
time_t getCompileEpoch() {
  const char* months = "JanFebMarAprMayJunJulAugSepOctNovDec";
  char mStr[4]; int day, year, hr, min, sec;
  sscanf(__DATE__, "%3s %d %d", mStr, &day, &year);
  sscanf(__TIME__, "%d:%d:%d", &hr, &min, &sec);
  const char* pos = strstr(months, mStr);
  struct tm t = {0};
  t.tm_year = year - 1900; t.tm_mon = pos ? ((pos - months) / 3) : 0; t.tm_mday = day;
  t.tm_hour = hr; t.tm_min = min; t.tm_sec = sec;
  int clockSecTrim = 14 ; // set-5 or +3 to trim upload sync seconds
  return mktime(&t)+clockSecTrim;
}

void applyEpoch(time_t epoch) {
  struct timeval now = { .tv_sec = epoch, .tv_usec = 0 };
  settimeofday(&now, NULL);
}

void writeStructToDS3231(struct tm *t) {
  if (rtcOk) {
    rtc.adjust(DateTime(t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec));
  }
}


void loadDS3231ToSystem() {
  if (!rtcOk) return;
  DateTime now = rtc.now();
  if (!now.isValid() || now.year() < 2024 || now.year() > 2050) {
    rtcOk = false;
    return;
  }
  struct tm t = {0};
  t.tm_year = now.year() - 1900;
  t.tm_mon  = now.month() - 1;
  t.tm_mday = now.day();
  t.tm_hour = now.hour();
  t.tm_min  = now.minute();
  t.tm_sec  = now.second();
  applyEpoch(mktime(&t));
}

void startTonePreview(uint8_t chosenToneId) {
  activeToneId = (chosenToneId == TONE_COUNT - 1) ? (millis() % (TONE_COUNT - 1)) : chosenToneId;
  alarmStartMs = millis();
  stopBuzzer();
}

void setup() {
  Serial.begin(115200);
  delay(400);
  setenv("TZ", "<+0545>-5:45", 1);
  tzset();

  prefs.begin("shuvabihani", false);
  themeMode       = constrain(prefs.getInt("tmode", THEME_AUTO), 0, THEME_MODE_COUNT - 1);
  activeFace      = constrain(prefs.getInt("face", FACE_CYBER), 0, FACE_COUNT - 1);
  brightnessIdx   = constrain(prefs.getInt("bright", 4), 0, 4);
  nightCap80      = prefs.getBool("ncap80", true);
  flipScreen      = prefs.getBool("flip", false);
  muteKeyBeeps    = prefs.getBool("mbeep", false);
  is24Hour        = prefs.getBool("h24", true);
  tempOffset      = constrain(prefs.getFloat("toff", 0.0f), -10.0f, 10.0f);
  quietHoursOn    = prefs.getBool("q_on", true);
  chimeMode       = constrain(prefs.getInt("chime", 1), 0, 2);
  gasBaselineKOhm = prefs.getFloat("g_base", 80.0f);
  dinoHigh        = prefs.getInt("g_dino", 0);
  starHigh        = prefs.getInt("g_star", 0);
  pongHigh        = prefs.getInt("g_pong", 0);
  snakeHigh       = prefs.getInt("g_snk", 0);
  jukeboxTrack    = constrain(jukeboxTrack, 0, PLAYABLE_TONE_COUNT - 1);
  loadAlarmsFromFlash();

  for (int i = 0; i < 28; i++) {
    rainY[i] = random(0, 68);
    starX[i] = random(-140, 140);
    starY[i] = random(-38, 38);
    starZ[i] = random(5, 60);
  }
  for (int i = 0; i < 68; i++) ecgWave[i] = 44;

  pinMode(PIN_BUZZER, OUTPUT); stopBuzzer();
  pinMode(PIN_SW1, INPUT_PULLUP); pinMode(PIN_SW2, INPUT_PULLUP);
  pinMode(PIN_SW3, INPUT_PULLUP); pinMode(PIN_SW4, INPUT_PULLUP);
  if (PIN_BL >= 0) pinMode(PIN_BL, OUTPUT);

  Wire.begin(PIN_B_SDA, PIN_B_SCL);
  if (rtc.begin(&Wire)) {
    rtcOk = true;
    // replace rtc.lostPower with true at first when flashing the firmware first to the device to set the rtc time.(also added fallback of 14 secs)
    if (rtc.lostPower()) {
      applyEpoch(getCompileEpoch());
      struct tm cTm; getLocalTime(&cTm, 10);
      writeStructToDS3231(&cTm);
    } else {
      loadDS3231ToSystem();
    }
  } else {
    applyEpoch(getCompileEpoch());
  }

  struct tm bootTime;
  getLocalTime(&bootTime, 10);
  resolveActiveTheme(bootTime.tm_hour);
  applyHardwareBrightness(bootTime.tm_hour);
  int pct = getEffectiveBrightness(bootTime.tm_hour);

  SPI.begin(PIN_SCL, -1, PIN_SDA, PIN_CS);
  tft.init(76, 284, TFT_SPI_MODE);
  tft.setSPISpeed(40000000);
  tft.invertDisplay(false);
  tft.setRotation(flipScreen ? 1 : 3);

  canvas.fillScreen(dimCol(th->bg, pct));
  drawHUDFrame(6, 6, 272, 64, th->card, th->border, th->accent, pct);
  canvas.drawBitmap(18, 16, DEV_SHUVABIHANI, 64, 12, dimCol(th->warn, pct));
  canvas.setTextSize(2); canvas.setTextColor(dimCol(th->accent, pct)); canvas.setCursor(90, 15); canvas.print("SHUVABIHANI");
  BSDate bs = convertToBS(bootTime.tm_year + 1900, bootTime.tm_mon + 1, bootTime.tm_mday);
  canvas.setTextSize(1); canvas.setTextColor(dimCol(th->textMain, pct)); canvas.setCursor(18, 44);
  canvas.printf("BS %04d-%02d-%02d // CHRONOMETER OS v6.0", bs.year, bs.month, bs.day);
  tft.drawRGBBitmap(0, 0, canvas.getBuffer(), 284, 76);

  if (bme.begin(0x76, &Wire) || bme.begin(0x77, &Wire)) {
    bmeOk = true;
    bme.setTemperatureOversampling(BME680_OS_8X);
    bme.setHumidityOversampling(BME680_OS_2X);
    bme.setPressureOversampling(BME680_OS_4X);
    readBME680Accurate(true);
  }

  if (ENABLE_WIFI && strcmp(ssid, "insert_ssid_of_wifi") != 0) {
    WiFi.mode(WIFI_STA); WiFi.setTxPower(WIFI_POWER_8_5dBm); WiFi.begin(ssid, password);
    unsigned long ws = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - ws < 8000)) delay(300);
    if (WiFi.status() == WL_CONNECTED) {
      configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
      struct tm ntpCheck; unsigned long ns = millis();
      while (millis() - ns < 4000) {
        if (getLocalTime(&ntpCheck, 100) && ntpCheck.tm_year > (2025 - 1900)) {
          if (rtcOk) writeStructToDS3231(&ntpCheck);
          break;
        }
      }
    }
    WiFi.disconnect(true); WiFi.mode(WIFI_OFF);
  } else {
    WiFi.mode(WIFI_OFF);
  }

  getLocalTime(&bootTime, 10);
  if (bootTime.tm_min == 0) lastChimeHour = bootTime.tm_hour;
  beepKey(bootTime.tm_hour, BUZZER_FREQ, 60);
  delay(600);
  lastActivityMs = millis();
}

void loop() {
  struct tm timeinfo;
  getLocalTime(&timeinfo, 10);
  resolveActiveTheme(timeinfo.tm_hour);

  // Poll BME680 outside active games/audio/billboards to prevent animation pauses
  if (bmeOk && !ring && !jukeboxPlaying && !(activePage == PAGE_ARCADE && inGame) &&
      activePage != PAGE_BILLBOARD && (millis() - lastBmePollMs >= BME_POLL_MS)) {
    readBME680Accurate(false);
  }

  // exam countdown 1-second tick
  if (examRunning && (millis() - lastExamTickMs >= 1000UL)) {
    lastExamTickMs += 1000UL;
    if (examPresetIdx == 6) {
      stopwatchSec++;
    } else if (examRemainSec > 0) {
      examRemainSec--;
      if ((examRemainSec == 600 || examRemainSec == 60) && examSilentMode) examFlashCount = 4;
      if (examRemainSec == 0) {
        examRunning = false;
        lastActivityMs = millis();
        if (examSilentMode) examFlashCount = 10;
        else { lastPlayedFreq = 0; tone(PIN_BUZZER, 2600, 350); }
      }
    }
    if (currentState == CLOCK_VIEW && activePage == PAGE_EXAM) renderActiveScreen(&timeinfo);
  }

  // read buttons with combo release lock and slower click cadence
  bool bt1 = !digitalRead(PIN_SW1);
  bool bt2 = !digitalRead(PIN_SW2);
  bool bt3 = !digitalRead(PIN_SW3);
  bool bt4 = !digitalRead(PIN_SW4);

  if (comboLock) {
    if (!bt1 && !bt2 && !bt3 && !bt4) {
      comboLock = false;
      chordStartMs = 0;
      lastBtnMs = millis();
    }
    bt1 = bt2 = bt3 = bt4 = false;
  }

  int pressedCount = (bt1 ? 1 : 0) + (bt2 ? 1 : 0) + (bt3 ? 1 : 0) + (bt4 ? 1 : 0);
  if (pressedCount > 0) {
    lastActivityMs = millis();
  }

  if (pressedCount == 0) {
    chordStartMs = 0;
  } else if (pressedCount == 1 && chordStartMs == 0) {
    chordStartMs = millis();
  }

  bool chordReady = (pressedCount >= 2) || (pressedCount == 1 && (millis() - chordStartMs >= CHORD_WINDOW_MS));
  bool canPress = chordReady && (millis() - lastBtnMs >= BTN_DEBOUNCE_MS);

  

  // alarm ringing handler
  if (ring) {
    drawAlarmScreen(&timeinfo, ((millis() % 900) < 450));
    updateAlarmAudio(false);
    if (bt1 && bt4) {
      comboLock = true;
      lastActivityMs = millis();
      ring = false; snooze = false; stopBuzzer(); renderActiveScreen(&timeinfo);
    } else if (bt2 && bt3) {
      comboLock = true;
      lastActivityMs = millis();
      ring = false; snooze = true; stopBuzzer();
      snoozetar_min = (timeinfo.tm_min + 5) % 60;
      snoozetar_hr  = (timeinfo.tm_hour + ((timeinfo.tm_min + 5) / 60)) % 24;
      renderActiveScreen(&timeinfo);
    }
    return;
  }

  // exit torch on any key
  if (torchMode && pressedCount > 0) {
    comboLock = true;
    torchMode = false;
    lastActivityMs = millis();
    applyHardwareBrightness(timeinfo.tm_hour);
    beepKey(timeinfo.tm_hour, 2200, 25);
    renderActiveScreen(&timeinfo);
    return;
  }

  // pocket lock handler (unlocks with SW2+SW4)
  if (pocketMode) {
    if (bt2 && bt4) {
      comboLock = true;
      pocketMode = false;
      lastActivityMs = millis();
      applyHardwareBrightness(timeinfo.tm_hour);
      beepKey(timeinfo.tm_hour, 2400, 35);
      renderActiveScreen(&timeinfo);
    } else if (timeinfo.tm_sec != curr_sec) {
      curr_sec = timeinfo.tm_sec;
      renderActiveScreen(&timeinfo);
    }
    return;
  }

  checkInactivityTimeout(&timeinfo);

  if (currentState == MENU_ALM_TONE || (currentState == CLOCK_VIEW && activePage == PAGE_JUKEBOX && jukeboxPlaying)) {
    updateAlarmAudio(true);
  }

  // main clock and app views
  if (currentState == CLOCK_VIEW) {
    if (!rtcOk && (millis() % 5000UL < 40UL)) {
      if (rtc.begin(&Wire)) {
        DateTime chk = rtc.now();
        if (chk.isValid() && chk.year() >= 2024 && chk.year() <= 2035) {
          rtcOk = true;
        }
      }
    }
    checkAlarms(&timeinfo);
    checkChimes(&timeinfo);

    if (examFlashCount > 0 && activePage == PAGE_EXAM) {
      int pct = getEffectiveBrightness(timeinfo.tm_hour);
      canvas.fillScreen((examFlashCount % 2 == 0) ? dimCol(th->warn, pct) : dimCol(th->bg, pct));
      tft.drawRGBBitmap(0, 0, canvas.getBuffer(), 284, 76);
      delay(90);
      examFlashCount--;
      renderActiveScreen(&timeinfo);
    }

    // SW3+SW4 jumps home to watch face from any screen
    if (bt3 && bt4 && activePage != PAGE_FACE) {
      comboLock = true;
      inGame = false;
      jukeboxPlaying = false;
      stopBuzzer();
      activePage = PAGE_FACE;
      beepKey(timeinfo.tm_hour, 2500, 45);
      renderActiveScreen(&timeinfo);
      return;
    }

    // SW2+SW4 toggles pocket lock
    if (bt2 && bt4) {
      comboLock = true;
      jukeboxPlaying = false;
      stopBuzzer();
      pocketMode = true;
      applyHardwareBrightness(timeinfo.tm_hour);
      beepKey(timeinfo.tm_hour, 1500, 35);
      renderActiveScreen(&timeinfo);
      return;
    }

    // SW1+SW4 mutes all alarms
    if (bt1 && bt4) {
      comboLock = true;
      for (int i = 0; i < MAX_ALARMS; i++) { alarms[i].active = false; saveAlarmToFlash(i); }
      snooze = false; jukeboxPlaying = false; stopBuzzer();
      beepKey(timeinfo.tm_hour, 1800, 120);
      renderActiveScreen(&timeinfo);
      return;
    }

    // active arcade game loop
    if (activePage == PAGE_ARCADE && inGame) {
      if (canPress && bt4 && pressedCount == 1) {
        lastBtnMs = millis();
        inGame = false;
        stopBuzzer();
        renderActiveScreen(&timeinfo);
        return;
      }
      unsigned long stepMs = (selectedGame == GAME_SNAKE) ? 130UL : 50UL;
      if (millis() - lastGameFrameMs >= stepMs) {
        lastGameFrameMs = millis();
        bool isCapped = false;
        int pct = getEffectiveBrightness(timeinfo.tm_hour, &isCapped);
        BSDate bs = convertToBS(timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday);
        canvas.fillScreen(dimCol(th->bg, pct));
        drawTopStatusBar(&timeinfo, bs, pct, isCapped);
        stepAndDrawGame(bt1, bt2, bt3, pct);
        tft.drawRGBBitmap(0, 0, canvas.getBuffer(), 284, 76);
      }
      return;
    }

    // animated screen refresh
    if (millis() - lastGameFrameMs >= 65UL) {
      lastGameFrameMs = millis();
      if ((activePage == PAGE_BREATHE && breatheRunning) ||
          (activePage == PAGE_JUKEBOX && jukeboxPlaying) ||
          (activePage == PAGE_BILLBOARD)) {
        renderActiveScreen(&timeinfo);
      }
    }

    // SW4 cycles pages
    if (canPress && bt4 && pressedCount == 1) {
      lastBtnMs = millis();
      lastActivityMs = millis();
      if (jukeboxPlaying) { jukeboxPlaying = false; stopBuzzer(); }
      beepKey(timeinfo.tm_hour);
      activePage = (activePage + 1) % PAGE_COUNT;
      if (activePage == PAGE_ATMOS && bmeOk) readBME680Accurate(false);
      if (activePage == PAGE_BILLBOARD) { lastVisualSwitchMs = millis(); marqueeScrollX = 0; }
      renderActiveScreen(&timeinfo);
      return;
    }

    if (canPress && (bt1 || bt2 || bt3)) {
      lastBtnMs = millis();
      lastActivityMs = millis();

      // SW1+SW2 turns on white torch
      if (bt1 && bt2 && activePage != PAGE_EXAM) {
        comboLock = true;
        torchMode = true;
        applyHardwareBrightness(timeinfo.tm_hour);
        renderActiveScreen(&timeinfo);
        return;
      }

      // SW1+SW3 cycles brightness on clock/climate
      if (bt1 && bt3 && (activePage == PAGE_FACE || activePage == PAGE_ATMOS)) {
        comboLock = true;
        brightnessIdx = (brightnessIdx + 1) % 5;
        prefs.putInt("bright", brightnessIdx);
        applyHardwareBrightness(timeinfo.tm_hour);
        beepKey(timeinfo.tm_hour, 2500, 30);
        renderActiveScreen(&timeinfo);
        return;
      }

      if (activePage == PAGE_FACE || activePage == PAGE_ATMOS) {
        if (bt1 && pressedCount == 1) {
          beepKey(timeinfo.tm_hour);
          if (activePage == PAGE_FACE) { activeFace = (activeFace + 1) % FACE_COUNT; prefs.putInt("face", activeFace); }
          else if (bmeOk) readBME680Accurate(true);
          renderActiveScreen(&timeinfo);
        } else if (bt2 && pressedCount == 1) {
          cycleThemeMode(&timeinfo);
          beepKey(timeinfo.tm_hour, 2300, 35);
          renderActiveScreen(&timeinfo);
        } else if (bt3 && pressedCount == 1) {
          beepKey(timeinfo.tm_hour);
          currentState = MENU_SELECT_ITEM;
          drawMenu(&timeinfo);
        }
      } else if (activePage == PAGE_EXAM) {
        if (bt1 && bt2) {
          comboLock = true;
          examRunning = false;
          examPresetIdx = (examPresetIdx + 1) % EXAM_PRESET_COUNT;
          examRemainSec = (examPresetIdx == 5) ? (customExamMins * 60) : (EXAM_MINS[examPresetIdx] * 60);
          stopwatchSec = 0;
          renderActiveScreen(&timeinfo);
        } else if (bt1 && pressedCount == 1) {
          beepKey(timeinfo.tm_hour);
          if (examRunning) {
            examRunning = false;
            examRemainSec = (examPresetIdx == 5) ? (customExamMins * 60) : (EXAM_MINS[examPresetIdx] * 60);
            stopwatchSec = 0;
          } else if (examPresetIdx == 5) {
            customExamMins = min(240, customExamMins + 5);
            examRemainSec = customExamMins * 60;
          } else {
            examPresetIdx = (examPresetIdx + 1) % EXAM_PRESET_COUNT;
            examRemainSec = (examPresetIdx == 5) ? (customExamMins * 60) : (EXAM_MINS[examPresetIdx] * 60);
            stopwatchSec = 0;
          }
          renderActiveScreen(&timeinfo);
        } else if (bt2 && pressedCount == 1) {
          beepKey(timeinfo.tm_hour);
          if (!examRunning && examPresetIdx == 5) {
            customExamMins = max(1, customExamMins - 1);
            examRemainSec = customExamMins * 60;
          } else {
            examSilentMode = !examSilentMode;
          }
          renderActiveScreen(&timeinfo);
        } else if (bt3 && pressedCount == 1) {
          beepKey(timeinfo.tm_hour);
          examRunning = !examRunning;
          lastExamTickMs = millis();
          renderActiveScreen(&timeinfo);
        }
      } else if (activePage == PAGE_BREATHE) {
        if (bt1 && pressedCount == 1) {
          breatheRunning = !breatheRunning;
          breatheStartMs = millis();
          lastBreathePhase = -1;
          renderActiveScreen(&timeinfo);
        } else if (bt2 && pressedCount == 1) {
          breatheTickSound = !breatheTickSound;
          renderActiveScreen(&timeinfo);
        } else if (bt3 && pressedCount == 1) {
          breatheStartMs = millis();
          lastBreathePhase = -1;
          renderActiveScreen(&timeinfo);
        }
      } else if (activePage == PAGE_JUKEBOX) {
        if (bt1 && pressedCount == 1) {
          jukeboxTrack = (jukeboxTrack + 1) % PLAYABLE_TONE_COUNT;
          if (jukeboxPlaying) startTonePreview(jukeboxTrack);
          renderActiveScreen(&timeinfo);
        } else if (bt2 && pressedCount == 1) {
          jukeboxTrack = (jukeboxTrack == 0) ? (PLAYABLE_TONE_COUNT - 1) : (jukeboxTrack - 1);
          if (jukeboxPlaying) startTonePreview(jukeboxTrack);
          renderActiveScreen(&timeinfo);
        } else if (bt3 && pressedCount == 1) {
          jukeboxPlaying = !jukeboxPlaying;
          if (jukeboxPlaying) startTonePreview(jukeboxTrack);
          else stopBuzzer();
          renderActiveScreen(&timeinfo);
        }
      } else if (activePage == PAGE_ARCADE) {
        if (bt1 && pressedCount == 1) { beepKey(timeinfo.tm_hour); selectedGame = (selectedGame + 1) % GAME_COUNT; renderActiveScreen(&timeinfo); }
        else if (bt2 && pressedCount == 1) { beepKey(timeinfo.tm_hour); selectedGame = (selectedGame == 0) ? (GAME_COUNT - 1) : (selectedGame - 1); renderActiveScreen(&timeinfo); }
        else if (bt3 && pressedCount == 1) { beepKey(timeinfo.tm_hour); inGame = true; resetGame(selectedGame); }
      } else if (activePage == PAGE_BILLBOARD) {
        if (bt1 && pressedCount == 1) {
          visualIdx = (visualIdx + 1) % VISUAL_COUNT;
          lastVisualSwitchMs = millis();
          marqueeScrollX = 0;
          renderActiveScreen(&timeinfo);
        } else if (bt2 && pressedCount == 1) {
          visualAutoCycle = !visualAutoCycle;
          lastVisualSwitchMs = millis();
          beepKey(timeinfo.tm_hour);
        } else if (bt3 && pressedCount == 1) {
          factIndex = (factIndex + 1) % FACT_COUNT;
          visualIdx = 6;
          lastVisualSwitchMs = millis();
          renderActiveScreen(&timeinfo);
        }
      }
      return;
    }

    // 1-second regular refresh
    if (timeinfo.tm_sec != curr_sec) {
      if (timeinfo.tm_sec == 0) {
        if (rtcOk) loadDS3231ToSystem();
        getLocalTime(&timeinfo, 10);
        applyHardwareBrightness(timeinfo.tm_hour);
      }
      curr_sec = timeinfo.tm_sec;
      renderActiveScreen(&timeinfo);
    }
  }
  // menu navigation
  else {
    if (timeinfo.tm_sec != curr_sec) {
      curr_sec = timeinfo.tm_sec;
      drawMenu(&timeinfo);
    }

    if (canPress) {
      if (bt4 && pressedCount == 1) {
        lastBtnMs = millis(); stopBuzzer();
        if (currindex < MAX_ALARMS) saveAlarmToFlash(currindex);
        beepKey(timeinfo.tm_hour, 2100, 30);
        currentState = CLOCK_VIEW;
        renderActiveScreen(&timeinfo);
        return;
      }

      if (currentState == MENU_SELECT_ITEM) {
        if (bt1) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); currindex = (currindex + 1) % MENU_ITEM_COUNT; drawMenu(&timeinfo); }
        else if (bt2) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); currindex = (currindex - 1 < 0) ? (MENU_ITEM_COUNT - 1) : currindex - 1; drawMenu(&timeinfo); }
        else if (bt3) {
          lastBtnMs = millis(); beepKey(timeinfo.tm_hour);
          if (currindex < MAX_ALARMS) { currentState = MENU_ALM_HR; drawMenu(&timeinfo); }
          else if (currindex == 10) {
            tempClockHr = timeinfo.tm_hour; tempClockMin = timeinfo.tm_min;
            tempClockDay = timeinfo.tm_mday; tempClockMon = timeinfo.tm_mon + 1; tempClockYr = timeinfo.tm_year + 1900;
            currentState = MENU_CLOCK_HR; drawMenu(&timeinfo);
          } else if (currindex == 11) { activeFace = (activeFace + 1) % FACE_COUNT; prefs.putInt("face", activeFace); drawMenu(&timeinfo); }
          else if (currindex == 12) { cycleThemeMode(&timeinfo); drawMenu(&timeinfo); }
          else if (currindex == 13) { brightnessIdx = (brightnessIdx + 1) % 5; prefs.putInt("bright", brightnessIdx); applyHardwareBrightness(timeinfo.tm_hour); drawMenu(&timeinfo); }
          else if (currindex == 14) { nightCap80 = !nightCap80; prefs.putBool("ncap80", nightCap80); applyHardwareBrightness(timeinfo.tm_hour); drawMenu(&timeinfo); }
          else if (currindex == 15) { flipScreen = !flipScreen; prefs.putBool("flip", flipScreen); tft.setRotation(flipScreen ? 1 : 3); drawMenu(&timeinfo); }
          else if (currindex == 16) { is24Hour = !is24Hour; prefs.putBool("h24", is24Hour); drawMenu(&timeinfo); }
          else if (currindex == 17) { if (bmeOk) readBME680Accurate(false); currentState = MENU_TEMP_OFFSET; drawMenu(&timeinfo); }
          else if (currindex == 18) { quietHoursOn = !quietHoursOn; prefs.putBool("q_on", quietHoursOn); drawMenu(&timeinfo); }
          else if (currindex == 19) { chimeMode = (chimeMode + 1) % 3; prefs.putInt("chime", chimeMode); drawMenu(&timeinfo); }
          else if (currindex == 20){ muteKeyBeeps = !muteKeyBeeps;
            prefs.putBool("mbeep", muteKeyBeeps);
            if (!muteKeyBeeps) beepKey(timeinfo.tm_hour, 2400, 45);
            drawMenu(&timeinfo);}
          else { confirmDeleteAll = false; currentState = MENU_DELETE_ALL; drawMenu(&timeinfo); }
        }
      } else if (currentState == MENU_ALM_HR) {
        if (bt1) {
          lastBtnMs = millis(); beepKey(timeinfo.tm_hour);
          if (is24Hour) alarms[currindex].hour = (alarms[currindex].hour + 1) % 24;
          else {
            bool isPM = (alarms[currindex].hour >= 12);
            int h12 = (alarms[currindex].hour % 12 + 1) % 12;
            alarms[currindex].hour = h12 + (isPM ? 12 : 0);
          }
          drawMenu(&timeinfo);
        } else if (bt2) {
          lastBtnMs = millis(); beepKey(timeinfo.tm_hour);
          if (is24Hour) alarms[currindex].hour = (alarms[currindex].hour == 0) ? 23 : alarms[currindex].hour - 1;
          else {
            bool isPM = (alarms[currindex].hour >= 12);
            int h12 = (alarms[currindex].hour % 12 + 11) % 12;
            alarms[currindex].hour = h12 + (isPM ? 12 : 0);
          }
          drawMenu(&timeinfo);
        } else if (bt3) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); currentState = MENU_ALM_MIN; drawMenu(&timeinfo); }
      } else if (currentState == MENU_ALM_MIN) {
        if (bt1) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); alarms[currindex].minute = (alarms[currindex].minute + 1) % 60; drawMenu(&timeinfo); }
        else if (bt2) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); alarms[currindex].minute = (alarms[currindex].minute == 0) ? 59 : alarms[currindex].minute - 1; drawMenu(&timeinfo); }
        else if (bt3) {
          lastBtnMs = millis(); beepKey(timeinfo.tm_hour);
          currentState = is24Hour ? MENU_ALM_ROUTINE : MENU_ALM_AMPM;
          drawMenu(&timeinfo);
        }
      } else if (currentState == MENU_ALM_AMPM) {
        if (bt1 || bt2) {
          lastBtnMs = millis(); beepKey(timeinfo.tm_hour);
          alarms[currindex].hour = (alarms[currindex].hour + 12) % 24;
          drawMenu(&timeinfo);
        } else if (bt3) {
          lastBtnMs = millis(); beepKey(timeinfo.tm_hour);
          currentState = MENU_ALM_ROUTINE;
          drawMenu(&timeinfo);
        }
      } else if (currentState == MENU_ALM_ROUTINE) {
        if (bt1 || bt2) {
          lastBtnMs = millis(); beepKey(timeinfo.tm_hour);
          alarms[currindex].routine = (alarms[currindex].routine + 1) % RT_COUNT;
          if (alarms[currindex].routine != RT_CUSTOM) alarms[currindex].dayMask = defaultMaskForRoutine(alarms[currindex].routine);
          drawMenu(&timeinfo);
        } else if (bt3) {
          lastBtnMs = millis(); beepKey(timeinfo.tm_hour);
          if (alarms[currindex].routine == RT_CUSTOM) { editDayCursor = 0; currentState = MENU_ALM_DAYS; }
          else { currentState = MENU_ALM_TONE; startTonePreview(alarms[currindex].toneId); }
          drawMenu(&timeinfo);
        }
      } else if (currentState == MENU_ALM_DAYS) {
        if (bt1 || bt2) {
          lastBtnMs = millis(); beepKey(timeinfo.tm_hour);
          alarms[currindex].dayMask ^= (1 << editDayCursor);
          if (alarms[currindex].dayMask == 0) alarms[currindex].dayMask = (1 << editDayCursor);
          drawMenu(&timeinfo);
        } else if (bt3) {
          lastBtnMs = millis(); beepKey(timeinfo.tm_hour);
          if (++editDayCursor >= 7) { currentState = MENU_ALM_TONE; startTonePreview(alarms[currindex].toneId); }
          drawMenu(&timeinfo);
        }
      } else if (currentState == MENU_ALM_TONE) {
        if (bt1) { lastBtnMs = millis(); alarms[currindex].toneId = (alarms[currindex].toneId + 1) % TONE_COUNT; startTonePreview(alarms[currindex].toneId); drawMenu(&timeinfo); }
        else if (bt2) { lastBtnMs = millis(); alarms[currindex].toneId = (alarms[currindex].toneId == 0) ? (TONE_COUNT - 1) : (alarms[currindex].toneId - 1); startTonePreview(alarms[currindex].toneId); drawMenu(&timeinfo); }
        else if (bt3) { lastBtnMs = millis(); stopBuzzer(); beepKey(timeinfo.tm_hour); currentState = MENU_ALM_GRADUAL; drawMenu(&timeinfo); }
      } else if (currentState == MENU_ALM_GRADUAL) {
        if (bt1 || bt2) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); alarms[currindex].gradual = !alarms[currindex].gradual; drawMenu(&timeinfo); }
        else if (bt3) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); currentState = MENU_ALM_ACTION; drawMenu(&timeinfo); }
      } else if (currentState == MENU_ALM_ACTION) {
        if (bt1 || bt2) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); alarms[currindex].active = !alarms[currindex].active; drawMenu(&timeinfo); }
        else if (bt3) {
          lastBtnMs = millis();
          if (!alarms[currindex].active) resetAlarmSlot(currindex);
          else saveAlarmToFlash(currindex);
          beepKey(timeinfo.tm_hour, BUZZER_FREQ, 70);
          currentState = CLOCK_VIEW;
          renderActiveScreen(&timeinfo);
        }
      } else if (currentState == MENU_CLOCK_HR) {
        if (bt1) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); tempClockHr = (tempClockHr + 1) % 24; drawMenu(&timeinfo); }
        else if (bt2) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); tempClockHr = (tempClockHr == 0) ? 23 : tempClockHr - 1; drawMenu(&timeinfo); }
        else if (bt3) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); currentState = MENU_CLOCK_MIN; drawMenu(&timeinfo); }
      } else if (currentState == MENU_CLOCK_MIN) {
        if (bt1) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); tempClockMin = (tempClockMin + 1) % 60; drawMenu(&timeinfo); }
        else if (bt2) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); tempClockMin = (tempClockMin == 0) ? 59 : tempClockMin - 1; drawMenu(&timeinfo); }
        else if (bt3) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); currentState = MENU_CLOCK_DAY; drawMenu(&timeinfo); }
      } else if (currentState == MENU_CLOCK_DAY) {
        int maxD = daysInMonth(tempClockYr, tempClockMon);
        if (bt1) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); tempClockDay = (tempClockDay % maxD) + 1; drawMenu(&timeinfo); }
        else if (bt2) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); tempClockDay = (tempClockDay <= 1) ? maxD : tempClockDay - 1; drawMenu(&timeinfo); }
        else if (bt3) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); currentState = MENU_CLOCK_MON; drawMenu(&timeinfo); }
      } else if (currentState == MENU_CLOCK_MON) {
        if (bt1) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); tempClockMon = (tempClockMon % 12) + 1; tempClockDay = min(tempClockDay, daysInMonth(tempClockYr, tempClockMon)); drawMenu(&timeinfo); }
        else if (bt2) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); tempClockMon = (tempClockMon <= 1) ? 12 : tempClockMon - 1; tempClockDay = min(tempClockDay, daysInMonth(tempClockYr, tempClockMon)); drawMenu(&timeinfo); }
        else if (bt3) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); currentState = MENU_CLOCK_YR; drawMenu(&timeinfo); }
      } else if (currentState == MENU_CLOCK_YR) {
        if (bt1) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); tempClockYr = (tempClockYr >= 2035) ? 2023 : tempClockYr + 1; drawMenu(&timeinfo); }
        else if (bt2) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); tempClockYr = (tempClockYr <= 2023) ? 2035 : tempClockYr - 1; drawMenu(&timeinfo); }
        else if (bt3) {
          lastBtnMs = millis();
          struct tm nTm = {0};
          nTm.tm_year = tempClockYr - 1900; nTm.tm_mon = tempClockMon - 1; nTm.tm_mday = tempClockDay;
          nTm.tm_hour = tempClockHr; nTm.tm_min = tempClockMin; nTm.tm_sec = timeinfo.tm_sec;;
          applyEpoch(mktime(&nTm));
          if (rtcOk) writeStructToDS3231(&nTm);
          beepKey(timeinfo.tm_hour, BUZZER_FREQ, 70);
          currentState = CLOCK_VIEW;
          renderActiveScreen(&nTm);
        }
      } else if (currentState == MENU_TEMP_OFFSET) {
        if (bt1) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); tempOffset = min(10.0f, tempOffset + 0.2f); drawMenu(&timeinfo); }
        else if (bt2) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); tempOffset = max(-10.0f, tempOffset - 0.2f); drawMenu(&timeinfo); }
        else if (bt3) {
          lastBtnMs = millis(); prefs.putFloat("toff", tempOffset);
          if (bmeOk) readBME680Accurate(false);
          beepKey(timeinfo.tm_hour, BUZZER_FREQ, 70);
          currentState = CLOCK_VIEW;
          renderActiveScreen(&timeinfo);
        }
      } else if (currentState == MENU_DELETE_ALL) {
        if (bt1 || bt2) { lastBtnMs = millis(); beepKey(timeinfo.tm_hour); confirmDeleteAll = !confirmDeleteAll; drawMenu(&timeinfo); }
        else if (bt3) {
          lastBtnMs = millis();
          if (confirmDeleteAll) { for (int i = 0; i < MAX_ALARMS; i++) resetAlarmSlot(i); beepKey(timeinfo.tm_hour, 1600, 140); }
          currentState = CLOCK_VIEW;
          renderActiveScreen(&timeinfo);
        }
      }
    }
  }
}