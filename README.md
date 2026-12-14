# 🚜 Autonomous Line-Following Forklift AGV

An ESP32-based Automated Guided Vehicle (AGV) that follows a black-tape path using three IR sensors, steers with differential-drive motors, and reports its live status on an OLED display. Built as a low-cost prototype for automated movement and light material handling.

> **Project:** Academic project, Centre of Artificial Intelligence
> **Institute:** Maulana Azad National Institute of Technology (MANIT), Bhopal

---

## 📌 Table of Contents

- [Overview](#-overview)
- [Features](#-features)
- [Hardware Components](#-hardware-components)
- [Pin Configuration](#-pin-configuration)
- [Power Supply](#-power-supply)
- [How It Works](#-how-it-works)
- [Motor Tuning Values](#-motor-tuning-values)
- [Software Setup](#-software-setup)
- [Calibration and Troubleshooting](#-calibration-and-troubleshooting)
- [Prototype Test Results](#-prototype-test-results)
- [Future Scope](#-future-scope)
- [Team](#-team)

---

## 🔎 Overview

An AGV follows a fixed route without manual steering. In this project:

1. **Sense**: three TCRT5000 IR modules (left, centre, right) detect a black tape line on a lighter floor.
2. **Decide**: the ESP32 reads the 3-bit sensor pattern and picks a driving action.
3. **Act**: PWM-controlled motors through an L298N driver steer the vehicle, and the OLED shows the current state.

The firmware is intentionally tuned for **slow, smooth, brownout-safe** driving: wheel launches are staggered to avoid battery inrush spikes, and steering uses gentle speed differences instead of hard swerves.

---

## ✨ Features

- **3-sensor line following** with straight, nudge, and pivot-turn behaviours
- **Line-loss recovery**: briefly searches in the last known direction before stopping
- **Stop-mark detection**: halts when all three sensors see black (`111`)
- **Staggered soft-start**: each motor is kicked 20 ms apart to avoid simultaneous stall-current brownouts
- **Live OLED status** (SSD1306 128×64) showing the current state and raw sensor values
- **3-second startup countdown** so you can align the vehicle on the tape
- **Per-wheel speed constants** to compensate for motor mismatch

---

## 🧰 Hardware Components

| Component | Purpose |
|---|---|
| ESP32 dev board | Main controller |
| 3× TCRT5000 IR sensor modules | Detect black tape (left / centre / right) |
| L298N motor driver | Drives the two DC motors |
| 2× BO geared motors (6 V) | Left and right drive wheels |
| SSD1306 0.96" OLED (I²C, 0x3C) | Status display |
| 2× 18650 Li-ion cells (series) | 7.4 V nominal / 8.4 V full |
| LM2596 buck regulator | Regulated 5 V supply for logic |
| TP4056 module | Single-cell charging |
| Caster wheel, chassis, breadboard, switch | Mechanical and wiring |

**Also in the prototype (not covered by the firmware in this repo):** SG90 servo for the fork lift mechanism and an ESP32-CAM reserved for future QR-code scanning.

---

## 🔌 Pin Configuration

### Motor driver (L298N)

| L298N Pin | ESP32 GPIO | Function |
|---|---|---|
| ENA | 4 | Left motor speed (PWM) |
| IN1 | 18 | Left motor direction A |
| IN2 | 19 | Left motor direction B |
| ENB | 14 | Right motor speed (PWM) |
| IN3 | 27 | Right motor direction A |
| IN4 | 26 | Right motor direction B |

### IR line sensors (TCRT5000)

| Sensor | ESP32 GPIO |
|---|---|
| Left | 25 |
| Centre | 33 |
| Right | 32 |

### OLED display (I²C)

| OLED Pin | ESP32 GPIO |
|---|---|
| SDA | 21 |
| SCL | 22 |

> ⚠️ **Check IR signal levels.** Make sure the sensor digital outputs do not exceed 3.3 V on the ESP32 inputs. Level-shift if necessary.

---

## 🔋 Power Supply

- The **2×18650 pack (7.4 V nominal)** feeds both the motor driver and the regulator through a switch.
- The **L298N** receives battery voltage on its `+12V` terminal. Leave its `+5V` terminal unused, **remove the ENA/ENB jumpers**, and keep the `5V-EN` jumper installed.
- The **LM2596** is set to about **5.02 V** and powers the ESP32 (`VIN`), IR sensors, and OLED.
- All grounds must be **common** (battery negative, L298N, ESP32, sensors).

### ⚠️ Safety notes

- Charge with the **TP4056 only one disconnected 3.7 V cell at a time**. Never connect it to the two-cell series pack.
- **Disconnect external power before USB programming** to avoid back-feeding the ESP32.

---

## 🧠 How It Works

Sensor values are read as `L C R`, where `1` means black tape detected.

| L C R | State (OLED) | Action |
|:---:|---|---|
| 0 1 0 | `STRAIGHT` | Drive forward at cruise speeds |
| 1 1 0 | `NUDGE L` | Slight left correction (left wheel slower) |
| 0 1 1 | `NUDGE R` | Slight right correction (right wheel slower) |
| 1 0 0 | `TURN LEFT` | Pivot left (left wheel off, right wheel on) |
| 0 0 1 | `TURN RIGHT` | Pivot right (right wheel off, left wheel on) |
| 1 1 1 | `STOP MARK` | Stop motors |
| 0 0 0 | `FIND LEFT` / `FIND RIGHT` / `NO LINE` | Search in the last direction for up to 220 ms, then stop |
| 1 0 1 | `PASS` | Ambiguous pattern: keep cruising |

### Control flow

```
        ┌─────────────┐
        │ 3 s startup │
        │  countdown  │
        └──────┬──────┘
               ▼
      ┌─────────────────┐
  ┌──▶│ Read L / C / R  │
  │   └────────┬────────┘
  │            ▼
  │   ┌─────────────────┐
  │   │ Pick action by  │
  │   │ sensor pattern  │
  │   └────────┬────────┘
  │            ▼
  │   ┌─────────────────┐
  │   │ Drive motors +  │
  │   │ update OLED     │
  │   └────────┬────────┘
  └────────────┘
```

### Staggered soft-start

When the vehicle starts from rest, the left motor gets a short high-PWM kick (`KICK_LEFT`), then the right motor (`KICK_RIGHT`), each separated by 20 ms. This prevents both motors pulling peak stall current at the same instant, which can brown out the ESP32.

---

## 🎛️ Motor Tuning Values

All speeds are PWM values from `0` to `255`. Left and right differ on purpose to compensate for motor mismatch.

| Constant | Value | Used for |
|---|:---:|---|
| `KICK_LEFT` / `KICK_RIGHT` | 185 / 160 | Launch pulse from standstill |
| `KICK_MS` | 20 ms | Delay between wheel kicks |
| `CRUISE_LEFT` / `CRUISE_RIGHT` | 148 / 132 | Straight driving |
| `SOFT_OUTER_LEFT` / `SOFT_INNER_RIGHT` | 152 / 105 | Nudge right |
| `SOFT_INNER_LEFT` / `SOFT_OUTER_RIGHT` | 110 / 142 | Nudge left |
| `PIVOT_LEFT_WHEEL` / `PIVOT_RIGHT_WHEEL` | 152 / 140 | Pivot turns |

Tune these to match your motors, battery charge, and floor surface.

---

## 💻 Software Setup

### Requirements

- [Arduino IDE](https://www.arduino.cc/en/software) with the **ESP32 board package** installed
- Libraries (install via Library Manager):
  - `Adafruit GFX Library`
  - `Adafruit SSD1306`
  - `Wire` (included with the ESP32 core)

### Upload steps

1. Clone this repository:
   ```bash
   git clone https://github.com/<your-username>/<your-repo-name>.git
   ```
2. Open the `.ino` sketch in the Arduino IDE.
3. Select your ESP32 board and COM port under **Tools**.
4. **Disconnect the battery/external power**, then connect via USB and click **Upload**.
5. Disconnect USB, reconnect battery power, and place the vehicle on the tape.
6. After the 3-second countdown on the OLED, the AGV starts following the line.

### Track setup

- Black tape width: about **20 mm** on a lighter floor
- Sensor spacing: about **15–20 mm** apart
- Sensor height: about **5–10 mm** above the floor
- A line of three-sensor-wide tape (all `111`) marks a **stop point**

---

## 🛠️ Calibration and Troubleshooting

| Problem | Fix |
|---|---|
| Vehicle runs away from the line / reversed steering | Flip `LINE_DETECTED` between `HIGH` and `LOW` |
| Veers to one side on straights | Adjust `CRUISE_LEFT` / `CRUISE_RIGHT` |
| Motors don't start or ESP32 resets on launch | Increase `KICK_MS` slightly, check battery charge, and confirm the common ground |
| Sensors give wrong readings | Adjust the potentiometer on each TCRT5000 and check height above floor |
| OLED stays blank | Confirm I²C address `0x3C`, and SDA/SCL on GPIO 21/22 |
| Overshoots sharp corners | Lower speeds or tune the pivot constants |
| Stops too quickly after losing the line | Increase the 220 ms search window in `loop()` |

---

## 📊 Prototype Test Results

Results reported from the project prototype:

| Test | Outcome |
|---|---|
| Regulated supply | 5.02 V measured |
| Unexpected resets | 0 |
| Straight run (1.5 m) | Pass |
| 90° turn | Pass |
| Line-loss handling | Pass |
| Reported success rate | 96% on straights, 92% at corners |

> Trial counts and the test protocol were not recorded, and load capacity and battery life have not been measured.

---

## 🚀 Future Scope

- Complete the **servo fork-lift** sequence at stop stations (raise to 90°, lower to 0°)
- Measure **lifting capacity** and **battery life**
- Add **QR-code recognition** at stations using the ESP32-CAM
- Add **RFID** object identification and wireless monitoring
- Replace threshold-style steering with **PID control** for smoother tracking

---

## 👥 Team

| Name | Enrollment No. |
|---|---|
| Arnab Gupta | 26215011106 |
| Arjun Dakhane | 26215011109 |
| Vaibhav Karsh | 26215011132 |

**Centre of Artificial Intelligence**, Maulana Azad National Institute of Technology (MANIT), Bhopal

---

## 📄 License

Add a license of your choice (for example MIT) via **Add file → Create new file → `LICENSE`** on GitHub.
