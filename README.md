# TCLAirConditioner

Arduino library for controlling TCL air conditioners via UART on ESP8266/ESP32.

> Based on work by Miguel Ángel López and xaxexa.  
> Extended and maintained by Somsak Elect.

---

## Features

- Power on/off, mode, temperature, fan speed, and swing control
- Read current room temperature, indoor/outdoor coil temperatures
- Advanced airflow direction control (Vertical/Horizontal)
- Display symbols on the AC panel (AP, SA, PP, CF)
- Callbacks for data reception and Wi-Fi network reset events
- Supports ESP8266 and ESP32

---

## Installation

1. Download the `.zip` and import via **Sketch → Include Library → Add .ZIP Library** in Arduino IDE
2. Or place the `TCLAirConditoner` folder into your `Arduino/libraries/` directory

---

## Hardware Wiring

| ESP32 | TCL AC |
|-------|--------|
| RXD (e.g. GPIO 16) | TXD |
| TXD (e.g. GPIO 17) | RXD |
| GND | GND |

UART settings: **9600 baud, 8E1 (8 data bits, Even parity, 1 stop bit)**

---

## Quick Start

```cpp
#include "TCLAirConditioner.h"

#define TCL_RXD 16
#define TCL_TXD 17
TCLAirConditioner tcl(Serial2);

void setup() {
  Serial.begin(115200);
  tcl.begin(TCL_RXD, TCL_TXD);

  tcl.enableBeeper(true);
  tcl.enableDisplay(true);
  tcl.enableForceMode(true);
  tcl.setPollInterval(2000);  // Poll every 2 seconds

  tcl.onDataReceived([](uint8_t reqCode, uint8_t result) {
    TCLStatus s = tcl.getStatus();
    Serial.printf("Temp: %.1f°C, Target: %d°C\n", s.currentTemp, s.targetTemp);
  });
}

void loop() {
  tcl.loop();  // Must be called every loop cycle
}
```

---

## API Reference

### Setup

| Function | Description |
|----------|-------------|
| `begin(rxPin, txPin)` | Initialize UART with specified pins |
| `loop()` | Process communication — must be called every `loop()` cycle |

### Control

| Function | Description |
|----------|-------------|
| `setPower(bool)` | Turn AC on/off |
| `setMode(TCLMode)` | Set mode (AUTO, COOL, HEAT, DRY, FAN_ONLY) |
| `setTargetTemp(int16_t)` | Set target temperature (16–31 °C) |
| `setFanMode(TCLFanMode)` | Set fan speed |
| `setSwingMode(TCLSwingMode)` | Set swing mode |
| `setPreset(TCLPreset)` | Set preset (NONE, SLEEP, COMFORT, ECO) |

### Settings

| Function | Description |
|----------|-------------|
| `enableBeeper(bool)` | Enable/disable beep sound |
| `enableDisplay(bool)` | Enable/disable the AC display panel (only effective when AC is on) |
| `enableForceMode(bool)` | Send commands immediately without queuing |
| `setPollInterval(unsigned long)` | Set status polling interval in ms (default: **2000**) |
| `setResponseTimeout(uint32_t)` | Set response timeout in ms (default: 3000) |

> **`setPollInterval` recommendation:** Set between **1000–3000 ms**. Values higher than this range may cause slow detection of remote control button presses. In particular, the Wi-Fi network reset feature (Method #1) relies on detecting when the setpoint changes from another value to 31°C — a slow poll interval may cause this transition to be missed.

### Status Getters

| Function | Description |
|----------|-------------|
| `getStatus()` | Returns full `TCLStatus` struct |
| `getCurrentTemp()` | Current room temperature (°C) |
| `getTargetTemp()` | Target temperature setpoint |
| `getMode()` | Current mode |
| `getFanMode()` | Current fan speed |
| `getSwingMode()` | Current swing mode |
| `getPreset()` | Current preset |
| `isPowerOn()` | Power on/off state |
| `isDisplayOn()` | AC display panel state |
| `getErrorCode()` | Error code (8-bit binary) |

### Advanced Airflow Direction

| Function | Options |
|----------|---------|
| `setVerticalAirflow(AirflowVerticalDirection)` | LAST, MAX_UP, UP, CENTER, DOWN, MAX_DOWN |
| `setHorizontalAirflow(AirflowHorizontalDirection)` | LAST, MAX_LEFT, LEFT, CENTER, RIGHT, MAX_RIGHT |
| `setVerticalSwingDirection(VerticalSwingDirection)` | UP_DOWN, UPSIDE, DOWNSIDE |
| `setHorizontalSwingDirection(HorizontalSwingDirection)` | LEFT_RIGHT, LEFTSIDE, CENTER, RIGHTSIDE |

### Callbacks

```cpp
// Called when data is received from the AC
// reqCode = request code, result-> 0=OK, 1=Timeout, 2=Invalid CRC, 3=Abnormal Working (Please power OFF/ON A/C breaker)
tcl.onDataReceived([](uint8_t reqCode, uint8_t result) { ... });

// Called when a Wi-Fi network reset event is detected
tcl.onWiFiResetRequest([]() { ... });
```

---

## AC Display Functions

These functions send commands to display symbols on the AC panel via the `RQ_SET_NETWORK (0x05)` protocol frame, separate from normal control commands.

| Function | Symbol | Notes |
|----------|--------|-------|
| `showAP()` | `AP` | Single-shot display* |
| `showSA()` | `SA` | Single-shot display* |
| `showPP()` | `PP` | Single-shot display* |
| `showCF()` | `CF` | **Repeatable** — displays every time it is called |
| `clearDisplay()` | *(off)* | Turns off the symbol display |
| `setDisplay(TCLDisplay)` | custom | Send a `TCLDisplay` enum value directly |

> **\*Important limitation:** `showAP()`, `showSA()`, and `showPP()` will only take effect on the **first call**. To show one of them again, a different symbol must be displayed in between. Use `showCF()` as the separator since it is the only repeatable one.
>
> Example — cycling between CF and AP:
> ```cpp
> showCF();   // Show CF
> delay(500);
> showAP();   // Show AP (works because CF was shown before it)
> delay(500);
> showCF();   // Back to CF, so AP can be triggered again next time
> ```

---

## Wi-Fi Network Reset

The library supports two methods for resetting the AC's Wi-Fi module.

### Method #0 — Original TCL method
1. Power cycle the AC circuit breaker
2. Hold **MODE + ▲** until you hear 2 beeps
3. The display will show `CF` continuously
4. Power cycle the circuit breaker again to clear the state and restore normal communication

> **Note (as of 2026-02-28):** The correct response frame to clear the `0x80` state (`dataRX[15]`) is still unknown. A circuit breaker power cycle is currently the only known way to exit this state.

### Method #1 — Recommended (no power cycle needed)
1. While the AC is on with the display on, change the setpoint from any value to **31°C**
2. Hold the **Display** button until the display turns off
3. Hold the **Display** button again until the display turns back on
4. The display will show `CF` followed by `AP`

The `onWiFiResetRequest` callback is triggered at the appropriate step in either method.

---

## Enums

```cpp
enum class TCLMode      { OFF, COOL, FAN_ONLY, DRY, HEAT, AUTO };
enum class TCLFanMode   { AUTO, QUIET, LV_1, LV_2, LV_3, LV_4, LV_5, TURBO };
enum class TCLSwingMode { OFF, VERTICAL, HORIZONTAL, BOTH };
enum class TCLPreset    { NONE, SLEEP, COMFORT, ECO };
enum class TCLDisplay   { DP_OFF=0, AP=1, SA=2, PP=4, CF=8 };
```

---

## TCLStatus Struct

```cpp
struct TCLStatus {
  bool         powerOn;           // Power state
  float        currentTemp;       // Current room temperature (°C)
  int16_t      targetTemp;        // Target setpoint (°C)
  TCLMode      mode;
  TCLFanMode   fanMode;
  TCLSwingMode swingMode;
  TCLPreset    preset;
  bool         displayOn;         // AC display panel state
  uint8_t      errorCode;         // Error code (8-bit)
  float        indoorCoilTemp;    // Indoor coil temperature (°C)
  float        outdoorCoilTemp;   // Outdoor coil temperature (°C) — byte index unconfirmed
};
```

---

## Protocol Details

| Parameter | Value |
|-----------|-------|
| Baud rate | 9600 |
| Data bits | 8 |
| Parity | Even |
| Stop bits | 1 |
| Start byte | `0xBB` |
| Checksum (control frame) | XOR of all bytes except the last |
| CRC8 (display frame) | Polynomial `0x01`, Initial value `0x00` |

---

## Debug

To enable serial debug output, uncomment the following line in `TCLAirConditioner.h`:

```cpp
#define TCL_DEBUG Serial
```

This will print TX/RX hex frames and internal state transitions to `Serial`.

---

## Credits & References

This library is based on and inspired by the following open-source projects:

- [tclac](https://github.com/I-am-nightingale/tclac) by I-am-nightingale
- [AC-hack](https://github.com/adaasch/AC-hack) by adaasch

Further extended and improved by **Somsak Elect**.

---

## License

This library is free to use for any purpose, with no restrictions.
