# GPIO Bento 85 · Pinzilla · 85 pads, two DMA experiments

**Only use an isolated dsPIC33AK512MPS512 TQFP128 with logic probes.**
Start with sense85. Keep the power stage, motors and external drivers disconnected.
Neither image implements a safety interlock. Use external isolation and reset.
All ports A–H, SPI1, INT1/2, the DMA controller and the CN status reads belong to
this fixture. Do not mix with the other [Pinzilla protocols](LAB.md#pinzilla--dspic33ak512mps512-tqfp128-only).

## Build without programming

Linux, Python 3.10+, GCC with UBSan, XC-DSC 4.00 in `$XC` (bin directory),
dsPIC33AK-MP_DFP 1.6.273 in `$DFP` (directory containing xc16 and edc).

```sh
python3 -B duplex_test.py
LOGIC_FIXTURE=1 sh duplex_build.sh /tmp/pin85
(cd /tmp/pin85 && sha256sum -c images.sha256)
python3 -B duplex.py 0 0 1 1 1 1
```

The last command prints one frame as hex, requesting D0 high from reset.
It does no I/O. The [host driver](duplex.py) takes two blocking callbacks.
`Fixture(transfer).read()` reads an 85-bit integer. For duplex85 only,
`f = Fixture(transfer, step)` then `f.write(1, 1, 1)` requests D0 high,
`f.write(1, 0, 0)` releases D0. Construct once just after reset. Keep a single
owner of the bus. The other 84 lines retain their state. Arguments are
mask, output enables and latch data, with D0 in the least significant bit.
Write returns the subsequent pad levels. Compare them against the fixture,
especially on high-impedance inputs.

| Image | Startup lab_status | RF7 | Steady-state goal |
|---|---|---|---|
| sense85 | 0x600D5055 | Pull low. Writes disabled at build time | SPI readback, all 85 lanes inputs |
| duplex85 | 0x600D4055 | Pull low. Pulse only after validation | Readback, data and direction via DMA |
| Setup failed | 0xE0850001 | Keep low | Stop and reset |

## Probe in this order

1. Check the generated duplex85.csv against the board. Keep debug, oscillator
   and test pins clear. Pull CS high and SCK and STEP low before reset.
   RF0/48 MOSI, RF1/49 SCK, RF2/50 CS, RF3/63 MISO, RF7/53 STEP.
   MISO is an output even on sense85. Use a dedicated bus.
2. On sense85, inspect lab_status, verify 85 high-impedance lanes, then use
   known weak pulls. `transfer` must exchange 256 bytes in mode 0, MSB first,
   one selection covering 64 **32-bit** words. Start at 100 kHz, allow
   100 µs before SCK, between words and before CS rises, then 1 ms before
   another operation. These are trial delays, with no timing guarantee.
   Check tags, the one-frame delay and alternating patterns across wraps.
   Watch for SPI overflow, underrun, DMA overrun or address errors.
3. Switch to duplex85 with sources disconnected. Verify no changes without
   STEP. At CS high, SCK low, `step` emits one RF7 pulse, starting with
   100 µs high and 100 µs low. First run a no-change request. Examine
   DMA7DST, DMA7CLR and DMA7SET on each high plateau and LAT/TRIS after
   each falling edge. Confirm the next pulse after 24 restarts at TRISA.
   Repeat with one weakly loaded output at a time. Check release before
   drive and the next two frames of readback. Measure timing before speeding up.
4. On any mismatch, partial word, extra edge, transfer fault, uncertain pulse
   count or timeout, isolate, stop clocks, record signals and reset both ends.
   Never try to repair alignment by sending extra pulses. The driver locks
   after a detected error. The device itself cannot validate length, undo
   partial writes or time out. A missing host leaves the last state driven.

## Wire contract

All offsets are zero-based big-endian words. One word takes 32 clocks.

| Index | MOSI | MISO |
|---|---|---|
| 0 | Release direction A | Previous tag, initially 0x50494E31 |
| 1–7 | Release direction B–H | Start of previous sample |
| 8–15 | LAT A–H | Previous sample continued |
| 16–23 | Final TRIS A–H | Previous sample continued |
| 24 | Next nonzero tag, change every frame | Previous sample continued |
| 25–38 | Zero | End of previous sample |
| 39 | Zero | 0x454E4431 |
| 40–63 | Zero | Current MOSI words 0–23 echoed from RAM |

For bank i = 0…7, MISO words 1+5i, 2+5i, 3+5i are PORT, LAT, TRIS.
Ignore intervening CN status and flags. First sample invalid. The read
sweeps A through H sequentially at frame end **before** any STEP.
`read()` uses two frames to discard stale data. `write()` checks the
header, end marker, staged echo and prior register state, then issues 24
pulses and reads back the result. This protects against some alignment
and command errors. No CRC covers the sampled pads. A corrupted next tag
is detectable only in the next frame. The pulses are host controlled.

## Why it fits

[duplex85.c](duplex85.c) uses 32-bit repeated transfers. The CPU configures
peripherals and idles in a NOP loop. There is no steady-state service ISR.

| DMA | Trigger | Transfer |
|---|---|---|
| 0 | SPI1RX | SPI1BUF to a scratch word, completion triggers 1 and 2 |
| 1 | DMA0 | Scratch to RAM slots 39–102 |
| 2 | DMA0 | RAM slots 0–63 to SPI1BUF, one word ahead |
| 3 | DMA2 block complete | Read 38 SFRs from PORTA to TRISH into slots 0–37 |
| 4–6 | INT1 on RF7 rise | Load DMA7 destination, clear and set masks from local tables |
| 7 | INT2 on RF7 fall | Write one staged word to that LAT or TRIS |

Slots 39–62 hold the command by the time DMA2 reads them. Slot 63 primes
the next header. DMA7 targets only 16 distinct registers. First release
outgoing drivers (old TRIS OR new TRIS), then update all latches, then
enable new outputs. This takes 24 writes and is not atomic. The masks keep
non-lane pins as inputs except RF3, assuming correct edge delivery and
register updates. A corrupted frame or a stray STEP can still drive pins.
There is no on-device command parser.

## Evidence and limits · 2026-12-18

The host test compiles the setup with register doubles, checks each step
against a separate lane model over 2,048 frames per image, and corrupts
all 832 individual header-tag, end-marker and echo bits in turn. The build checks
the DFP map, links both images and looks for a local NOP loop. It assumes
ideal event delivery. In particular, confirm DMA0 fan-out, repeated DONE
triggers, SPI preload, PPS edge routing and writes to an enabled, idle
DMA7's registers on silicon. The test cannot establish those properties.
No board results, clock ceiling or throughput claim.

Microchip [DS70005591D](https://onlinedocs.microchip.com/oxy/GUID-E48B4A26-F201-4F0A-BCBA-16461582816A-en-US-4/index.html)
§11.3, Table 13-2, §13.4.4–5, §13.4.8, §13.4.12, §13.5.4 and §21.3.
