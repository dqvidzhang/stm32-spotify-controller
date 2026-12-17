# STM32 Spotify Joystick Controller

A physical Spotify controller built with a NUCLEO-F446RE, a two-axis joystick,
and a 16x2 HD44780-compatible LCD. The joystick controls playback and Windows
volume, while the LCD shows the current song title and artist.

The STM32 does not connect directly to Spotify. It exchanges commands and track
information with a Windows Python helper through the Nucleo's ST-LINK virtual
COM port.

```mermaid
flowchart TD
    J[Joystick] -->|ADC and button| M[STM32F446RE]
    M -->|Media commands| P[Windows Python helper]
    P -->|Windows media keys| S[Spotify]
    P -->|Title and artist| M
    M -->|4-bit parallel data| L[16x2 LCD]
```

## STAR project summary

### Situation

Controlling Spotify from a keyboard or mouse is inconvenient while working on
hardware, studying, or listening from across a desk. A small embedded control
surface provides tactile media controls and a dedicated display for the current
track.

### Task

Build a system that:

- Controls play/pause, next, previous, volume up, and volume down.
- Displays the current song and artist on a 16x2 LCD.
- Uses a NUCLEO-F446RE and a low-cost analog joystick.
- Communicates with Spotify running on a Windows PC through one USB cable.
- Safely interfaces 3.3 V STM32 inputs with a 5 V LCD module.

### Action

- Configured the LCD in 4-bit mode using six GPIO outputs.
- Read the joystick's X and Y axes through ADC1 channels 12 and 13.
- Read the joystick switch as an active-low GPIO input with an internal pull-up.
- Sent media commands to Windows over USART2 through the ST-LINK virtual COM
  port.
- Used a Python helper to translate serial messages into Windows media keys.
- Read Windows media-session metadata and sent the title and artist back to the
  STM32.
- Implemented interrupt-driven UART reception so track messages are not lost
  while the LCD is being updated.
- Added button debouncing, directional thresholds, volume repeat timing, and
  scrolling for long LCD text.

### Result

The completed controller provides responsive physical Spotify controls and
automatically displays the active song and artist. It uses the Nucleo's existing
USB connection for programming, serial communication, and power, so no external
battery is required during normal desktop use.

## Features

- Play/pause with the joystick pushbutton.
- Previous and next track controls.
- Windows master-volume control.
- Current title and artist on a two-line LCD.
- Automatic scrolling for text longer than 16 characters.
- Button debouncing and controlled volume repeat.
- Bidirectional serial communication at 115200 baud.
- Interrupt-driven reception of track metadata.

## Hardware

- ST NUCLEO-F446RE
- HD44780-compatible 16x2 parallel LCD
- Analog joystick module with pushbutton
- 10 kΩ potentiometer for LCD contrast
- Approximately 220 Ω resistor for the LCD backlight, unless the LCD module
  already includes a suitable resistor
- Breadboard and jumper wires
- USB data cable

## Wiring

Disconnect USB power before changing any wiring. Use one breadboard ground rail
for the Nucleo, LCD, potentiometer, and joystick.

### LCD

| LCD pin | Signal | NUCLEO-F446RE connection |
|---:|---|---|
| 1 | `VSS` | `GND` |
| 2 | `VDD` | `5V` |
| 3 | `VO` | Center pin of the 10 kΩ contrast potentiometer |
| 4 | `RS` | `PA0` / Arduino `A0` |
| 5 | `R/W` | `GND` |
| 6 | `E` | `PC0` / Arduino `A5` |
| 7 | `D0` | Not connected |
| 8 | `D1` | Not connected |
| 9 | `D2` | Not connected |
| 10 | `D3` | Not connected |
| 11 | `D4` | `PA1` / Arduino `A1` |
| 12 | `D5` | `PA4` / Arduino `A2` |
| 13 | `D6` | `PB0` / Arduino `A3` |
| 14 | `D7` | `PC1` / Arduino `A4` |
| 15 | `A` / LED+ | `5V` through approximately 220 Ω |
| 16 | `K` / LED- | `GND` |

Connect one outside potentiometer pin to `5V`, the other outside pin to `GND`,
and the center pin to LCD pin 3 (`VO`).

> Confirm the LCD header's pin-1 marking before applying power. Some modules
> place the header differently.

### Joystick

| Joystick pin | NUCLEO-F446RE connection |
|---|---|
| `VCC` or `+5V` | `3V3` — do not use 5 V |
| `GND` | Common `GND` rail |
| `VRx` | `PC2` / CN7 pin 35 |
| `VRy` | `PC3` / CN7 pin 37 |
| `SW` | `PC4` / CN10 pin 34 |

Powering the joystick from 3.3 V keeps both analog outputs within the STM32
ADC's safe input range.

### Nucleo jumpers

- Both `CN2` jumpers must be installed to connect the onboard ST-LINK to the
  STM32.
- `JP5` must select `U5V` when the board is powered through USB.
- The `JP6 IDD` jumper must be installed.
- The red `LD3` power LED should be illuminated.

## Firmware configuration

The supplied `STM32-Spotify-Controller.ioc` configures:

| Peripheral | Configuration |
|---|---|
| ADC1 | `PC2 = ADC1_IN12`, `PC3 = ADC1_IN13` |
| USART2 | Asynchronous, 115200 baud, 8 data bits, no parity, 1 stop bit |
| Joystick switch | `PC4`, GPIO input, pull-up, label `JOY_SW` |
| LCD | `PA0`, `PA1`, `PA4`, `PB0`, `PC0`, and `PC1` as GPIO outputs |
| Debug | Serial Wire Debug on `PA13` and `PA14` |

The Nucleo normally routes USART2 on `PA2` and `PA3` to the ST-LINK virtual COM
port. No separate USB-to-serial adapter is required.

## Software requirements

### Embedded development

- STM32CubeMX
- Visual Studio Code
- STM32CubeIDE for Visual Studio Code extension pack
- GNU Tools for STM32
- CMake and Ninja
- ST-LINK USB driver

Install GNU Tools for STM32 through the STM32Cube Bundles Manager if
`arm-none-eabi-gcc` is unavailable during configuration.

### Windows helper

- Windows 10 or Windows 11
- Python 3
- Spotify desktop application

Install the Python dependencies from PowerShell or Git Bash:

```bash
py -m pip install pyserial winrt-Windows.Foundation winrt-Windows.Foundation.Collections winrt-Windows.Media.Control
```

## Project files

```text
STM32-Projects/
├── README.md
├── spotify_controller.py
└── STM32-Spotify-Controller/
    ├── Core/
    │   ├── Inc/
    │   │   └── main.h
    │   └── Src/
    │       └── main.c
    ├── cmake/
    ├── STM32-Spotify-Controller.ioc
    ├── CMakeLists.txt
    └── CMakePresets.json
```

The Windows helper, `spotify_controller.py`, is included in the repository root
next to `README.md`. Run it from that directory after flashing the STM32.

## Build and flash

1. Open the exact project folder in VS Code:

   ```text
   E:\Github\STM32-Projects\STM32-Spotify-Controller
   ```

2. Open `STM32-Spotify-Controller.ioc` in STM32CubeMX and verify the configured pins.
3. In Project Manager, select `CMake` as the toolchain/IDE.
4. Select **Generate Code**.
5. In VS Code, use **Set Up STM32Cube project(s)** if the project has not yet
   been discovered. Select the NUCLEO-F446RE and GNU Tools for STM32.
6. Press `Ctrl+Shift+P` and run:

   ```text
   CMake: Delete Cache and Reconfigure
   ```

7. Build the `Debug` preset.
8. Connect the Nucleo using its ST-LINK USB connector.
9. Press `F5` and select:

   ```text
   STM32Cube: STM32 Launch STLink GDB Server
   ```

10. The debugger normally pauses at the start of `main()`. Press `F5` again to
    continue running.

The LCD should initially show:

```text
Waiting for PC
Start controller
```

## Run the Spotify helper

1. Open Spotify and start playing a song.
2. Open a separate PowerShell or Git Bash terminal.
3. Change to the directory containing `spotify_controller.py`.
4. Run:

   ```bash
   py spotify_controller.py
   ```

The helper automatically uses the ST-LINK virtual COM port when exactly one
matching device is found. If multiple ports are present, it prints the available
ports. Specify the correct one explicitly:

```bash
py spotify_controller.py COM5
```

Successful operation looks similar to:

```text
Listening to COM5 at 115200 baud. Press Ctrl+C to stop.
LCD: Song Title - Artist
NEXT
VOLUME_UP
```

Press `Ctrl+C` to stop the Windows helper.

## Controls

| Joystick action | Function |
|---|---|
| Press | Play/pause |
| Left | Previous track |
| Right | Next track |
| Up | Windows volume up |
| Down | Windows volume down |

If an axis is physically reversed, swap the corresponding command mapping in
`Joystick_Update()` or swap the intended direction in software.

## Serial protocol

The STM32 sends newline-terminated commands to Windows:

```text
PLAY_PAUSE
NEXT
PREVIOUS
VOLUME_UP
VOLUME_DOWN
```

The Python helper sends track information back using:

```text
TRACK|song title|artist name
```

USART2 reception is interrupt-driven so incoming track text is collected while
the main loop is writing characters to the relatively slow LCD.

## Normal operating procedure

1. Verify all wiring with USB disconnected.
2. Connect the Nucleo to the PC by USB.
3. Start or reset the STM32 firmware.
4. Confirm that the LCD displays `Waiting for PC`.
5. Open Spotify and begin playback.
6. Start `spotify_controller.py`.
7. Use the joystick to control playback and volume.
8. Stop the Python helper with `Ctrl+C` before closing the terminal.

The firmware remains stored in STM32 flash after programming. A debugger does
not need to remain attached for normal use; the USB connection is still needed
for power and virtual-COM communication with the Python helper.

## Troubleshooting

### LCD backlight is on but no text appears

- Slowly adjust the contrast potentiometer.
- Confirm LCD pin 3 is connected to the potentiometer's center pin.
- Confirm `R/W` is connected to ground.
- Confirm the display is not paused at the debugger's `main()` breakpoint.

### LCD shows a row of solid blocks

The LCD has power but is not being initialized. Check `RS`, `E`, `D4` through
`D7`, and press Continue in the debugger.

### LCD remains on `Waiting for PC`

- Confirm `spotify_controller.py` prints `LCD: title - artist`.
- Confirm the script opened the ST-LINK COM port at 115200 baud.
- Use the current interrupt-driven `main.c`; the earlier polling receiver could
  lose track messages during LCD updates.

### Joystick works but the song does not update

This means STM32-to-PC communication works but PC-to-STM32 reception is failing.
Rebuild and flash the interrupt-driven firmware and restart the Python helper.

### `arm-none-eabi-gcc` is missing

Open STM32Cube Bundles Manager, install **GNU Tools for STM32**, set up the
STM32Cube project, and delete/reconfigure the CMake cache.

### `Failed to read coreId`

- Disconnect all breadboard wiring and test the bare board.
- Confirm both `CN2` jumpers, `JP5 = U5V`, and the `JP6 IDD` jumper.
- Confirm red `LD3` is on.
- Update the onboard ST-LINK firmware.
- Reconnect components one at a time with USB power disconnected.

### `Exec format error` when opening `STM32-Spotify-Controller.elf`

The ELF is an ARM executable for the STM32, not a Windows application. Flash it
through ST-LINK using VS Code or STM32CubeIDE; do not execute it in Git Bash.

### Serial port cannot be opened

- Close any other terminal or application using the same COM port.
- Unplug and reconnect the board.
- Check Windows Device Manager under **Ports (COM & LPT)**.
- Run the helper with the explicit port name.

## Electrical notes

- Never apply more than 3.3 V to an STM32 GPIO or ADC input.
- Power the joystick from 3.3 V even if its module is marked `+5V`.
- Power the LCD logic from the voltage specified by its datasheet; this project
  uses the 5 V module shown during development.
- Use a backlight current-limiting resistor unless the LCD module includes one.
- Do not move breadboard wires while the board is powered.
- Avoid powering the Nucleo from USB and an external battery simultaneously
  unless the power-selection jumpers are configured for that arrangement.

## Limitations

- Volume control changes the Windows master volume, not Spotify's internal
  volume slider.
- Media controls target the active Windows media session; Spotify should be
  running and playing or selected as the active session.
- The standard HD44780 character set cannot display every Unicode character.
  The helper converts metadata to LCD-safe ASCII.
- This implementation is intended for Windows because it uses Windows media
  sessions and media-key events.

## Future improvements

- Add configurable joystick calibration and dead zones.
- Show play/pause state or volume percentage on the LCD.
- Add automatic reconnect when the COM port is temporarily removed.
- Store user settings in STM32 flash.
- Add an enclosure and labeled controls.
- Port the Windows helper to Linux or macOS media APIs.

## License

Add the repository license of your choice. MIT is a common option for small
open-source hardware and software projects.
