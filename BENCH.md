# Passive probes and reference acceptance criteria

For the separate **active-output** firmware, pin maps and their limitations,
start with [LAB.md](LAB.md). Do not mix the raw and full Pinzilla harnesses.

## Reproduction record · 2026-12-18

Linux, Python 3.12, Verilator 5.054, Yosys 0.72 (YoWASP), GCC host builds.
Use this checkout with the following external dependencies. No vendor pack,
compiler or generated binary is redistributed. Use absolute paths.

| Variable | Tested location |
|---|---|
| HAL | [Onigiri_PeripheralCore](https://github.com/OnigiriCore/Onigiri_PeripheralCore/tree/31cc594458eeeb4dbd25ce9d40fd9591b317e898) checkout root |
| XC | XC-DSC 4.00 bin |
| DFP | dsPIC33AK-MP_DFP 1.6.273 unpacked root containing atdf, edc and xc16 |
| CK | dsPIC33CK-MP_DFP 1.16.521 unpacked root containing xc16 |
| XC32 | XC32 6.00 bin |
| CM | PIC32CM-MC_DFP 1.5.244 unpacked PIC32CM1216MC00048 directory containing xc32 |

Export the variables above. In an isolated Python environment run

```sh
python3 -m pip install unicorn==2.1.4 pyelftools==0.33
sh targets.sh
python3 cook.py pinzilla /tmp/ak64 --width 64 --dfp "$DFP"
python3 cook.py pinzilla /tmp/ak84 --width 84 --dfp "$DFP" --omit RA0
```

Use `sh ak_check.sh` alone for the AK subset. The scripts create temporary
ELFs, check them and clean up. All four builds are **passive link probes**.
These four probes leave the drivers disabled. Do not flash these probes as control firmware.

| Target | Evidence | Remaining implementation |
|---|---|---|
| AK 64 and 85 | DFP package cross-check, walking bits in host GPIO doubles, XC-DSC link, symbol checks | PPS, SPI RX/TX, buffering, transfer validation, timed port commit, sampling and skew |
| AK PG1 | Host checks for range, busy, overrides and CMP1 bit mask. Link includes stage_limit | Validate source, polarity, scaling, comparator mux, PCI acceptance/termination, clocks and blanking |
| CK PG1 | XC-DSC links ck_stage with 5-bit selector, latch mode, manual fault clear or end-of-cycle release | Confirm exact selector, thresholds, synchronization and output mapping |
| CM thermostat | XC32 links cm_stage. Unicorn executes Thumb instructions for six routes, six bad bands and 14 busy states | Clocks, synchronization, physical comparator behavior, event levels, RS order, sensor validity and sleep retention |

The AK link allows four named weak startup hooks only. No application symbol
may remain unresolved. The AK input-only adapter implements the public
MCU HAL GPIO contract locally. The CK and CM probes consume public board
headers and status types. They stage dedicated SFRs directly. No private
HAL implementation is required. Emulated MMIO has no timing or side effects.

## Pinzilla

The [AK device](https://www.microchip.com/en-us/product/dspic33ak512mps512)
TQFP128 plan cross-checks pad position in ATDF and EDC plus TRIS, LAT and PORT
bits. Of 98 candidates, reserve the following 13. Board routing and external
loads can reduce the remainder. This is a bare package proposal, not a DIM
connector assignment. Check `pads.csv` and exclude additional pads with
repeated `--omit`. The generated `ak_map.h` is for the passive input adapter.

| Purpose | Pads |
|---|---|
| SPI1 SDI, SCK, SS, SDO | RF0, RF1, RF2, RF3 (RP81–84) |
| Inhibit | RF7 |
| PGD1, PGC1 | RB3, RB4 |
| Oscillator | RC0, RC1 |
| JTAG | RB1, RD1, RD2, RD3 |

SPI mode 0, MSB first. Reset synchronously, observe CS high before a frame.
Hold CS low for exactly 8 + 3N rising edges. Send 0xA5, N mask bits, N drive
bits (1 = output), N data bits. A zero mask reads without changing the state.
For 64 lanes, 25 bytes total. For 85 lanes, 263 bits exactly (553 LUT4 / 538 FF).
Use 80 lanes for a 31-byte frame on byte-granular hosts. Padding is rejected.
MISO returns the input snapshot from synchronized frame start in the first N
bits, then zeros. Use miso_oe for an external tri-state. CS high commits the
masked update after synchronization. Inhibit clears drive and data on a clock.
No CRC, acknowledgment or autonomous timeout in this top. Dead Man is separate.

Budget at least five local clocks each for CS high, lead, trail, SCK high
and SCK low. Set MOSI five clocks before sampling. These are model guards.
A shared RTL clock does not guarantee simultaneous writes across MCU ports.
The passive scan is explicitly sequential and CPU driven. The hardware design
must resolve this gap before wiring outputs. If simultaneous edges are required,
measure the skew and consider an external latch.

## Thresholds and restart behavior

All reference circuits require a synchronous reset and synchronous inputs.
Short external faults must be latched or stretched before sampling. Tripwire
and Tiny ASIC also gate combinationally. Rectify polarity and provide an
independent hardware inhibit before connection to any power stage.

- Thermal plant starts at 1000. Heat adds 7 per tick, cooling removes 3.
  At or below 1000 set heat, at or above 1100 clear it. Between them hold.
  Invalid input or low >= high clears heat. The CM candidate uses PA04/AIN0
  and two 6-bit VDD scalers, AC events 73/74, EVSYS channels 0/1 and CCL users
  37/38. Verify the even/odd RS order and that the event preserves level.
  PA19/CCL_OUT0 would conflict with the HAL status GPIO. Reserve it exclusively
  or evaluate PA07 instead. The 12-bit RTL thresholds are not scaler codes.
- Current starts at zero. A 32-tick period restarts the pulse only below 100.
  Each on tick adds 9, each off tick removes 3 down to zero. Trip wins over
  start. Test observed 1,027 enabled ticks across 128 periods. This toy load
  does not predict motor current or analog propagation. A dedicated validity
  path and an independent shutdown are still required.
- See the [PWM reference, DS70005320D](https://ww1.microchip.com/downloads/aemDocuments/documents/MCU16/ProductDocuments/ReferenceManuals/dsPIC33-PIC24-FRM-High-Resolution-PWM-with-Fine-Edge-Placement-DS70005320D.pdf)
  for the CK-style PCI mechanism. AK uses a different source register.
  Check device errata before translating family examples.
- The [PIC16F132 start-up mode](https://onlinedocs.microchip.com/oxy/GUID-3DAA2A5E-5B07-4E24-AAB2-18C7E4619AAA-en-US-7/GUID-CFB403CD-8D1D-4B24-8F39-CBE7AF342313.html)
  supports automatic configuration with CPU halt. See [Q35 notes](CONTRACT.md)
  for separate start-up and errata constraints. Both need vendor CLB mapping,
  reset-state equivalence and a usable independent clock.

## Acceptance goals for the full reference models

These are end goals. See [the bench matrix](LAB.md#choose-a-test) for the
subset implemented in each active image.

Keep motor supply off and disconnect actuators. Use a logic analyzer and a
current-limited signal source within board limits. Record part, silicon revision,
package, routing, clocks, firmware hash and instrument settings. Stop on any
unexpected output, reset, contention, missing clock or unexpected CPU wake.

| Fixture | Stimulus and acceptance |
|---|---|
| Pinzilla | Walking one and zero, alternating masks, wrong lengths, CS low at reset. Record MISO and cross-port skew. No partial update on rejected traffic. |
| Tripwire / Tiny ASIC | Hold request through a fault and permit loss where applicable. No restart until a new qualifying edge. Measure fault latency. |
| Thermostat | Sweep both ways through limits and disconnect the sensor. Verify polarity, hysteresis, fault-off and operation while asleep. |
| Current Keeper | Inject a ramp with gate driver disconnected. Cross just before, at and after period start. No second pulse in the same period. |
| Pulse Catcher | Feed four periods and widths, include 65535 and 65536 ticks. Verify saturation flag at the latter. |
| Event Recorder | Trigger before fill and after ring wrap. Ignore invalid samples. Freeze after four more valid samples, trigger at used − 5. |
| Dead Man | Hold heartbeat high, low and reconnect. Eight enabled ticks per rising edge. A fresh edge restores demand automatically. |
| Wave Machine | Change the table mid-playback. Reject pushes while pending. Swap at wrap only. |
| Pulse Translator | Supply four edges and a fifth while busy. Check delay, width and dropped flag. |

Z0 requires an independent start-up trace and matching configuration readback.
Z1 requires evidence the CPU stays asleep. Z2 requires proof that interrupts,
polling and software refill are absent from the measured path. A debugger halt
can freeze peripherals and is insufficient alone.
