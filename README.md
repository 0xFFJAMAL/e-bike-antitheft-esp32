# e-bike antitheft esp32

**e-bike antitheft esp32** is an ESP32-based e-bike locking controller with an additional Bluetooth media remote.

The project is distributed as a **single release** containing two firmware variants:

- **ESP32** — for classic ESP32 boards;
- **ESP32-S3** — the same main logic adapted to the S3 firmware variant and its current GPIO mapping.

Both versions use the same anti-theft concept: the ESP creates a password-protected Wi-Fi access point. When an authorized device that knows the Wi-Fi password connects to the ESP, the firmware releases the e-bike parking/lock signal. When no Wi-Fi client is connected, the bike returns to the locked state.

As a bonus, both firmware variants also expose a **Bluetooth Low Energy HID media remote** for a smartphone, providing physical controls for volume, tracks and play/pause.

> [!WARNING]
> This is a DIY hardware project, not a certified vehicle security product. Test the lock/unlock behavior safely before using it on a real e-bike. Never connect an ESP32 GPIO directly to the motor phase wires, traction battery, or another high-voltage/high-current circuit.

## Features

- Password-protected Wi-Fi access point.
- Automatic e-bike lock/unlock based on the presence of a connected Wi-Fi client.
- Locked by default after boot.
- Automatic re-lock when the authorized Wi-Fi device disconnects.
- Red/green lock-status outputs.
- Local status page at `http://192.168.4.1/`.
- BLE HID media remote.
- Volume up / volume down.
- Next / previous track.
- Play / pause.
- BLE bonding, encryption and six-digit passkey pairing.
- Separate firmware variants for ESP32 and ESP32-S3 in the same release.
- Wi-Fi password and BLE passkey stored outside the public source code in `secrets.h`.

## How the anti-theft system works

The anti-theft function is intentionally simple.

```text
E-bike powered on
      |
      v
ESP32 starts its protected Wi-Fi AP
      |
      v
Is at least one Wi-Fi client connected?
      |
   +--+--+
   |     |
  NO    YES
   |     |
   v     v
LOCK   UNLOCK
RED    GREEN
   |     |
   +-- continuously monitored --+
```

The firmware checks the Wi-Fi AP for associated clients approximately every `100 ms`.

- **0 clients:** the parking/motor control output is set to the locked state.
- **1 or more clients:** the parking/motor control output is set to the unlocked state.
- **Client disconnects:** the bike is locked again automatically.

The smartphone does not need an application specifically for the anti-theft function. It only needs to know the private Wi-Fi SSID/password and remain associated with the ESP access point.

> [!IMPORTANT]
> The Wi-Fi password effectively acts as an unlock credential. Use a long, unique password and do not publish or reuse it.

## BLE media remote

The media controls are independent from the Wi-Fi unlock function.

The ESP advertises over Bluetooth as:

```text
Bike Music Remote
```

After pairing with the smartphone using the configured BLE passkey, the physical buttons can send standard HID consumer-control commands:

| Button | Smartphone action |
|---|---|
| VOL+ | Volume up |
| VOL- | Volume down |
| NEXT | Next track |
| PREV | Previous track |
| PLAY | Play / pause |

## Repository structure

```text
e-bike-antitheft-esp32/
├── E-bike-antitheft-esp32/
│   ├── E-bike-antitheft-esp32.ino
│   └── secrets.example.h
├── E-bike-antitheft-esp32S3/
│   ├── E-bike-antitheft-esp32S3.ino
│   └── secrets.example.h
├── .gitattributes
├── .gitignore
└── README.md
```

Both folders belong to the same **e-bike antitheft esp32** release. Choose only the folder that matches your controller board.

---

# ESP32 firmware

## ESP32 GPIO mapping

The classic ESP32 firmware currently uses the following pins:

| Function | GPIO | Direction / behavior |
|---|---:|---|
| Parking / lock control | 17 | Output |
| Green status LED | 16 | Output |
| Red status LED | 4 | Output |
| Volume + | 25 | Button input |
| Volume - | 26 | Button input |
| Next track | 27 | Button input |
| Previous track | 32 | Button input |
| Play / pause | 33 | Button input |

### ESP32 connection overview

```text
                        CLASSIC ESP32
                  +-----------------------+
                  |                       |
Parking control <-| GPIO17                |
Green LED       <-| GPIO16                |
Red LED         <-| GPIO4                 |
                  |                       |
VOL+ input      ->| GPIO25                |
VOL- input      ->| GPIO26                |
NEXT input      ->| GPIO27                |
PREV input      ->| GPIO32                |
PLAY input      ->| GPIO33                |
                  |                       |
GND -------------| GND                   |
                  +-----------------------+
```

### Parking / lock output

The firmware is designed to control the e-bike's **parking/brake/lock control line through an external switching stage**, such as the existing AO3400A/open-drain interface used by the project.

```text
ESP32 GPIO17
     |
     v
[ switching / interface stage ]
     |
     v
E-bike controller PARKING / BRAKE / LOCK input

ESP32 GND ---------------- Common low-voltage reference, when required
```

**Do not connect GPIO17 directly to the traction battery, motor wires, or a high-voltage controller output.** The exact external interface must match the electrical requirements of your e-bike controller.

### ESP32 media buttons

In the classic ESP32 firmware, the media-button inputs preserve the project's **transistor-buffered input logic**:

```text
Physical button
     |
     v
[ transistor / input buffer ]
     |
     +----> ESP32 button GPIO

Released -> LOW
Pressed  -> HIGH
```

The firmware still configures the inputs with `INPUT_PULLUP`, but the press event for this version is detected as **HIGH** because of the existing transistor input stage.

---

# ESP32-S3 firmware

The ESP32-S3 firmware follows the same overall Wi-Fi anti-theft and BLE media-control logic as the classic ESP32 version. The principal differences are the GPIO assignments and button electrical behavior.

## ESP32-S3 GPIO mapping

The current S3 source supplied with this release defines:

| Function | GPIO | Direction / behavior |
|---|---:|---|
| Parking / lock control | 23 | Output |
| Green status LED | 26 | Output |
| Red status LED | 27 | Output |
| Volume + | 32 | Button input |
| Volume - | 33 | Button input |
| Next track | 25 | Button input |
| Previous track | 21 | Button input |
| Play / pause | 22 | Button input |

> [!CAUTION]
> This release intentionally preserves the GPIO mapping from the supplied ESP32-S3 firmware without changing it. ESP32-S3 boards and modules vary, and some GPIO numbers in the current source may not be exposed or usable on a standard S3 target. **Verify every pin against your exact board/module schematic before wiring or flashing.**

> [!NOTE]
> The current ESP32-S3 sketch still contains legacy **display-only** GPIO text in the Serial startup message and local status page (`GPIO4/5/6` and parking `GPIO4`). The actual GPIOs used by the firmware are the constants listed above: parking `GPIO23`, green `GPIO26`, red `GPIO27`. These old text labels do not change the electrical behavior of the sketch.

### ESP32-S3 connection overview

```text
                       ESP32-S3 VARIANT
                  +-----------------------+
                  |                       |
Parking control <-| GPIO23                |
Green LED       <-| GPIO26                |
Red LED         <-| GPIO27                |
                  |                       |
VOL+ button     ->| GPIO32                |
VOL- button     ->| GPIO33                |
NEXT button     ->| GPIO25                |
PREV button     ->| GPIO21                |
PLAY button     ->| GPIO22                |
                  |                       |
GND -------------| GND                   |
                  +-----------------------+
```

### ESP32-S3 parking / lock output

As with the classic ESP32 firmware, the parking GPIO is a **logic-control output for an external interface stage**.

```text
ESP32-S3 GPIO23
       |
       v
[ switching / interface stage ]
       |
       v
E-bike controller PARKING / BRAKE / LOCK input
```

Do not use the GPIO as a power switch for the motor or battery.

### ESP32-S3 media buttons

The S3 firmware detects a pressed button as **LOW** and uses the ESP32 internal pull-up:

```text
ESP32-S3 GPIO ----+---- physical button ---- GND
                  |
             INPUT_PULLUP

Released -> HIGH
Pressed  -> LOW
```

Wire each button between its assigned GPIO and GND if your hardware follows this direct-button arrangement.

---

# Installation

## Requirements

You need:

- an ESP32 or ESP32-S3 development board matching the selected firmware;
- Arduino IDE or another compatible ESP32 Arduino build environment;
- Espressif ESP32 Arduino core;
- **NimBLE-Arduino** library;
- a suitable low-voltage power supply for the ESP board;
- an electrically appropriate interface between the ESP GPIO and the e-bike controller lock/parking input;
- optional red/green status LEDs or compatible LED driver modules;
- optional five media-control buttons.

`WiFi` and `WebServer` are supplied by the ESP32 Arduino core.

## 1. Choose the firmware

For a classic ESP32 open:

```text
E-bike-antitheft-esp32/E-bike-antitheft-esp32.ino
```

For the ESP32-S3 variant open:

```text
E-bike-antitheft-esp32S3/E-bike-antitheft-esp32S3.ino
```

Do not combine the two sketches.

## 2. Create your private configuration

Each firmware folder contains:

```text
secrets.example.h
```

Make a copy in the **same folder** and rename the copy to:

```text
secrets.h
```

For example:

```bash
cp E-bike-antitheft-esp32/secrets.example.h \
   E-bike-antitheft-esp32/secrets.h
```

Or for S3:

```bash
cp E-bike-antitheft-esp32S3/secrets.example.h \
   E-bike-antitheft-esp32S3/secrets.h
```

Edit `secrets.h` and configure your own values:

```cpp
static const char* WIFI_AP_SSID = "YOUR_PRIVATE_BIKE_AP";
static const char* WIFI_AP_PASSWORD = "YOUR_LONG_UNIQUE_PASSWORD";
static const uint32_t BLE_PASSKEY = 654321;
```

Use a unique Wi-Fi password and change the example BLE passkey.

`secrets.h` must **never** be committed or included in a shared archive. Before
creating it in a Git checkout, add `secrets.h` to `.git/info/exclude`. This rule
is local to that checkout and is not included in the downloaded project. If
you start from a ZIP, initialize Git and add the local exclusion before your
first commit. Publish only `secrets.example.h`, never your actual credentials.

## 3. Install the library

In Arduino IDE, install **NimBLE-Arduino** using Library Manager.

The sketch uses:

```cpp
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>
```

## 4. Select the board

### ESP32

Select the board definition appropriate for your classic ESP32 module, then select the correct serial/USB port.

### ESP32-S3

Select the exact ESP32-S3 board/module definition that matches your hardware. Because S3 modules differ in exposed pins, Flash/PSRAM configuration and USB behavior, verify the current GPIO mapping before applying power to connected hardware.

## 5. Flash the firmware

Compile and upload the selected sketch.

Open Serial Monitor at:

```text
115200 baud
```

At boot, the ESP initializes the lock system first and starts in the **locked** state, then initializes the BLE HID remote.

## 6. Connect the authorized phone to Wi-Fi

On the smartphone:

1. Open Wi-Fi settings.
2. Find the SSID configured in `secrets.h`.
3. Enter the private Wi-Fi password.
4. Keep the phone connected to the ESP access point while riding.

When the phone successfully associates with the access point, the firmware detects at least one connected station and changes the e-bike parking/lock output to **UNLOCKED**.

When the phone disconnects and there are no remaining clients, the output returns to **LOCKED**.

> [!NOTE]
> Some smartphones automatically leave Wi-Fi networks that have no Internet access or switch back to mobile data / another known Wi-Fi network. Configure the phone so that it remains associated with the e-bike ESP access point when you expect the bike to stay unlocked.

## 7. Check the local status page

While connected to the e-bike Wi-Fi network, open:

```text
http://192.168.4.1/
```

The page reports information such as:

- number of connected Wi-Fi clients;
- motor lock state;
- BLE remote connection state;
- firmware GPIO information where provided by the sketch.

## 8. Pair the BLE media remote

Open Bluetooth settings on the smartphone and pair with:

```text
Bike Music Remote
```

Use the six-digit passkey configured in `secrets.h` when requested.

After successful encrypted pairing, the five physical buttons can control compatible media applications on the smartphone.

---

# Normal operating sequence

A typical ride looks like this:

```text
1. Power on the e-bike
2. ESP boots -> LOCKED
3. Phone connects to private ESP Wi-Fi
4. ESP detects the phone -> UNLOCKED
5. Optional: phone is paired to "Bike Music Remote" over BLE
6. Media buttons control music
7. Phone leaves/disconnects from ESP Wi-Fi
8. ESP detects zero Wi-Fi clients -> LOCKED
```

Wi-Fi is responsible for the anti-theft presence/unlock function. BLE is responsible only for the optional multimedia controls.

# Status LEDs

The firmware exposes separate outputs for two status indicators:

- **Green:** bike is allowed/unlocked;
- **Red:** bike is locked.

The exact LED wiring depends on whether you use bare LEDs, a transistor driver, or an existing LED module. Always include the appropriate current limiting/driver circuitry for your hardware.

# Security notes

The current release considers **successful association with the private Wi-Fi access point** sufficient authorization to unlock the e-bike.

For safer use:

- use a long unique WPA password;
- do not reuse the same password on unrelated devices;
- use a unique BLE passkey;
- change credentials if they are ever exposed;
- test that loss of Wi-Fi reliably returns the controller to the locked state;
- treat this project as an additional electronic lock/control layer, not as the only physical theft protection for a valuable bicycle.

A future version could add stronger authentication, credential provisioning, device identity checks, explicit challenge/response authorization and recovery procedures.

# Hardware safety

An e-bike may contain battery and controller voltages far above the safe limits of an ESP32.

- ESP32 GPIO is a **logic-level signal**, not a power output.
- Never connect the traction battery directly to an ESP GPIO.
- Never connect motor phase wires to the ESP.
- Use a regulator appropriate for powering the ESP from the bike electrical system.
- Use a suitable transistor, MOSFET, optocoupler or other interface when the controller input requires it.
- Confirm voltage levels with a multimeter and the controller documentation before connecting the ESP.
- Ensure a common reference only where the chosen interface requires it.
- Test lock/unlock with the wheel safely unloaded before road use.

# License

This project is licensed under the [MIT License](LICENSE).

Copyright (c) 2026 Wh0SaintN0w.
