# ⚔️ Mini Air Defence System: Sky_Forge
### *Autonomous Civilian Protection and Aerial Threat Neutralization*

[![Arduino](https://img.shields.io/badge/Microcontroller-Arduino%20Uno-00979D?style=for-the-badge&logo=Arduino&logoColor=white)](https://www.arduino.cc/)
[![Processing](https://img.shields.io/badge/GUI-Processing%203-002E5D?style=for-the-badge&logo=processing&logoColor=white)](https://processing.org/)
[![Status](https://img.shields.io/badge/Status-Fully%20Functional%20Prototype-4CAF50?style=for-the-badge)](Sky_forge%20working%20demo%20video.mp4)
[![host-tests](https://img.shields.io/github/actions/workflow/status/saihardhikreddy/Mini-Air-Defence-System-Sky_Forge/host-tests.yml?branch=main&label=tests&style=for-the-badge)](https://github.com/saihardhikreddy/Mini-Air-Defence-System-Sky_Forge/actions/workflows/host-tests.yml)

**Sky_Forge** is a cyber-physical defense system prototype designed to shield vulnerable civilian zones—such as schools, malls, hospitals, and municipal buildings—from low-altitude drone intrusions and unauthorized UAV activity. By utilizing real-time radar mapping and an automated "Sense-Think-Act" control loop, this system provides a cost-effective, localized safety canopy against close-range aerial threats.

---

## 🎬 Project Demonstration

▶️ **[Watch the demo video](Sky_forge%20working%20demo%20video.mp4)** (`Sky_forge working demo video.mp4` in this repository)

> [!NOTE]
> The demonstration video above showcases the system's complete operational cycle: **Autonomous Horizon Sweep ➔ Target Acquisition ➔ Multi-Sample Distance Validation ➔ Servo Alignment ➔ Automatic Neutralization**.

---

## 🏗️ System Architecture & Workflow

Sky_Forge operates using a closed-loop control system structured on three classic pillars of robotics:

```mermaid
graph TD
    A[Start: 180° Radar Sweep] --> B[HC-SR04 Ultrasonic Sensor Scans]
    B --> C{Target Detected within 30cm?}
    C -- No --> A
    C -- Yes --> D[Run 3-Sample Validation Filter]
    D --> E{Is Target Verified?}
    E -- False Alarm --> A
    E -- Verified Target --> F[Pause Sweep & Align Aiming Turret]
    F --> G[Re-Verify Target Distance]
    G --> H{Final Fire Confirmation?}
    H -- No Target --> A
    H -- Confirmed Lock --> I[Trigger LED & Buzzer Alarm]
    I --> J[Actuate Firing Servo to Shoot]
    J --> K[Initiate Cooldown Period 1.5s]
    K --> A
```

### 🛰️ The Sense-Think-Act Mechanics

1. **Sense (Scanning & Ranging):**
   An **HC-SR04 Ultrasonic Sensor** is mounted on a sweeping radar platform (0° to 180° sweep). As it sweeps, it continuously monitors target distance at intervals of $9^\circ$.
2. **Think (Noise Filtering & Target Verification):**
   The Arduino Uno processes sensor pulses. To prevent false positives from wind, bugs, or electrical noise, the firmware uses a **2-of-3 voting filter** in `loop()`: it takes three readings at each angle (each one the average of two pings, from `readDistanceAvg`) and reports a target only when at least two of them are within range and within `VOTE_AGREE_CM` (5 cm) of each other, using the mean of the closest-agreeing pair. A stray echo can't pull a real target's distance off, or pair with it to invent one in between.
3. **Monitor (Plan Position Indicator Radar):**
   Angle and verified distance details are piped over a Serial connection (`115200 baud`) to a host PC. A custom visualizer program renders a sweeping **Plan Position Indicator (PPI) radar** screen, overlaying active targets with a red alert vector.
4. **Act (Aiming & Neutralization):**
   When a target checks out as threat-positive within $30\text{ cm}$, the sweep halts. The platform aligns the **Aiming Servo** precisely to the target angle, performs a final validation check, sounds a **Buzzer Alarm + Status LED**, and fires the trigger actuator mechanism before entering a $1.5\text{ s}$ safety cooldown.

---

## 📂 Source Code Map

All primary system code is structured neatly inside the [Source Codes](Source%20Codes) directory:

* 📄 **[Sky_Forge_Logic.ino](Source%20Codes/Sky_Forge_Logic.ino)**:
  Embedded C++ firmware for the Arduino Uno. Manages the sweeping state machine, smooth servo transitions, triple-sample filtering algorithms, coordinate aiming, and the trigger sequence.
* 📄 **[Sky_Forge_Radar.pde](Source%20Codes/Sky_Forge_Radar.pde)**:
  Processing GUI sketch. Reads incoming serial coordinate strings (e.g., `scan a=90 d=15`) and renders a classic green phosphor radar visualization complete with coordinate grids, custom text status reports, and red target indicators.
* 🧪 **[tests/host](tests/host)**:
  Tests for the turret logic that run on a PC, no board needed. The sketch is compiled unchanged against stand-in Arduino headers that play back chosen echo times, and the tests check the distance conversion, the averaging, the 2-of-3 vote, an engage-and-fire step, the 1.5 s cooldown (and the first shot after power-up), a target gone by the confirming reading, and the sweep turning at 0° and 180°. CI runs them on every push; locally:
  ```bash
  g++ -std=c++17 -Wall -I tests/host -o turret-tests tests/host/test_turret.cpp && ./turret-tests
  ```
* 🧪 **[tests/radar](tests/radar)**:
  Tests for the radar sketch, also run by CI. `Sky_Forge_Radar.pde` is turned into Java and compiled against stand-in Processing classes, then the tests feed it the firmware's serial lines: `scan` lines move the radar (`d=0` shows as out of range), every other line is ignored, and the port picker prefers the Arduino over `COM1`, `/dev/ttyS0` or a Bluetooth port. Needs a JDK and Python 3:
  ```bash
  sh tests/radar/run.sh
  ```

---

## 🔌 Hardware & Software Specifications

### 🛠️ Hardware Bill of Materials (BOM)
* **Microcontroller**: Arduino Uno (Atmega328P core)
* **Ranging Sensor**: HC-SR04 Ultrasonic Transceiver (2cm to 400cm range)
* **Actuators**: 
  - `servoRadar` (pin D6) - Sweeps the sensor
  - `servoAim` (pin D5) - Aligns the shooter module
  - `servoTrigger` (pin D3) - Actuates the launcher firing link
* **Threat Indicators**: Active Piezo Buzzer & High-Brightness LED
* **Effector**: Spring-actuated mechanical neutralization launcher

### 📌 Arduino Uno Pinout Mapping
| Component | Pin Type | Arduino Pin | Description |
|-----------|----------|-------------|-------------|
| HC-SR04 Trig | Digital Output | D9 | Ultrasonic pulse trigger |
| HC-SR04 Echo | Digital Input | D10 | Ultrasonic echo receiver |
| Radar Servo | PWM Output | D6 | 0° to 180° horizon sweep |
| Aiming Servo | PWM Output | D5 | Turret angle alignment |
| Trigger Servo | PWM Output | D3 | Neutralization launcher actuation |
| Alert Buzzer | Digital Output | D2 | Threat detection audio alert |
| Threat LED | Digital Output | D12 | Visual target lock indicator |


### ▶️ Running It
1. Open `Source Codes/Sky_Forge_Logic.ino` in the Arduino IDE and upload it to the Uno.
2. Close the Arduino Serial Monitor (only one program can hold the port).
3. Open `Source Codes/Sky_Forge_Radar.pde` in Processing. Set `portName` to your Arduino's port
   (`COM11` by default; e.g. `/dev/ttyACM0` on Linux). If that port isn't found, the sketch prints the
   available ports and picks the first that looks like a USB serial adapter (`usbmodem`, `usbserial`,
   `ttyACM`, `ttyUSB`), or else the last one listed. Both sides talk at `115200` baud.
   If no port could be opened the screen reads `Distance: No port`; if a port opened but nothing has
   arrived 3 s after start it reads `Distance: No data` (usually the wrong port or baud rate); and if the
   Arduino stops sending for 3 s it reads `Distance: No signal` and hides the last target.

### 🎛️ Tuning
The behaviour is set by constants at the top of `Sky_Forge_Logic.ino`:

| Constant | Default | What it does |
|----------|---------|--------------|
| `SCAN_STEP` | `9` | Degrees the radar servo moves per step (smaller = finer but slower sweep) |
| `STEP_DELAY_MS` | `8` | Pause after each radar step before measuring, so the servo can settle |
| `SAMPLES_PER_READ` | `2` | Echoes averaged into each of the three voted readings and into the confirming reading (each echo costs the 20 ms pause after it plus the wait for the echo: about 2 ms for something in range, but up to the 30 ms `pulseIn` timeout when nothing answers. So a step at an empty angle costs about 3 × this × 50 ms, 300 ms at the default, and a full 0–180° pass about 6 s) |
| `DETECT_DISTANCE_CM` | `30` | A voted reading at or under this starts an engagement |
| `VOTE_AGREE_CM` | `5` | How close two of the three readings must be to count as the same target |
| `FIRE_DISTANCE_CM` | `30` | The confirming reading after aiming must be at or under this to fire |
| `MAX_DISTANCE_CM` | `30` | Readings beyond this count as "nothing there" (also the radar's range). `DETECT_DISTANCE_CM` and `FIRE_DISTANCE_CM` can't exceed it: the sketch won't compile if they do, since the turret could never see that far |
| `AIM_ANGLE_OFFSET` | `0` | Added to the radar angle when aiming, to correct a misaligned launcher |
| `FIRE_REST_ANGLE` / `FIRE_SHOOT_ANGLE` | `80` / `15` | Trigger servo positions; tune them to your firing mechanism |
| `FIRE_HOLD_MS` | `300` | How long the trigger stays in the shoot position |
| `COOLDOWN_MS` | `1500` | Minimum time between shots (the first shot after power-up is never held back) |

### 🧾 Serial Output
The Arduino prints one line per event at `115200` baud, which is also handy in the Serial Monitor when tuning:

| Line | When | Meaning |
|------|------|---------|
| `Auto Turret Ready (LED + Buzzer enabled)` | once, at start-up | The servos are in their start positions |
| `scan a=<angle> d=<cm>` | every radar step | The voted distance at this angle, or `d=0` when nothing is in range. This is the only line the radar sketch reads. |
| `angle=<a> d1=<cm> d2=<cm> d3=<cm> -> d=<cm>` | every radar step | The three raw readings and the 2-of-3 result (`MAX_DISTANCE_CM + 1` means no echo in range) |
| `ENGAGE at angle <a> dist=<cm>` | a target passed the vote | The turret stops the sweep and aims |
| `Confirm dist=<cm>` | after aiming | The re-check that decides whether to fire |
| `FIRE!` / `Cooldown, not firing yet.` / `Target moved / out of fire range.` | after the re-check | What the turret did |

The radar screen is drawn out to 40 cm (`RANGE_CM` in `Sky_Forge_Radar.pde`), a little past the firmware's 30 cm range, so the 30 cm ring marks where detection stops.

### 💻 Software & Libraries Used
* **Microcontroller Compiler**: Arduino IDE v2+
* **Visualization Environment**: Processing 3+ (Serial Library)
* **Arduino Libraries**:
  - `Servo.h` (Built-in servo control)
* **Mathematical Verification**: 
  - MATLAB & Simulink models for trajectory validation and tracking logic.

---

## 🔮 Future Enhancements

* 👁️ **Computer Vision Integration**: Replace/augment the ultrasonic sensor with a micro-camera (e.g., ESP32-Cam) running YOLOv8-Nano to distinguish between friendly civilian targets (birds, balls) and hostile threats (drones).
* 📡 **IoT Web Dashboard**: Add an ESP8266/ESP32 interface to log threat alerts to a cloud database and notify security personnel.
* ⚡ **High-Speed Actuation**: Upgrade to high-torque metal-geared servo motors to minimize lock-on delay.

---

## 👥 Project Development Team
Developed with passion by the students of **B.Tech Artificial Intelligence (Class of 2025-29)**, *Amrita Vishwa Vidyapeetham, Coimbatore*:

* **A. Pardhav Reddy** (CB.AI.U4CPS25059)
* **Dhiren Vasudeva** (CB.AI.U4CPS25014)
* **Ch. Venkata Abhiram** (CB.AI.U4CPS25012)
* **Sai Jitesh C.K.** (CB.AI.U4QTS25016)
* **C. Sai Hardhik Reddy** (CB.AI.U4AID25112)
