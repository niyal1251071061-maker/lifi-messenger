# Li-Fi Messenger

**Smartphone Flashlight to Arduino UNO Optical Text Transmitter & Receiver**  
*Logic Design and Microprocessors (LDM) — SY B.Tech Computer Engineering (Semester 3)*  
*Vishwakarma Institute of Technology (VIT), Pune*

| Role | Name | Roll No. | PRN | Division |
|---|---|---|---|---|
| Team Member | Niyal Lawhale | 03 | 1251071061 | H |
| Team Member | Om Padwal | 39 | 1251070124 | H |
| Team Member | Nishant Patil | 70 | 1251070044 | H |
| Project Guide | `[Prof. Guide Name]` | — | — | — |

---

## 1. Overview & Evolution

Li-Fi Messenger transmits arbitrary printable ASCII text messages (1 to 100 characters) from an Android smartphone's rear camera flashlight to an Arduino UNO + LM393 LDR sensor + 16×2 HD44780 LCD receiver using On-Off Keying (OOK).

| Aspect | Baseline Project | Li-Fi Messenger (Current) |
|---|---|---|
| **Transmitter** | Kodular APK (10 hardcoded messages by pulse count) | Native Kotlin Android app (`LiFiMessenger/`) using `Camera2` + `System.nanoTime()` |
| **Encoding & Framing** | Unframed pulse count (missed pulse = wrong string) | 10-bit UART frames (`START=1`, 8 MSB-first ASCII bits, `STOP=0`) + `STX`/`LEN`/`CRC8`/`ETX` |
| **Receiver** | Hardcoded string lookup | [`arduino/LiFi_Receiver/LiFi_Receiver.ino`](arduino/LiFi_Receiver/LiFi_Receiver.ino) with auto-baud, CRC-8, error hold & LCD scroll |
| **Hardware Wiring** | LCD on pins 2–7, LDR `D0` on pin 8 | **Identical — zero rewiring required** |

> **Note:** The earlier `LiFi_TwoWay` (pin-9 LED + USB serial) prototype is not used with the Android app and is omitted from the active firmware directory. The Android Kotlin source in `LiFiMessenger/` is kept bit-exact with [`apk/app-debug.apk`](apk/app-debug.apk).

---

## 2. Repository Structure

```text
project/
├── apk/
│   └── app-debug.apk                      # Prebuilt Android debug APK (minSdk 26, targetSdk 34)
├── arduino/
│   └── LiFi_Receiver/
│       └── LiFi_Receiver.ino              # Active hardened Arduino UNO receiver firmware (115200 baud)
├── docs/
│   ├── Circuit_diagram.jpg                # Fritzing hardware wiring diagram
│   ├── LiFi_Industry_Relevance_and_Novelty.pdf
│   ├── LiFi_Messenger_LDM_Report.docx     # Complete VIT Pune LDM project report
│   ├── LiFi_Messenger_LDM_Report.pdf      # Exported PDF copy of the LDM report
│   └── diagrams/                          # High-DPI architecture, FSM, timing & chart figures
├── LiFiMessenger/                         # Native Android (Kotlin) Gradle project
├── presentation/
│   └── LiFi_Messenger_Presentation.pptx   # 14-slide LDM viva & defense deck with speaker notes
├── .gitignore
└── README.md
```

---

## 3. Hardware Pinout & Wiring (`docs/Circuit_diagram.jpg`)

### Power Rails
- Arduino UNO **`5V`** → Breadboard `+5V` rail
- Arduino UNO **`GND`** → Breadboard `GND` rail

### 16×2 HD44780 LCD (4-bit Parallel Mode)

| LCD Pin | Signal | Connected To | Notes |
|---|---|---|---|
| 1 | `VSS` | Breadboard `GND` | Ground reference |
| 2 | `VDD` | Breadboard `+5V` | Logic power supply |
| 3 | `V0` | **2.2 kΩ resistor → `GND`** | Fixed contrast divider (red-red-red-gold) |
| 4 | `RS` | Arduino **`D2`** (`PD2`) | Register Select |
| 5 | `RW` | Breadboard `GND` | Write-only mode |
| 6 | `E` | Arduino **`D3`** (`PD3`) | Enable strobe |
| 7–10 | `D0–D3` | Unconnected | Unused in 4-bit interface |
| 11 | `D4` | Arduino **`D4`** (`PD4`) | Data bus bit 4 |
| 12 | `D5` | Arduino **`D5`** (`PD5`) | Data bus bit 5 |
| 13 | `D6` | Arduino **`D6`** (`PD6`) | Data bus bit 6 |
| 14 | `D7` | Arduino **`D7`** (`PD7`) | Data bus bit 7 |
| 15 | `A` (`LED+`) | Breadboard `+5V` | Backlight anode |
| 16 | `K` (`LED-`) | Breadboard `GND` | Backlight cathode |

### LM393 LDR Sensor Module

| Module Pin | Connected To | Notes |
|---|---|---|
| `+5V` (`VCC`) | Breadboard `+5V` | Comparator & divider supply |
| `GND` | Breadboard `GND` | Ground reference |
| `D0` | Arduino **`D8`** (`PB0`) | Digital comparator output (`LOW` = light detected, `INPUT_PULLUP`) |
| `A0` | Unconnected | Analog output not used |

---

## 4. Setup, Calibration & Usage

### A. Flashing & Calibrating the Arduino UNO Receiver
1. Install Arduino IDE (`LiquidCrystal` is built in — no external library needed).
2. Open `arduino/LiFi_Receiver/LiFi_Receiver.ino`, select **Tools → Board → Arduino Uno**, and choose your COM port.
3. Click **Upload**. The LCD displays `LiFi Project / Phone -> Arduino`, then `LiFi Receiver / Sensor: dark`.
4. **Serial Monitor:** Set baud rate to **`115200`** (upgraded from 9600 to prevent 64-byte TX buffer stalls on 100-character prints). It logs `LiFi receiver ready`, `Bit time: ... ms`, and `Received message: ...`.
5. **Aim Helper & Calibration:** Shine the phone flashlight 1–3 cm from the shaded LDR. The LCD must flip from `Sensor: dark` to `Sensor: LIGHT` and back when turned off.
   - If it does not flip, adjust the small blue onboard `103` (10 kΩ) potentiometer on the LM393 module.
   - If your specific LDR module pulls `D0` **HIGH** on light instead of LOW, override or change `#define LIGHT_IS_LOW true` to `false` (or compile with `-DLIGHT_IS_LOW=false`).

### B. Installing or Building the Android App (`LiFiMessenger/`)
Requires **Android 8.0+ (API 26+)** and a rear LED flash.
- **Prebuilt APK (Fastest):** Copy `apk/app-debug.apk` to your phone, open it, and allow *"Install unknown apps"* if prompted.
- **Android Studio:** *File → Open* → select the `LiFiMessenger` folder → wait for Gradle sync (internet required on first run) → *Build → Build Bundle(s) / APK(s) → Build APK(s)*.
- **GitHub Actions:** Push `LiFiMessenger/` (including `.github/workflows/build-apk.yml`) to `main` / `master` → *Actions → Build debug APK* → download the `LiFiMessenger-debug-apk` artifact.
- **Command Line (JDK 17 + Android SDK):**
  ```bash
  cd LiFiMessenger
  .\gradlew.bat assembleDebug
  ```
  Output: `LiFiMessenger/app/build/outputs/apk/debug/app-debug.apk`.

---

## 5. Optical Protocol & Timing Specification

- **Modulation:** Unipolar NRZ On-Off Keying (`Torch ON = 1`, `Torch OFF = 0`, `Idle = OFF`).
- **Lead-in:** `3` idle OFF bit periods before the first rising edge.
- **Byte Frame (10 bits/byte):** `START (1)` + `8 data bits (MSB-first)` + `STOP (0)`.
- **Packet Format:**
  ```text
  0x00  0x00  0x00  |  0x02 (STX)  |  LEN (1..100)  |  ASCII Payload[LEN]  |  CRC8  |  0x03 (ETX)
  ```
- **Auto-Baud Synchronization:** The three `0x00` training bytes produce short 1-bit `START` pulses spaced `10 · T_bit` apart (`d1`, `d2`). When `280 <= d1, d2 <= 4200 ms` and `|d1 - d2| <= max(d1, d2) / 12`, the receiver locks onto `bitMs = (d1 + d2 + 10) / 20` (no Arduino re-flash needed when changing app speed) and samples each bit at `60%` of its period (`0.6 · T_bit`) after a `4 ms` flicker debounce.
- **CRC-8 Checksum:** Polynomial $G(x) = x^8 + x^2 + x + 1$ (`0x07`), initial value `0x00`, computed over `LEN || Payload`.
- **Duration Formula:**
  $$\text{totalBits}(n) = 3 + (n + 7) \times 10, \qquad \text{durationMs}(n, T_{\text{bit}}) = \text{totalBits}(n) \times T_{\text{bit}}$$
  *(A CdS LDR needs ~20–50 ms to decay OFF — physics, not a bug. Use Fast if your LDR keeps up, or Normal/Safe for reliable margins.)*

| Message Example | Chars ($n$) | Total Bits | Fast (`100 ms`, 10.0 bps) | Normal (`150 ms`, 6.7 bps) | Safe (`250 ms`, 4.0 bps) |
|---|---:|---:|---:|---:|---:|
| `HELLO` | 5 | 123 | 12 s (12.30 s) | 18 s (18.45 s) | 31 s (30.75 s) |
| `VIT PUNE 2026` | 13 | 203 | 20 s (20.30 s) | 30 s (30.45 s) | 51 s (50.75 s) |
| `Li-Fi Communication System` | 26 | 333 | 33 s (33.30 s) | 50 s (49.95 s) | 83 s (83.25 s) |
| Max Payload | 100 | 1073 | 107 s (1 min 47 s) | 161 s (2 min 41 s) | 268 s (4 min 28 s) |

---

## 6. Bench Verification Checklist

Place the phone flashlight **1–3 cm** facing the LDR sensor in a shaded room or small paper/tube shroud, and open Serial Monitor at **115200 baud**:

1. **`HELLO`:** LCD shows `Receiving...` → `RX OK 5 chars / HELLO`.
2. **`VIT PUNE 2026`:** LCD shows `RX OK 13 chars / VIT PUNE 2026`.
3. **`Li-Fi Communication System`:** 26 characters — row 2 automatically scrolls the full text and repeats (pausing cleanly if a new packet arrives).
4. **`Test #42: 3+4=7?`:** Verifies digits, spaces, and printable punctuation (ASCII 32–126).
5. **`STOP` mid-transmission:** Torch switches OFF immediately; LCD holds `RX ERROR / TIMEOUT` for 3 seconds before returning to idle, and a subsequent message decodes cleanly.

---

## 7. Troubleshooting

| Symptom / LCD Code | Root Cause | Action |
|---|---|---|
| Idle screen never says `LIGHT` with torch on | Threshold mis-tuned, phone too far, or active-HIGH module | Turn LM393 potentiometer; move phone to 1–3 cm; verify `D0` on pin `D8`; try `LIGHT_IS_LOW false` |
| LCD always says `LIGHT` / `Too much light!` | Ambient light saturates LDR (`D0` stuck `LOW`) | Shade the LDR with a paper hood/hand and turn the potentiometer the other way |
| Nothing happens during transmit | Sensor not seeing transitions or bit period too fast | Verify `Sensor: dark` ↔ `LIGHT` flip first, or switch app speed to **Safe (250 ms)** |
| `RX ERROR / FRAME` or `CRC` | Slow CdS LDR fall time (> 40 ms) or optical noise | Switch from Fast to **Normal (150 ms)** or **Safe (250 ms)**; steady phone; reduce room light |
| `RX ERROR / LEN` or `ETX` | Corrupted header length or end marker | Keep transmitter steady until app reads `Completed - check the LCD` |
| `RX ERROR / TIMEOUT` | `STOP` pressed mid-way or phone moved out of sight | Re-align phone 1–3 cm from LDR and resend |
| Missing or wrong first characters | Phone moved or misaligned before training pulses | Hold phone steady over LDR *before* pressing **TRANSMIT** |
| App says `"Torch busy"` / permission error | Another app holds camera or `CAMERA` permission denied | Close camera/flashlight apps; grant Camera permission when prompted |
| App says `"No flashlight on this phone"` | Device lacks a rear camera LED flash | Use an Android 8.0+ device with a rear flashlight |
| No text / blank blocks on LCD | Contrast (`V0`) or `RW` wiring issue | Check `2.2 kΩ` resistor from `V0` to `GND` and `RW` tied to `GND` |
| Gradle sync fails in Android Studio | Missing internet or wrong JDK | Connect to internet for first sync with JDK 17; run *File → Sync Project with Gradle Files* |
