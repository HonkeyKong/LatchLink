# Marble Madness with a trackball

A patch for the NES version of Marble Madness that reads LatchLink, or any SNES mouse, on controller port 2. Ball motion pushes the marble in proportion to how far you roll. The game's own slopes, friction, collisions and speed limit are unchanged.

**Status:** tested on hardware and in emulation.

## Controls

| Input | Effect |
|---|---|
| Roll | Pushes the marble the same way on screen; on the name screen, moves from letter to letter |
| Roll fast | Also holds A, the game's speed boost |
| Left button | A |
| Right button | Start |

In a one-player game the ball moves the blue marble. In a two-player game it moves player 2's marble, and player 1 uses a controller in port 1. The d-pad works whenever the ball is still. You need a controller to choose two players on the title screen. The 45/90 degree choice affects only the d-pad.

Without a mouse in port 2, the game plays like the original.

## Building

Apply `Marble Madness Trackball.ips` to the ROM below with any IPS patcher. Or copy the ROM to `unmodified/Marble Madness (USA).nes` and build both the ROM and the patch with [Ophis](https://michaelcmartin.github.io/Ophis/):

```bash
python3 build.py
```

Original: `Marble Madness (USA).nes`, 131,088 bytes with iNES header, SHA-1 `db009866ecf20cfdce93dca861f5be1f9dfaaf2b`.

## Playing

- **LatchLink:** use the SNES mouse output, in port 2. Tune the feel with **Motion scale** on the configuration page or `LATCHLINK_SCALE_Q8`. The default is 0.25 (64). The patch assumes about 50 counts per inch.
- **Mesen:** in the NES input settings, set port 2 to SNES Mouse.

## Tuning

In `marble_trackball.oph`:

- `PUSH_MAX` (31) limits how many counts per frame and axis add speed. Keep it at 31 or below.
- `BOOST_MIN` (8) is how many counts per frame hold A. It must be a power of 2.
- `push_size` sets the push per count to 4. The d-pad pushes 9 per frame, friction takes about 2, and the normal top speed is 256.

## How it works

| Where | What |
|---|---|
| Bank 0 `$FB7C` | The controller read now calls bank 3. On the name screen it turns motion into directions |
| Bank 3 `$FF17` | Reads both ports, then the remaining 24 bits of the mouse report |
| Bank 1 `$CB5F`, `$FF00` | Turns motion 45 degrees into a push along each of the game's axes. Without motion, decodes the d-pad as before |
| Bank 0 `$C188` to `$C1DD` | Uses a separate push for each axis. The black marble still uses one for both |

The ROM stays at 128 KB with the same mapper.

## Checked in emulation

- The new d-pad decoder gives the same result as the original for every input.
- With a d-pad and no mouse, original and patched ROMs were compared in Mesen on all six levels, one player: the marble's position and speed matched on every frame, and RAM (sampled every fifth frame, without the stack) matched except for the patch's own variables. On the first level this was also done with two players.
- With a simulated ball, all six levels ran without a late or cut-off frame. The patch takes about 500 cycles per frame; the least left over was 2,800.
- Mesen's own SNES mouse is recognized.

Not checked in emulation: the feel with a real ball, console timing, a complete playthrough, and the Hyperkin mouse, which reports motion differently.
