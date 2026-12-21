# Renault Sandero RS — ESP32 OBD-II dashboard

An extra dashboard for the **Renault Sandero RS 2.0 (F4R, 6-speed)**: an **ESP32-2432S028** board (the "Cheap Yellow Display", a 2.8" touch screen) reads the car through a **Bluetooth ELM327** adapter and shows RPM, gear, temperatures, battery and fuel, with warning symbols.

> **Project status (December 2026):** the board **connects in the car and reads live data** (first successful reading on 2026-12-21). The newest changes (pre/post-catalyst O2 sensor voltages and the trouble-code screen) **build but have not run on the board yet**; gear detection and warnings are not validated on the road. Personal project, no warranty. To flash it from a Mac, see [`CLAUDE.md`](CLAUDE.md) (in Portuguese).

<p align="center">
  <img src="docs/img/tela1-logger.png" width="32%" alt="Screen 1: logger">
  <img src="docs/img/tela2-barras.png" width="32%" alt="Screen 2: bars">
  <img src="docs/img/tela3-todos-os-dados.png" width="32%" alt="Screen 3: all data">
</p>

> **About the images:** they are captures of what the firmware itself draws (320x240, scaled 2x), taken from the board in **demo mode** with fake data. On the real LCD the colors look lighter because of the backlight, and the pairing list shows example devices. They are not photos of the board in the car. The interface is shown in Portuguese, the default language; English and French are selectable in the settings.

## What it does

- **Read-only.** It talks to the car with AT commands and OBD-II modes 01 (live data), 03 and 07 (trouble codes). It never clears codes or writes to the ECU.
- **Trouble codes** (Settings → CODES): engine light state, confirmed and pending codes with a short description, and the distance counters. Engine and emissions only: no ABS or airbag codes. "No answer" is never shown as "no faults".
- **Touch feedback:** a dot where you touch.
- **Three data screens** (a short tap switches screen; the chosen screen is remembered at power-up) and a settings screen (long press, 1.5 s).
- **Calculated gear** from RPM and speed, using the factory RS 2.0 ratio table. Calibrating in the car is only an optional fine-tune.
- **Warnings as symbols, no text, monochrome.** Each symbol has a fixed place and is either lit or ghosted (nothing blinks, except the gear box at the rev cut).
- **Three languages:** Portuguese, English and French, switched in the settings.
- **On-board pairing.** The board scans for Bluetooth devices, lists them, you pick the adapter and type the PIN on an on-screen numeric keypad. No phone needed.
- **On-screen log** of what happened on the link to the car, so you can diagnose without a laptop.
- **Brightness** manual or automatic (the board's light sensor), with an instant response.

## The screens

| Screen 1 — normal | Screen 1 — warnings (water, battery, fuel) |
|---|---|
| ![Screen 1](docs/img/tela1-logger.png) | ![Screen 1 with warnings](docs/img/tela1-avisos.png) |

| Screen 2 — normal | Screen 2 — warnings |
|---|---|
| ![Screen 2](docs/img/tela2-barras.png) | ![Screen 2 with warnings](docs/img/tela2-avisos.png) |

| Screen 3 — all data | Settings |
|---|---|
| ![Screen 3](docs/img/tela3-todos-os-dados.png) | ![Settings](docs/img/ajustes.png) |

| Pairing — device list | Pairing — PIN |
|---|---|
| ![Device list](docs/img/pareamento-lista.png) | ![Keypad](docs/img/pareamento-senha.png) |

| Log |
|---|
| ![Log](docs/img/registro.png) |

| Screen | What it shows |
|---|---|
| **1 — logger** | Arc tachometer with the shift band, big gear digit, water, oil, battery and fuel, and a fixed strip of 5 warning symbols. |
| **2 — bars** | Bars for water, oil, battery and tank, the gear in a box (which flashes near the cut) and the warning symbols in a fixed 2x2 grid. |
| **3 — everything** | Twelve values: water, oil, intake, post-catalyst O2 sensor (V), battery, fuel, load, spark advance, pre-catalyst O2 sensor (V), short and long fuel trim, and engine run time. (The screenshot above predates the two O2 cells: it still shows ambient and lambda.) |
| **Settings** | Brightness (manual/auto), background (off or lit, with a color choice), language, calibrate gears, Bluetooth (redo pairing), log and exit. |
| **Pairing** | Every Bluetooth device the scan finds (no filtering, in the order found; unnamed devices show their address) and a numeric keypad for the PIN. |
| **Codes** | Engine light, confirmed and pending trouble codes, distance with the light on and since codes were cleared. |
| **Log** | The last 24 events of the link, kept in flash. |

The bottom-right corner shows the link state (connecting, no signal, no reply, ignition off, link lost, no adapter, demo).

### Warnings

The limits live in [`firmware/painel/config.h`](firmware/painel/config.h). Current values:

| Symbol | Lights up when |
|---|---|
| Tachometer (rev cut) | RPM ≥ 5500 (the gear box on screen 2 flashes) |
| Thermometer | water ≥ 105 °C |
| Oil can | oil ≥ 130 °C |
| Battery | voltage < 12.2 V or > 15.2 V, with the engine running |
| Fuel pump | tank < 10 % |

The real F4R rev limiter was not confirmed (the spec sheet gives a maximum around 6500 rpm); 5500 is the author's choice.

### Demo mode

Power the board on **with a finger on the screen** to enter demo mode: fake data that cycles through scenes (normal, low fuel, water+battery+fuel, oil+high battery) every 8 s, with the RPM sweeping up to 7000. It is for looking at the screens and warnings without the car.

## Hardware

| Part | Detail |
|---|---|
| Board | ESP32-2432S028R (320x240 ST7789 or ILI9341 display, XPT2046 resistive touch, light sensor on GPIO34). The capacitive-touch version (S028C) is not configured. |
| Adapter | **Classic** Bluetooth ELM327 (SPP). BLE-only adapters do not work with this firmware. |
| Power | The board's USB-C (5 V from the car). |

Some batches of the board use a different display controller, and the touch needs its own calibration: see `PANEL_ST7789`, `INVERT_COLORS` and `TOUCH_CAL` in `config.h`.

## Build and flash

Requirements: **arduino-cli** (or the Arduino IDE), the **esp32:esp32 2.0.17** core and the **LovyanGFX 1.2.x** library.

```powershell
arduino-cli core install esp32:esp32@2.0.17
arduino-cli lib install LovyanGFX
arduino-cli compile --fqbn esp32:esp32:esp32:PartitionScheme=huge_app firmware/painel
arduino-cli upload -p COM6 --fqbn esp32:esp32:esp32:PartitionScheme=huge_app firmware/painel
```

Replace `COM6` with your board's port. The `huge_app` partition scheme is required (the firmware is about 1.2 MB).

## First use: pairing the adapter

1. Plug the adapter into the car's OBD port with the ignition or accessory on, and **disconnect it from your phone** (it only accepts one connection at a time).
2. Power the board. With no saved adapter it opens the pairing screen by itself and starts scanning (about 10 s). If nothing is found it scans again on its own; **SCAN** repeats it manually.
3. Tap the adapter in the list. Every device the scan finds is shown, unfiltered (4 per page, **MORE** goes to the next page); unnamed devices appear with their address.
4. Type the PIN (usually 1234 or 0000; an empty PIN means 1234) and tap **OK**.
5. On success the board saves the address, PIN and name in flash and goes back to the data screens. Next time it connects directly.

To change the adapter: **Settings → BLUETOOTH → REDO** (clears the saved adapter and restarts the board).

The board hides itself from other devices (it does not show up in your phone's Bluetooth list): it is the one that looks for the adapter. The connection uses the same order as the Android diagnostic app in this repository: secure connection first (with the PIN) and, if that fails, the open one, because many clones only accept the latter.

### If it does not connect

Open **Settings → LOG**. Every line is an event with the data that explains it, for example `BT saw 3: OBDII`, `BT OBDII: secure no, open no` (the link failed at each stage), `car linked: CAN 11/500`, `adapter did not answer ATZ` or `Bluetooth lost after 42 s`. The board also writes the scan and the connection to the serial port (115200 baud), with the address and name of each device.

## Gears

The factory RS 2.0 table is in [`gear.h`](firmware/painel/gear.h): ratios 3.73 / 2.10 / 1.63 / 1.29 / 1.02 / 0.81, final drive 4.12 and 205/45 R17 tyres. The gear is the ratio closest to RPM ÷ speed. Because the table is theoretical (nominal tyre), check it on the road. The optional calibration (Settings → CALIBRATE) only replaces the factory table after all 6 gears have been learned; cutting the power halfway keeps the previous one.

## Repository layout

```
firmware/painel/   Arduino firmware (painel.ino, screens, languages, OBD, gears, pairing, diagnostics)
tests/             PC tests for the OBD/diagnostics parsing (no Arduino needed)
tools/             font and logo generator (make_fonts.py)
case/              3D-printed case (Python generators, STL files, test gauges)
android/           Android diagnostic app (APK built without Gradle)
obd_probe.py       ELM327 probe for the PC, standard library only
docs/HANDOVER.md   development notes in order, with decisions and open items (in Portuguese)
```

### Android diagnostic app

`android/` has a small app (Java, no dependencies) that connects to the adapter already paired on the phone, lists the data the car reports, measures the read rate and shares a report. It is what showed that the adapter works, and it served as the reference for the firmware's connection order. Build the APK with `android/build.ps1` (needs the Android SDK).

### Case

| Assembled | Open (base, board and bezel) |
|---|---|
| ![Case assembled](docs/img/caixa-montada.png) | ![Case open](docs/img/caixa-aberta.png) |

Previews generated by `case/caixinha/make_case.py` from the current model.

`case/` has the generators (Python: trimesh, manifold3d, numpy, scipy, pillow) and the case STL files (bezel, base, stand), plus gauge parts to prove on the real board the measurements that were still guesses. **None of it has been validated by printing**; see the open items in `docs/HANDOVER.md`. Test material: PETG; for the car, ASA (PETG softens around 75–80 °C).

## Open items

- Validate in the car: O2 sensor cells, trouble-code screen, stable reading while driving, gear calibration and check.
- Print and test the case.
- Real photos of the board (the images in this README are captures of the firmware).

## Disclaimer and license

- Code under **GPL-3.0** (see [`LICENSE`](LICENSE)). The letter font is Inter (SIL Open Font License).
- Personal, independent project, **not affiliated with Renault**. "Renault", "Renault Sport" and "Sandero" are trademarks of their owners. The logo used in the bottom strip (`tools/renault_sport.png`, embedded in `fonts.h`) is for personal use and is **not licensed by this project**; replace it before redistributing beyond personal use.
- The firmware only reads data from the car, but use it at your own risk: do not look at the screen while driving and do not rely on it for safety decisions.
