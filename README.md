# shuvabihani (शुभबिहानी)

Shuvabihani is a custom esp32-c3 environmental dashboard and smart alarm clock featuring a Real-time clock sync(also optional WIFI ntp sync) with the mx switch inputs and BME680 air quality monitoring. 

## Overview:
Shuvabihani is a Hackclub-BLARE inspired smart alarm clock which introduces real time syncing using DS3231 rtc with multi alarm state function. Also this clock measures the environmental state like temperature,humidity and gas resistance and displays the real data in the clock. Also it has some cool smart features like master kill switch that disables all alarms set in the clock, BS and AD time sync, custom melodies for alarms, indoor air quality analysis, study timers, mini games, live billboards and etc.  

### Features:

1. NTP-synced time:(optional feature)
    The clock automatically connects to your home wifi and fetches the precise local time which eliminates the manual clock drift. 

2. Environmental Features:
    It integrates a BME680 sensor to track the temperature, humidity and VOC gas resistance and displays in human-readable air quality ratings. It also has a computational features which analyze data and calculates the air quality(AQI) and represent it in 4 states "POOR","STUFFY", "GOOD" and "FRESH".

3. Multi alarms + Cool audio jukebox:
    The clock supports upto 10 configurable alarms with onboard UI menu to set hour, min. and active states with cool modes like : only weekends, only weekdays, etc..
    - 10 alarms: this is safely stored in the esp32-c3 to prevent loss when power cut.
    - 7 schedule routines: "DAILY", "MON-FRI", "SUN-FRI", "WEEKEND", "SAT ONLY", "ONCE", "CUSTOM"
    - Wake-up intelligence: clock also has a optional feature  called "Gradual ramp"(15 sec pulse before melody), wake-up messages according to context, 5 min snooze and 3 hr teet(beeep!!) with configurable quiet Hours..
    - Cool jukebox melodies: Clock features cool tunes like Tokyo Drift, Pulse, Nokia tine and etc... Also it has a feature called Random Day in which the sound changes every day for the alarm.


4. Programmed inputs:
    The clock uses the four mx switch in the back very efficiently by using multi button combinations for complex actions like snooze and other normal toggles replacing the need of more buttons and switches.The details about switch press functions are listed below in Basic clock fumctions sections..
   

6. Dual Calender and multi-watch faces(Press SW1 to switch watch faces):
     - Dual Calendar: The clock features dual calendars Bikram Sambat(B.S) and A.D with automatic date conversion(from 2080-91 BS) with custom Devanagari numbers from (०-९).
     - Switchable 4 watch faces:
         - Nepali: a nepali characters watch face
         - Analog: a classic live analog dial featured face
         - Chrono: cool digital clock paired with all data
         - Cyber: the goated watch face showing each and every data in clock with alarm pils,Aqi bar meter, etc...
         

7. Productivity, arcade and other features(Press SW4 to activate):
    - Exam study timer: features "POMODORO 25M", "BREAK 5M", "LECTURE 45M", "EXAM 60M", "BOARD 180M", "CUSTOM TIME", "STOPWATCH" with a Silent screen flash instead of beep for exam halls.
    - Breathing exercise:  It displays texts like inhale,hold,exhale with a visual progress bar with beeps when holding and reseasing...
    - Arcade mini-games: It has 4 games "DINO RUN", "STAR FIGHTER", "SOLO PONG", "NEON SNAKE" which saves high score of each game in the flash memory of the esp32.
    - Visual Billboards: It features auto/manual cycling cool 21 screensavers like billboards which features a floating clock pill in top right of it.

    
8. Adaptive controls:
    - Color Themes: "AUTO"(which switches to LIGHT at 6:00 and DARK at 19:00), "DARK", "LIGHT", "NOIR"
    - 5 brightness levels(20%,40%,60%,80%,100%) which switch to 80% automatically at night
    - Display rotation feature(180º)
    - Instant white screen flashlight on pressing SW1 and SW2


### Basic clock functions:

The clock uses 4 MX switches for navigation and the alarm control.



#### Navs & App Controls
| Context | `SW1` | `SW2` | `SW3` | `SW4` |
| :--- | :--- | :--- | :--- | :--- |
| Clock Face | Cycle Watch Face | Cycle Color Theme | Open Settings Menu | Next App Page |
| Climate Lab | Force IAQ Read | Cycle Color Theme | Open Settings Menu | Next App Page |
| Exam Timer | Preset / `+5m` / Reset | Silent Flash / `-1m` | Start / Pause | Next App Page |
| Box Breathe | Start / Pause | Toggle Phase Tick | Restart Cycle | Next App Page |
| Jukebox | Next Track | Previous Track | Play / Stop | Next App Page |
| Arcade Lobby | Next Game | Previous Game | Launch Game | Next App Page |
| In-Game | Jump / Up / Turn L | Down / Turn R | Fire / Retry | Exit to Lobby |
| Visuals Gallery(billboard) | Next Visual (`1–22`) | Toggle Auto-Cycle | Random Fact | Next App Page |
| Settings  | Increment / Next | Decrement / Prev | Confirm / Edit | Save & Exit to Clock |

#### 2-Button Combos
| Chord | Action |
| :--- | :--- |
| `SW1 + SW2` | Activate White Screen  (press any key to exit; auto-off : 3 min) |
| `SW1 + SW3` | Cycle Brightness (`20%` → `40%` → `60%` → `80%` → `100%`) on Clock/Climate |
| `SW1 + SW4` | Dismiss ringing alarm, or Mute All 10 Alarms from Clock view |
| `SW2 + SW3` | Snooze ringing alarm for `+5 minutes` (or cycle Exam preset on Exam page) |
| `SW2 + SW4` | Toggle Pocket Lock (`12%` dim lock screen; press `SW2 + SW4` again to unlock) |
| `SW3 + SW4` | Instant Home — jump straight back to the Watch Face from any app page |

## Hardware assembly and flashing

### 1. Mounting the pcb and components into enclosure:

- Solder the all smd and tht components as required in pcb.
- There are mounting holes in the pcb. So fabricate the pcb and mount them into the base using 4xM3 screws. 
- The front part with display is a bit tricky. You need to mount both the display and the front enclosure into the base using the 2xM2.5 screws at the same time as in the 3Dmodel.
- The front lid is mounted into the base using the 2xM3 screws in the left part and the right part is adjusted automatically with the display mounts.
- And the back part is adjusted by screwing a M3 screws in the middle-top then the 4xM1 screws.
- Then the last part the keycaps are auto adjusted as i have made the different mounting holes for 4 switches which can be inserted as in mechanical keyboard.

### 2. Firmware update and dependencies:

You must install these dependencies in your cpp env. or Arduino ide before flashing the code.
- `Adafruit_GFX`
- `Adafruit_ST7789`
- `Adafruit_BME680`
- `Adafruit_Sensor`
- `WiFi`
- `SPI`
- `Wire`


### 3. Setting up RTC Time:
Shuvabihani stores my local time(UTC+5:45 directly on the DS3231.But to set up yours do this:

1. Manual setup: Press SW3 on home screen  to open the settings and scroll until "SET SYSTEM DATE & TIME" appears and set the hour,min, day,month and year in the settings.Which also overwrites the value to the rtc so just chill..

2. Optional wifi NTP sync:
Foor this you must update your WiFi password and ssid in the firmware before flashing so that the time auto updates fron ntp connecting to your wifi.(only use this if you are using a wifi....i used rtc chip as the time manager in mine)
code:
``` cpp
    const char* ssid ="insert_ssid_of_wifi";
    const char* password ="insert_password_of_wifi";
```

Also you should update your `gmtOffset_sec` in the code so that it matches with your country's code. For eg: 

``` cpp 
    const long  gmtOffset_sec = 20700; // GMT+5:45 for  Nepal my country(put your country's gmt respectively here)
```

3. Sync when uploading code(Best option):
For this step you need tweak some thing in the code.Under setup() function of code, find rtc.lostPower() replace rtc.lostPower() with true at first when flashing the firmware first to the device to set the rtc time. Also there is a variable `clockSecTrim` which stores the offset time so that the time stays accuraty




### 3. Flashing the Esp32-c3:
1. Open firmware.ino in the firmware folder in arduino ide.
2. Update the wifi credentials and the timezone gmt in firmware.
3. Select Xiao-esp32c3 as your boarrd.
4. Compile and upload using usb-c.

## How it Works:

The main working principle of the clock is inspired from [Hack Club BLARE](https://blare.hackclub.com/) but i have modified some things and they are:

1. I2C/SPI Pin Constraint:
The standard xiao ESP32-C3 has 11 usable pins. so to support a high res. TFT display, I2C environmental sensor, 4 mechanical switches, and piezo buzzer,a strict pin economy was required. So the display's Reset and Backlight lines are hardwired to the 3.3V power trace and GND respectively on the PCB. This helped two pins (D6 and D8) to be used as  custom I2C bus for the BME680 without dropping any other components.

2. UI change:
The normal clock fails because a delay()  pauses the entire mcu. So shuvabihani uses a non blocking loop and a certain UI states (like CLOCK_VIEW, MENU_SELECT_ALARM, MENU_SET_HOUR, etc.). This thing allows the clock to pulse buzzer, fetch NTP data, read  BME680 , and listen for multi-button  inputs simultaneously without freezing the UI.

## Hardware & Schematic Architecture

- [BLARE Hub KiCad Schematic](https://blare.hackclub.com/docs/pcb-design)
- Display Backlight (BL): Tied to `GND` (Active-LOW enable).
- Display Reset (RST): Tied to `3.3V`.
- I2C Bus: Routed to `D6` (SDA) and `D8` (SCL) for the BME680 sensor.

## Images:
### CAD:
1. Photos:
<img width="507" height="446" alt="Screenshot 2026-10-31 at 7 15 26 PM" src="https://github.com/user-attachments/assets/2f681aca-a68e-4c06-87ca-3401eebc87db" />
<img width="735" height="634" alt="Screenshot 2026-10-31 at 7 15 15 PM" src="https://github.com/user-attachments/assets/599fef00-016c-45c7-ad78-2f42d504d367" />
<img width="590" height="420" alt="Screenshot 2026-10-31 at 7 15 07 PM" src="https://github.com/user-attachments/assets/77df31de-8eca-4797-a749-7306892d6c0c" />



2. Link:
[FUSION 360](https://a360.co/4z7ZS5Q)

### PCB: 
<img width="947" height="591" alt="Screenshot 2026-11-04 at 10 08 55 PM" src="https://github.com/user-attachments/assets/713b9427-03f6-4fce-b9fe-315a4b0a9145" />
<img width="644" height="434" alt="Screenshot 2026-10-31 at 7 07 53 PM" src="https://github.com/user-attachments/assets/c9ce1a3c-6942-4688-9c38-15938b006dc5" />
<img width="651" height="428" alt="Screenshot 2026-10-31 at 7 08 11 PM" src="https://github.com/user-attachments/assets/4630f5bd-4089-448a-8731-45eda770f79e" />
<img width="678" height="425" alt="Screenshot 2026-10-31 at 7 09 25 PM" src="https://github.com/user-attachments/assets/3539acea-47f6-4a9c-9458-dec75060c467" />
<img width="717" height="420" alt="Screenshot 2026-10-31 at 7 09 16 PM" src="https://github.com/user-attachments/assets/ab794f22-84cb-4999-9097-59f45d3f75c7" />


### Schematic:
<img width="955" height="720" alt="schematic" src="https://github.com/user-attachments/assets/9ac94290-dd05-4407-95af-81b0a489a3f9" />





## Credits:
- [Hack Club BLARE](https://blare.hackclub.com/): For the hardware inspiration.
