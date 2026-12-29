# Wiring

Prototype hookup for an NES or SNES controller port, using the pins in `src/firmware/board_pins.h`. The latch, clock and D0 wiring works on hardware; D3 and D4, which only the experimental Vaus paddle uses, are untested. Connector pinouts are from the NESdev wiki ([NES](https://www.nesdev.org/wiki/Controller_port_pinout), [SNES](https://snes.nesdev.org/wiki/Controller_connector)). Pico pin numbers apply to both Pico and Pico W.

## Pico connections

![Pico, level shifter and SNES plug wiring](images/wiring-pico.svg)

The diagram shows the recommended [SNES cable](#console-cable) and leaves out the UART and the Vaus paddle's lines.

| Pico pin | GPIO | Connects to | Via |
|---|---|---|---|
| 7 | GP5 | Console latch (OUT0) | Level shifter |
| 17 | GP13 | Console CLK | Level shifter |
| 11 | GP8 | Console D0 (SNES mouse, NES and SNES controller) | Level shifter |
| 15 | GP11 | Console D3 (Vaus fire) | Level shifter |
| 16 | GP12 | Console D4 (Vaus knob) | Level shifter |
| 36 | 3V3(OUT) | Shifter LV supply | |
| 40 | VBUS | Regulated 5 V bench supply | |
| 3, 8, 13, 18 or 38 | GND | Console GND, shifter GND, supply GND, UART GND | |
| 1 | GP0 (TX) | USB-serial adapter RX, 3.3 V | |
| 2 | GP1 (RX) | USB-serial adapter TX | |
| USB port | | OTG adapter, then the mouse, trackball or gamepad | |

GP9 and GP10 (pins 12 and 14) are unused. GP11 and GP12 are outputs in every mode, so don't connect anything else to them.

## Level shifter

A four-channel BSS138 board, as on upstream's reference PCB. Each channel is an HV/LV pair with the same number: the console wire goes to HVn, the Pico pin to LVn.

| Signal | Console side | Pico side |
|---|---|---|
| Supply | HV ← console +5 V | LV ← Pico 3V3 (pin 36) |
| Ground | GND ← console GND | GND ← Pico GND |
| Latch (OUT0) | HV1 | LV1 → GP5 (pin 7) |
| Clock (CLK) | HV2 | LV2 → GP13 (pin 17) |
| Data (D0) | HV3 | LV3 ← GP8 (pin 11) |
| Spare | HV4 | LV4 |

Any channel works for any signal, as long as both ends use the same number. Channels conduct in either direction.

The board's 10 k pull-ups on the HV side matter on PAL consoles, whose ports have diodes that require the controller to pull OUT and CLK high.

### Vaus paddle (experimental)

The paddle doesn't use D0, so four channels are enough for it alone. Supporting both modes takes five: add a second board, or move the D0 channel over when switching.

| Signal | Console side | Pico side |
|---|---|---|
| Fire (D3) | Any free HV | Matching LV ← GP11 (pin 15) |
| Knob (D4) | Any free HV | Matching LV ← GP12 (pin 16) |

Only NES port 2 is suitable: Arkanoid reads the paddle there, and `CONSOLE_CLOCK_GPIO` must be port 2's clock.

Buffer alternative: a 74LVC125 at 3.3 V for latch and CLK (5 V-tolerant inputs), and a 74HCT125 at 5 V for D0, D3 and D4.

Don't copy upstream's latch wiring, which goes directly to GP5. RP2040 GPIOs aren't 5 V tolerant.

## Power

- **Bench:** feed VBUS from a separate regulated 5 V supply. Console +5 V goes only to the shifter's HV pin. Never connect the two 5 V rails together.
- **Flashing:** disconnect the external 5 V, hold BOOTSEL, plug the Pico into the PC and copy `latchlink.uf2`.
- **Configuring over USB (no Wi-Fi):** disconnect the external 5 V, then plug the Pico into the PC without BOOTSEL. The PC powers it.
- **Permanent:** a dedicated USB-C port takes 5 V from an external supply. LatchLink is not meant to run from the console's 5 V, which still goes only to the shifter's HV pin.

## Console cable

LatchLink plugs into one controller port. Every port has its own clock and data lines, so the cable decides which port it is; the Pico side is wired the same way for all of them.

| Port | Use it for |
|---|---|
| NES port 1 | A gamepad as player 1 |
| NES port 2 | A mouse or trackball in games patched for the SNES mouse, the Vaus paddle, or a gamepad as player 2 |
| SNES port 1 or 2 | A gamepad, or a mouse in the port the game expects it in |

Set **Act as** on the configuration page to the matching controller. LatchLink can't tell which console it is connected to.

### Recommended: SNES cable plus an adapter for the NES

The NES and SNES controller ports use the same power, latch, clock and D0 signals; only the connectors differ. So one LatchLink can serve both consoles:

1. Cut an SNES extension cable. Wire its console-side plug to LatchLink as shown [below](#snes), and keep the other half, with the socket a controller plugs into.
2. Cut an NES extension cable and splice its console-side plug to that SNES socket. This is the adapter.
3. On an SNES, plug LatchLink straight in. On an NES, put the adapter in between.

![SNES to NES adapter wiring](images/snes-to-nes-adapter.svg)

| Signal | SNES socket | NES plug |
|---|---|---|
| +5 V | Pin 1, white | White |
| CLK | Pin 2, **yellow** | **Red** |
| OUT (latch) | Pin 3, orange | Orange |
| D0 | Pin 4, **red** | **Yellow** |
| GND | Pin 7, brown | Brown |

- **Find each contact from the connector's keyed shape.** It works from either side of the connector, even though one side is the mirror image of the other. On the SNES, count from the flat end. On the NES, start at the cut corner: the column of four is GND, CLK, OUT and D0, and the column of three is +5 V, D3 and D4.
- **Join the wires by signal, not by color.** Yellow and red mean opposite things on the two consoles. Before plugging the adapter in, check all five connections from end to end with a meter, and that none of them touch.
- With a gamepad, change **Act as** between NES and SNES controller when you change consoles. A mouse uses the SNES mouse output on both.
- The adapter doesn't carry D3 and D4, so the Vaus paddle needs LatchLink wired directly to an NES cable that has them.

### NES

To use LatchLink only on the NES, or for the Vaus paddle, cut an NES extension cord and use the console-side plug.

| Signal | Official NES color |
|---|---|
| +5 V | White |
| OUT (latch) | Orange |
| D0 | Yellow |
| CLK | Red |
| GND | Brown |

Standard controllers don't use D3 and D4, so an extension cord may lack those wires or even the contacts, and there is no standard color for them. Check continuity to all seven contacts before cutting one for paddle use.

### SNES

Cut an SNES extension cord and use the console-side plug.

| Pin | Signal | Official SNES color |
|---|---|---|
| 1 | +5 V | White |
| 2 | CLK | Yellow |
| 3 | OUT (latch) | Orange |
| 4 | D0 | Red |
| 5 | D1, not used | |
| 6 | IO, not used | |
| 7 | GND | Brown |

**Yellow and red are swapped compared to the NES:** on the SNES, yellow is the clock and red is D0.

Third-party cables of either kind often use other colors. Before connecting anything, check each wire with a meter, +5 V and GND first.

## Bring-up order

1. **Pico with UART only.** Plug in the converter and check the log for a mouse interface and its descriptors. Build with `-DLATCHLINK_LOG_REPORTS=ON` to see raw motion.
2. **Console connected, logic analyzer on the 5 V side.** Confirm that a logical 1 pulls D0 low, then check first-bit timing and all 32 bits.
3. **Run a mouse hack,** then tune the motion scale from its default of 0.25.
4. **For the paddle,** check that D3 goes low while a button is held and that D4 is stable before the first read after latch, then run Arkanoid.
