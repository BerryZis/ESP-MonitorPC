# ESP-MonitorPC

A small desk display for PC stats. An ESP32-WROOM drives a 2.8 inch screen that shows CPU, GPU and RAM use, plus CPU and GPU temperatures. The PC sends the numbers over the same USB cable that powers the board.

![The display with sample numbers](images/screen.png)

| What | Status |
|---|---|
| Wiring, firmware and PC script | Working |
| 3D-printed case, both versions | Designed, **not printed or test-fitted yet** |

## Parts

- ESP32-WROOM development board, about 52 x 28.5 mm, with a CP210x USB chip
- 2.8 inch SPI TFT screen, 240 x 320, ST7789 controller ([the listing used here](https://he.aliexpress.com/item/1005012065431651.html), which also sells other sizes)
- 8 female-to-female jumper wires
- A USB **data** cable. A charge-only cable lights the board's LED, but Windows won't see the board.
- For the case: M3 x 6 mm screws, 8 for the first version or 10 for the compact one

## 1. Connect the hardware

Unplug the ESP32 from USB before you connect or move any wire.

| Screen pin | ESP32 pin | Purpose |
|---|---|---|
| GND | GND | Ground |
| VCC | 3V3 | Power |
| SCL | D18 (GPIO18) | SPI clock |
| SDA | D23 (GPIO23) | SPI data |
| RES | D4 (GPIO4) | Reset |
| DC | D2 (GPIO2) | Data / command |
| CS | D15 (GPIO15) | Chip select |
| BLK | D32 (GPIO32) | Backlight |

1. Connect GND first, then the six signal wires, then VCC.
2. Check that VCC goes to **3V3, not VIN**. VIN carries 5V, and it isn't confirmed that this screen accepts 5V.
3. Check every wire against the table, using the labels printed on both boards.
4. Plug the ESP32 straight into the PC with the data cable. It should appear in Device Manager under **Ports (COM & LPT)** as a Silicon Labs CP210x.

If you use other pins, change the `PIN_` values at the top of [src/main.cpp](src/main.cpp). SCL and SDA use the ESP32's default SPI pins.

## 2. Flash the firmware

Install [PlatformIO](https://platformio.org/install), then run this in the project folder:

```powershell
pio run --target upload
```

The first build downloads the ESP32 tools and the Adafruit display library. When it finishes, the screen shows "Waiting for PC...".

If uploading fails, close anything else that is using the port, including `send-stats.ps1`. If it still fails, unplug the board, take off the D2 wire, and try again. Put the wire back afterwards.

## 3. Set up CPU temperature (optional)

Windows has no reliable CPU temperature of its own, so this comes from [LibreHardwareMonitor](https://github.com/LibreHardwareMonitor/LibreHardwareMonitor) and its PawnIO sensor driver. Without them the screen shows `--` for the CPU temperature, and everything else works.

```powershell
winget install --id LibreHardwareMonitor.LibreHardwareMonitor --exact
```

```powershell
winget install --id namazso.PawnIO --exact
```

1. Run LibreHardwareMonitor **as administrator**.
2. In its **Options** menu, turn on the remote web server on port **8085**.
3. Set the sensor for your CPU. The script uses `/intelcpu/0/temperature/6`, which is "CPU Package" on an Intel i7-7700. For another CPU, open <http://127.0.0.1:8085/data.json>, find your CPU's temperature sensor, and put its `SensorId` in [send-stats.ps1](send-stats.ps1).

> **Security:** the web server listens on your network, even when it is set to 127.0.0.1. Windows Firewall is what keeps other devices out. If Windows asks whether to allow LibreHardwareMonitor through, choose no.

## 4. Send the stats

```powershell
powershell -ExecutionPolicy Bypass -File .\send-stats.ps1
```

The script finds the board by itself and sends an update about once a second. It doesn't need administrator rights. Stop it with Ctrl+C. Only one program can use the board's port at a time.

| Option | Use |
|---|---|
| `-Port COM3` | Choose the port, for example if your board has a different USB chip |
| `-Seconds 60` | Stop after that many seconds |

Neither the script nor LibreHardwareMonitor starts with Windows, so start both again after a restart.

GPU use and temperature come from `nvidia-smi`, so they need an NVIDIA graphics card and driver.

## What the screen shows

- The rings and the RAM bar turn red at 85%.
- Temperatures turn amber at 70 °C and red at 85 °C.
- `--` means that number isn't available.
- "No data from PC" appears after about 5 seconds without an update.

Each update is one line of text at 115200 baud, with `-1` for a missing value:

```text
cpu%,cpuTempC,gpu%,gpuTempC,ram%
```

## 5. Print the case

> **Neither version has been printed yet.** Measure your ESP32 board and screen first, and expect to check the fit on the first print.

| | First version | Compact |
|---|---|---|
| Preview | ![First version](images/case.png) | ![Compact version](images/case-compact.png) |
| Width x height | about 95 x 72 mm | about 95 x 72 mm |
| Depth | about 73 mm | about 52 mm |
| ESP32 position | Lying flat | Standing upright |
| USB cable | Out the back | Out the right side, seen from the front |
| M3 x 6 mm screws | 8 | 10 |
| PLA | about 84 g | about 64 g |
| Both parts, ready to slice | [display-case.3mf](case/display-case.3mf) | [display-case-compact.3mf](case/compact/display-case-compact.3mf) |
| Body | [case-body.stl](case/case-body.stl) | [compact-body.stl](case/compact/compact-body.stl) |
| Screen frame | [case-bezel.stl](case/case-bezel.stl) | [compact-bezel.stl](case/compact/compact-bezel.stl) |

- **Settings in the 3MF files:** 0.2 mm layers, 3 walls, and 30% infill for the frame or 20% for the body. The parts are designed to print without supports.
- **Screen direction:** the screen's pins go on the left, seen from the front. If the picture is upside down, change `tft.setRotation(3)` to `tft.setRotation(1)` in `src/main.cpp` and flash again.
- **Wires:** there is room for straight pins with 14 mm jumper plugs, but not for a breadboard. The compact version leaves about 6 mm for the wires to bend.
- **Stability:** both cases are light and can tip if pushed at the top, the compact one more easily. Stick-on rubber feet help stop them sliding.

## Troubleshooting

| Problem | Try |
|---|---|
| Windows doesn't see the board | Another cable that carries data, then a USB port directly on the PC |
| Screen is completely dark | The VCC, GND and BLK wires |
| Screen is lit but blank | The SCL, SDA, RES, DC and CS wires |
| Colours are inverted | Change `tft.invertDisplay(false)` to `true` in `src/main.cpp`. Panels differ. |
| "Waiting for PC..." stays on | Start `send-stats.ps1` |
| CPU temperature is `--` | Check that LibreHardwareMonitor is running as administrator, with its web server on |

## Files

| Path | Contents |
|---|---|
| [src/main.cpp](src/main.cpp) | ESP32 firmware |
| [platformio.ini](platformio.ini) | Build settings and library versions |
| [send-stats.ps1](send-stats.ps1) | Windows script that reads the stats and sends them |
| [case](case) | 3D models of the case |
| [images](images) | Pictures used in this README |
