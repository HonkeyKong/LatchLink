# LatchLink

USB input adapter for NES and SNES, built on an RP2040.

**Status:** USB mice, trackballs and gamepads work on NES and SNES hardware, on both Pico and Pico W. The NES Arkanoid "Vaus" paddle output is experimental: it passes host-side tests but has not been tried on a console. The configuration page works over Wi-Fi on a Pico W and over USB on a plain Pico. See [docs/WIRING.md](docs/WIRING.md) for the hookup before connecting it to a console.

## Wiring

For a first build, use an SNES extension cable, then make an SNES to NES adapter from its leftover socket end and an NES extension cable. The two controller ports use the same signals, so the same LatchLink then works on both consoles. [docs/WIRING.md](docs/WIRING.md) has the wiring diagrams.

## Building

The Pico SDK lives in `.deps/`, or set `PICO_SDK_PATH` to use your own. Needs `arm-none-eabi-gcc`, CMake and Ninja.

```bash
git clone -b 2.2.0 --depth 1 https://github.com/raspberrypi/pico-sdk.git .deps/pico-sdk
```

```bash
git -C .deps/pico-sdk submodule update --init --depth 1 lib/tinyusb lib/lwip
```

```bash
cmake -S . -B build -G Ninja && cmake --build build
```

The result is `build/latchlink.uf2`.

For a Pico W, also fetch the Wi-Fi driver, then build with the board set:

```bash
git -C .deps/pico-sdk submodule update --init --depth 1 lib/cyw43-driver
```

```bash
cmake -S . -B build-pico_w -G Ninja -DPICO_BOARD=pico_w && cmake --build build-pico_w
```

| CMake option | Default | Purpose |
|---|---|---|
| `LATCHLINK_OUTPUT` | `snes_mouse` | What a mouse acts as: `snes_mouse` or `vaus` (experimental) |
| `LATCHLINK_PAD_OUTPUT` | `nes_pad` | What a gamepad acts as: `nes_pad` or `snes_pad` |
| `LATCHLINK_SCALE_Q8` | 64 | Motion scale, 256 = 1:1. See [Motion scale](#motion-scale) |
| `LATCHLINK_MAX_PENDING` | 127 | Backlog limit per axis, in counts |
| `LATCHLINK_LOG_REPORTS` | OFF | Print every raw HID report to the UART |
| `LATCHLINK_WIFI` | ON | Pico W only: Wi-Fi and the configuration page |
| `LATCHLINK_AP_PASSWORD` | `latchlink` | Pico W only: setup network password, 8 to 63 characters |
| `LATCHLINK_USB_NETWORK` | ON | Without Wi-Fi: the configuration page over USB. When off, `lib/lwip` isn't needed |

With the configuration page, the outputs, scale and backlog options are only the defaults until settings are saved.

## Mouse or gamepad

LatchLink chooses what to act as from the USB device that is plugged in. A mouse or trackball uses the mouse output, SNES mouse or Vaus paddle; a gamepad uses the gamepad output, NES or SNES controller. Both are set on the configuration page. It can't tell which console it is connected to, so choose the matching controller there.

- Changing devices switches the output at the console's next read. A game may not expect that while it is running.
- With both attached through a hub, the last one to have a button pressed is used.
- With neither, LatchLink keeps acting as the last one used, or as the mouse after power-on.

## Gamepads

Two kinds are supported:

- HID gamepads and joysticks, including most older PC gamepads, SNES-style USB pads, and modern ones in DirectInput mode.
- Wired Xbox 360 controllers and gamepads in XInput mode that imitate them.

Xbox One and Series controllers and the Xbox 360 wireless receiver use other protocols and don't work. If a gamepad has several modes and one doesn't work, try another.

The D-pad and the left stick both give directions. The stick counts from half of its travel, and opposite directions cancel out.

USB gamepads don't agree on how to number their buttons. If the buttons are mixed up, choose another **Button layout** on the configuration page, or enter the numbers yourself:

- On a Pico W, the page shows the numbers of the buttons being held.
- Otherwise, find the numbers on a computer: Windows shows them in `joy.cpl`. Linux's `jstest` counts from 0, so add 1.

XInput gamepads always number their buttons as in the PlayStation-style layout, by position: X is 1, A is 2, B is 3 and Y is 4. A different saved layout applies to them too, so switch it back if you change from a DirectInput pad that needed one.

The 8BitDo Pro 2 in DirectInput mode needs the "8BitDo and Android style" layout. With the default one, its Start button does nothing.

As an NES controller, the buttons mapped to A and B are used, and X, Y, L and R do nothing.

## Motion scale

The default is 0.25. Adjust it up or down until it feels right: set **Motion scale** on the configuration page, or build with another `LATCHLINK_SCALE_Q8`, which is 64 for 0.25. The original SNES mouse is 50 counts per inch and games expect about that, so the higher the resolution of your mouse or trackball, the lower the scale it needs. A scale of 1 passes counts through unchanged.

## Vaus paddle (experimental)

For NES Arkanoid. Not yet tested on a console. Plug LatchLink into port 2 and a standard controller into port 1. Select it with **Act as** on the configuration page, which switches at once, or build with `-DLATCHLINK_OUTPUT=vaus`. It needs D3 and D4 wired, which the SNES mouse doesn't use; see [docs/WIRING.md](docs/WIRING.md#vaus-paddle-experimental).

- Horizontal motion moves the paddle and either button fires. For vertical motion, swap X and Y.
- Full travel is 288 counts after scaling, so the scale decides how far you move the mouse to cross the screen.
- The paddle stops at the edges of Arkanoid's playfield (`$62` to `$F2`). Motion past an edge is dropped.
- The backlog limit caps paddle speed: the default of 127 crosses the playfield in three frames.

The Famicom paddle and Arkanoid II use other data lines and aren't supported.

## Example: Marble Madness

[examples/marble-madness](examples/marble-madness/readme.md) patches NES Marble Madness so a trackball rolls the marble. It has been tested on hardware and in emulation.

## Configuration over Wi-Fi

On a Pico W without saved settings:

1. Join the Wi-Fi network `LatchLink-XXXX`, password `latchlink`. It has no internet access.
2. Open `http://192.168.4.1`. Mouse and gamepad settings take effect as soon as they are saved.
3. To put LatchLink on your own network, enter its name and password. LatchLink restarts and is then at `http://latchlink.local`, or at the address in the UART log.

If LatchLink can't join the saved network within 30 seconds of power-on, the setup network comes back until the next restart. After it has connected once, it keeps trying to reconnect instead. WPA2 and open networks are supported.

Anyone on the same network can open the page and change settings, and it uses plain HTTP. The saved Wi-Fi password is stored unencrypted in flash, and the page never shows it.

Settings are kept in the last two flash sectors. Copying a new UF2 leaves them in place.

## Configuration over USB

For a plain Pico, or any build without Wi-Fi. The board has one USB port, so it can serve the page or use a mouse or gamepad, not both at once.

1. Disconnect the external 5 V supply. It must never be connected together with a computer, see [docs/WIRING.md](docs/WIRING.md#power).
2. Connect the Pico to the computer with a USB cable, without holding BOOTSEL. It appears as a network adapter.
3. Open `http://192.168.7.1`, or `http://latchlink.local`. Settings are kept in flash as soon as they are saved.
4. Unplug it, then reconnect the mouse and the external supply.

At power-on LatchLink waits up to two seconds for a computer, and uses the port for a mouse if there is none. So a mouse takes that much longer to start working. The choice stands until the next power-on. If the computer was too slow, for example because it was still starting, plug LatchLink in again.

The adapter uses the standard CDC NCM class, which Linux, macOS and Windows 11 support. Windows 10 is meant to pick its own driver too. It doesn't offer the computer a route or a name server, so the computer's internet connection isn't affected.

The USB ID, `1209:0001`, is [reserved for private testing](https://pid.codes/1209/0001/). Firmware given to others needs its own ID, set in `src/firmware/usb_descriptors.c`.

## Tests

These need only a host compiler.

```bash
cmake -S tests -B build-tests -G Ninja && cmake --build build-tests && ctest --test-dir build-tests --output-on-failure
```

## Layout

| Path | Contents |
|---|---|
| `src/core/` | Platform-independent logic, shared by firmware and tests |
| `src/firmware/` | Pico SDK and TinyUSB glue, core 1 serializer |
| `web/` | Configuration page, built into the firmware |
| `tools/` | Build-time check that core 1 never touches flash |
| `tests/` | Host-side tests |
| `docs/` | Wiring guide and diagrams |
| `examples/` | Games patched to use LatchLink |

## Behaviour

The report format, the 1s after bit 32, the repeated sign at zero motion, the three-state sensitivity cycle and the sensitivity curve follow the [NESdev](https://www.nesdev.org/wiki/Super_NES_Mouse) and [SNESdev](https://snes.nesdev.org/wiki/Mouse) wikis.

The NES and SNES controller formats follow the [NESdev](https://www.nesdev.org/wiki/Standard_controller) and [SNESdev](https://snes.nesdev.org/wiki/Standard_controller) wikis.

The Vaus data format follows [NESdev](https://www.nesdev.org/wiki/Arkanoid_controller), and its range a [NESdev analysis of the game's code](https://www.nesdev.org/wiki/Talk:Arkanoid_controller). One deliberate difference: the real paddle takes up to about 7 ms to measure its knob, so games read the previous result. LatchLink returns the current position. Software that watches the conversion in progress, such as some test ROMs, will see the difference.

These policies are LatchLink's own choices and need gameplay testing:

| Policy | Default | Where to change it |
|---|---|---|
| Backlog | Motion past one full report (127 counts) is discarded, so the marble stops when the ball stops | `LATCHLINK_MAX_PENDING` |
| Interrupted read | Axes and short presses not fully clocked out return to the accumulators. The real mouse loses them at latch | `restore_unread_motion` |
| Sensitivity curve | Applied like the original mouse. Settings 1 and 2 cap at 21 and 28, which may hurt proportional control | `apply_sensitivity_curve` |
| Short clicks | A press that starts and ends between reads is still reported once | `input_state.c` |
| Paddle latch during a USB report | Repeats the previous position for one read instead of risking a late first bit | `vaus_latch_rise` |
| Multiple mice or gamepads | The first of each kind mounted owns its input until removed | `usb_mouse_input.c`, `usb_gamepad_input.c` |
| Mouse and gamepad together | The last one to have a button pressed | `output_select.c` |
| Stick as D-pad | Pressed at 50% of travel, released below 37.5% | `usb_gamepad_input.c` |
| Short gamepad presses | Missed if they fall between two reads, like on a real controller | `pad_port.h` |

## Diagnostics

Native USB is the host port, so logs go to UART0 at 115200 baud: GP0 is TX and GP1 is RX. The first line gives the firmware version, which the configuration page also shows; include it when reporting a problem. SWD remains available. Each HID interface logs its VID, PID, protocol and full report descriptor when mounted, which is how to capture the PS/2 converter's descriptors.

## License

LatchLink is under the [MIT license](LICENSE).

The firmware also contains third-party code. When you distribute a `.uf2` or a programmed board, include `LICENSE` and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). The Pico W Wi-Fi driver may only be used on Raspberry Pi chips. LatchLink contains none of the GPL-tagged code its development started from.
