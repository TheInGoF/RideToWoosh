# RideToWooshHID

<p align="center">
  <img src="images/logo.png" alt="RideToWooshHID logo" width="120">
</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-blue.svg" alt="License: GPL v3"></a>
  <img src="https://img.shields.io/badge/platform-ESP32--S3-fc6719" alt="Platform: ESP32-S3">
  <img src="https://img.shields.io/badge/UI-EN%20%C2%B7%20DE-19b6ff" alt="UI: English and German">
  <img src="https://img.shields.io/badge/wiring-none-2fd07a" alt="No wiring required">
</p>

*Turn your **Zwift Ride** handlebar controller into a freely configurable Bluetooth
keyboard — for MyWhoosh, Zwift, Rouvy and anything else that takes a keyboard, on
PC, Mac, iPad or Apple TV. No subscription, no PC helper script. Set up from your phone;
the stick updates itself over Wi-Fi.*

> Personal hobby project. Provided as-is, with no warranties or support guarantees.

> **Not affiliated with, endorsed by, or connected to Zwift or MyWhoosh.** "Zwift
> Ride" and "MyWhoosh" are named only descriptively. No brand logos, fonts or assets
> are used.

## Contents

[What it does](#what-it-does) · [What you need](#what-you-need) · [Get started](#get-started) ·
[Web interface](#web-interface) · [Wi-Fi and updates](#wi-fi-and-updates) ·
[Build it yourself](#build-it-yourself) · [Troubleshooting](#troubleshooting) ·
[For developers](#for-developers)

## What it does

The Zwift Ride controller speaks a Bluetooth protocol that only a few apps understand.
RideToWooshHID reads its buttons and types them as ordinary keys, so **any** training
app with keyboard shortcuts can use the shifters, D-pad, buttons and steering levers.

- No subscription, no helper app, nothing running on your PC.
- **Wireless end to end**, also on Apple TV.
- Every button is **freely assignable**; presets for MyWhoosh and Zwift.
- Set up from your phone: the stick has a **web interface** (English and German).
- The stick joins **your Wi-Fi** and **updates itself** from this repository's releases.

## What you need

- An **ESP32-S3 board** with at least 4 MB flash, for example an ESP32-S3-DevKitC-1
  (any N8/N16 variant) or one of its clones. About €8–15.
- A USB-C cable and any USB power source (a power bank on the bike works).

There is nothing to wire or solder. A plain ESP32 (without "-S3") is not supported.

> The button decoding relies on the Zwift Ride's current Bluetooth protocol. A future
> Ride firmware update (installed through the Zwift app) could change it.

| Training app | Keys | Status |
|---|---|---|
| MyWhoosh | `I` / `K` shift (default) | works |
| Zwift | arrow keys (preset) | expected to work, reports welcome |
| Rouvy and others | assign as needed | expected to work, reports welcome |

## Get started

### 1. Flash the firmware (once, over USB)

1. Download `RideToWooshHID-<version>-factory.bin` from the
   [latest release](https://github.com/TheInGoF/RideToWoosh/releases/latest).
2. Connect the board over USB and write the file to address `0x0`:
   - in the browser (Chrome or Edge) with the
     [ESP web flasher](https://espressif.github.io/esptool-js/): *Connect*, set
     *Flash Address* `0x0`, choose the file, *Program*; or
   - on the command line: `esptool.py --chip esp32s3 write_flash 0x0 RideToWooshHID-<version>-factory.bin`
3. Press the board's reset button.

Later versions install over Wi-Fi. You can also [build it yourself](#build-it-yourself).

### 2. Set up Wi-Fi

1. On your phone, join the Wi-Fi **`RideToWooshHID`** (password `ridetowoosh`).
2. The set-up page opens by itself. If not, open `http://192.168.4.1`.
3. Choose your home network and enter its password.
4. From now on the stick is at **`http://ridetowoosh.local`** in your network.

You can skip this step; everything except updates also works through the stick's own
access point. If your Wi-Fi is not reachable, the stick opens its access point again
after about 20 seconds, so you can always get in.

### 3. Connect

1. **Training device:** in the Bluetooth settings of your tablet, PC or Apple TV, pair
   **`RideToWooshHID`**. It appears as a keyboard and reconnects by itself later.
2. **Handlebar:** turn on the Zwift Ride. If it is connected to the Zwift app, disconnect
   it there first. The stick finds it by itself.

The start page shows both connections. Press a button on the handlebar: it lights up
on the page, and your training app receives the key.

## Web interface

<p align="center">
  <img src="images/screenshot-home.png" alt="Start: connections, live handlebar, history" width="200">
  <img src="images/screenshot-keys.png" alt="Keys: one key per button" width="200">
  <img src="images/screenshot-picker.png" alt="Key picker" width="200">
  <img src="images/screenshot-settings.png" alt="Settings: Wi-Fi, update, Bluetooth, device" width="200">
</p>

- **Home** – both connections at a glance, the live handlebar (pressed buttons light
  up), the key that is being sent, and the last 50 presses.
- **Keys** – tap a field and choose the key. Works on a phone; a connected keyboard
  works too (press the key you want). Presets for MyWhoosh and Zwift. Every change is
  saved at once, with **Undo**.
- **Settings** – Wi-Fi, firmware update, Bluetooth pairing, tap or hold, language,
  device information, restart.

**Tap or hold:** by default each press is one short keystroke (good for shifting).
With *Hold*, the key stays down as long as you press the button (good for steering).

**Keyboard layout:** keys are sent as from a US keyboard. If your training device is
set to another layout, some keys differ (German: Y and Z are swapped).

**Switching the training device:** *Settings → Delete pairing*, then remove
`RideToWooshHID` on the old device and pair it on the new one.

`GET /status` returns the current state as JSON (version, connections, Wi-Fi, uptime,
free memory) for scripts.

## Wi-Fi and updates

When you open the web interface, the stick asks GitHub whether this repository has a
newer release. If so, the page shows the version and its release notes, and you install
it with one tap. With *Install updates automatically* the stick also checks once a day
and installs by itself, but only while the handlebar is not connected.

An update cannot brick the stick:

- The new firmware is written to a second slot; the running one stays untouched.
- Size and SHA-256 checksum are compared with what GitHub announced, and the image is
  verified, before the stick switches slots.
- If the download breaks off, nothing changes.
- If a new firmware does not start properly, the bootloader returns to the previous one.

If the automatic way ever fails, *Settings → Upload a firmware file by hand* takes
`firmware-esp32s3.bin` from the release page.

**Security in short:** the web interface has no login. Everyone in your Wi-Fi can open
it, as with most home devices. Do not expose it to the internet. The access point's
default password is public; change it in the settings if you use the access point
regularly. Pages from other websites cannot control the stick through your browser.

## Build it yourself

### PlatformIO (used for the releases)

```bash
pio run              # build
pio run -t upload    # flash over USB
pio device monitor   # serial log, 115200 baud
```

Library versions are pinned in `platformio.ini`.

### Arduino IDE

1. Install the board package **esp32 by Espressif**.
2. Install the libraries: **NimBLE-Arduino** (h2zero, 2.x), **ESPAsyncWebServer** and
   **AsyncTCP** (both by *ESP32Async*), **ArduinoJson** (7.x) from the Library Manager,
   and [ESP32-NIMBLE-Keyboard](https://github.com/Berg0162/ESP32-NIMBLE-Keyboard)
   (Berg0162) as a ZIP (*Sketch → Include Library → Add .ZIP Library*).
3. Open `RideToWooshHID/RideToWooshHID.ino`.
4. Tools menu: Board **ESP32S3 Dev Module**, USB CDC On Boot **Enabled**. The partition
   scheme does not matter: the `partitions.csv` next to the sketch is used.
5. Upload.

Only one Bluetooth keyboard library may be installed, and it must be the NimBLE one
(the older `ESP32-BLE-Keyboard` collides with NimBLE-Arduino).

### Coming from version 1.0.0

Version 2 uses a new flash layout (two firmware slots for updates). Flash it **once
over USB** as described above; a 1.0.0 stick cannot update itself. Your key mapping
has to be set again afterwards.

## Troubleshooting

| Symptom | Likely cause | What to do |
|---|---|---|
| Wi-Fi `RideToWooshHID` not visible | The stick is in your home Wi-Fi | Open `http://ridetowoosh.local`. The access point only runs without Wi-Fi |
| `ridetowoosh.local` does not open | The device does not resolve `.local` names (some Android versions) | Use the IP address (shown in *Settings → Device*, or in your router) |
| Handlebar stays on "Searching" | The Ride is connected to the Zwift app | Close Zwift or disconnect it there |
| Handlebar connects, no buttons arrive | Unknown Ride firmware variant | Open an issue with the serial log (it lists what was found) |
| Training device does not connect after switching | Old pairing | *Settings → Delete pairing*, remove the device on both sides, pair again |
| A key arrives as another character | Keyboard layout of the training device | Assign the key that produces the wanted character on a US layout |
| Shifting repeats | *Hold* is on | *Settings → Key press → Tap* |
| Update: "GitHub cannot be reached" | No internet in that Wi-Fi, or outdated certificates | Check the Wi-Fi; otherwise upload the firmware file by hand |
| Update: "old flash layout" | The stick was flashed with version 1 | Flash once over USB |

## For developers

```text
RideToWooshHID/            the sketch (opens in the Arduino IDE)
  RideToWooshHID.ino       setup() and loop()
  partitions.csv           flash layout: two firmware slots + own config storage
  src/
    app.cpp                main loop: owns all state
    config.h               version, names
    input/                 buttons, Ride protocol, Bluetooth link to the Ride
    output/                key codes, Bluetooth keyboard
    storage/               key mapping and settings in flash
    net/                   Wi-Fi, access point, name in the network
    web/                   web server, WebSocket protocol, embedded page
    update/                update from GitHub, version compare, root certificates
web/                       the web interface as normal files (HTML, CSS, JS, texts)
tools/                     build helpers, test server, screenshots
test/                      tests that run on a PC
```

**Web interface without a stick:** `python3 tools/dev_server.py` serves `web/` with
made-up data at `http://localhost:8080`. After changing `web/`, run
`python3 tools/embed_web.py` (PlatformIO does this by itself) so the firmware contains
the new page.

**Tests:** `test/run.sh` checks the protocol decoder, key names and version compare on
a PC (needs g++).

**How it works inside:** the main loop owns all state. The Bluetooth, web server and
update tasks only send it messages through queues, so nothing is shared between tasks.
Button changes travel through their own queue and are turned into keys first.

**Protocol:** the Ride sends message `0x23` with a protobuf button map in which a
pressed button is a **0** bit, plus the analog levers (−100…100). The layout follows
the public reverse engineering by MAKINOLO. See `src/input/ride_protocol.h`.

**Releases:** raise `FW_VERSION` in `src/config.h`, add the section to `CHANGELOG.md`,
then start the *Release* workflow by hand. It builds, tags `v<version>` and attaches
the firmware files.

## Contributing

Issues and pull requests are welcome, see [CONTRIBUTING.md](CONTRIBUTING.md).

## License

GNU General Public License v3.0, see [LICENSE](LICENSE). Derivatives must stay under
the GPL.

## Acknowledgements

- **MAKINOLO** – public reverse engineering of the Zwift Ride protocol, the basis of
  the button mapping.
- The wider **Zwift Play/Ride reverse-engineering projects** that documented services,
  characteristics and button bits.
- **Berg0162** – the NimBLE-2.x keyboard library `ESP32-NIMBLE-Keyboard`.
- **h2zero** (NimBLE-Arduino), **ESP32Async** (web server), **Benoît Blanchon** (ArduinoJson).

If your project helped and is not listed, please open an issue.

## On LLM use

Built human-in-the-loop with an LLM: the idea and every design decision are human,
the implementation is largely model-written from targeted, well-scoped prompts.

---

[![Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/lordvonbaum)

> Donations are voluntary and solely support the project. They do not influence the
> prioritisation of bugs, feature requests or support enquiries.
