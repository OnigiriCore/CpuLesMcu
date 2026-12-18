# What the bench images actually do

2026-12-18 · [Wiring, equipment and stop conditions](LAB.md) · [Japanese overview](README.ja.md)

**Logic analyzer loads only. Disconnect power stages, drivers, actuators and other
pin drivers.** None of the following is measured silicon performance. The two
startup experiments on Q35 and one on PIC16 belong in a separate review directory.

## Inspect a build

Run [build_lab.sh](build_lab.sh) as explained in LAB.md. The commands below use
a fresh build under /tmp/cpulab. They require Python 3.10 or later. No network or
board is used by the tests.

| File | Observation | Limit |
|---|---|---|
| tails.csv | 12 dsPIC NOP loops, 7 Arm WFI loops, 3 PIC SLEEP loops, 3 AK polling loops | A local backward branch and its body. This does not prove every control path, a lack of interrupt wakeups or low power. |
| timing.csv | Calculated wire time, dispatch demand, latency range and write skew under explicit assumptions | No measured maximum SCK, latency, jitter, current or utilization. |
| vectors/ | Synthetic Logic 2 CSVs, expected JSON and binary RAM examples | Regression stimuli only. They include simulated **output** channels. Never drive those back onto the board. |
| experimental/ | Three data-only configurations, layout checked by [halt.py](halt.py) | Loader format and silicon behavior require independent confirmation. |
| images.sha256 | Hash of each of 25 conventional and 3 experimental HEX files | Compare against a new build before use. |

The disassembly check scans linked ELFs, including the back edge over the PORTF
load in the full parser. It does not assign one cycle per listing row. The
CM test executes linked Thumb code starting at main with initial RAM and
simulated ready/stop handshakes. It tests normal setup and one forced stall per
image, direct calls to the live update handler and the vector address.
Interrupt delivery, bus contention and register side effects require hardware.

## New hardware paths

### Pinzilla stream

Use stream64.csv, stream80.csv or stream82.csv. **Keep RF7 low.** Keep CS
high and SCK low at startup. MOSI RF0, SCK RF1, CS RF2. Probe D0 at RA0.
All active GPIO lanes become outputs. As with raw, only attempt this on a
bare device with no other load or latch writer. Startup status is 0x600D3000 + N.

```sh
python3 bench_io.py stream 82 1 /tmp/cpulab/stream82.csv
```

DMA0 collects 5 or 7 words. Completion requests the LAT writers using CHSEL
0x59. The last received word can trigger a commit **before CS rises**.
Pause after every block. Verify DMA0 DONE, DMA1 through the last channel,
the first three transfers and skew at low rate. No CPU refills or external
commit pulse. Shared-trigger fan-out and rearming are open bench questions.

A short block alone leaves incomplete staging. The next words can complete a
mixed block. Extra words can start another block. A DMA error can also raise
the trigger. The generator rejects wrong pad maps. The capture checker catches
bad traffic offline and cannot prevent a physical commit. Stop and reset
after any discrepancy. Full remains the choice for length validation and
masked bidirectional transactions. An independent output latch or a protocol
parser is required if a malformed frame must never reach the pins.

### Tripwire with a fresh arm edge

Select 33AK512MPS512-arm.hex or 33CK256MP508-arm.hex. Keep ARM low and the
comparator below threshold at startup. Use RF0 on AK, RB7 on CK. The remaining
pins match LAB.md. CLC1 mode 4 clocks D=1 on ARM rise. CMP1 asynchronously
resets the flip-flop. Inverted Q drives a level-sensitive PWM fault. AK uses
RP141R=53 to route CMP1 via RPV12 into DS3, and PCI bit 31. CK selects CMP1
on DS2 and PCI source 31. Verify PWM stays off before arming. A fault while ARM
is high must inhibit all outputs, including after the fault clears. Toggle ARM
low then high to resume. Check startup glitches, setup/hold near fault release
and the timing of each of the eight AK outputs separately. The original -2
images still require reset. No independent safety path is provided.

### Live waveform and CM instrumentation

- **cm8live** starts with eight rising samples on PA02. Each rising edge on
  PA16 requests the other preset via EIC. The CPU wakes for the command only.
  It suspends DMA after a beat, checks the writeback source, copies eight
  samples into the inactive bank and updates the self-linked template.
  A second request before handover increments refused. The next loaded source
  should start on a block boundary. A cached descriptor can delay it. Test
  at 20 ms intervals, then try two edges inside one bank. Compare published,
  refused and the analog trace. A command can stretch the sample interval.
  A stuck suspend returns 0xE8000001 and a DMA error returns 0xE8000002.
  Both disconnect PA02 and disable DMA. Do not infer gap-free behavior.
- **cm5** uses four more DMA channels, each writing a sticky overflow byte
  once. Check overflow[0..3] and TC ERR/DMAC errors before trusting capture.
  Exercise 65535 and 65536 ticks. Invalidate the whole run on a wrap and
  reset. There is no saturated per-pulse output.
- **cm6** now uses ADC divide-by-8. First crossing to STOP is modeled as
  18432 clocks plus conversion, event and stop latency measured from the
  sample trigger. At 4096 clocks/sample, extra latency must be below 2048
  clocks (512 µs at 4 MHz) for exactly four more starts. Equality is a race.
  Validate ADC completion, DMA drain and actual STOP on the bench. Wait for
  a complete prehistory. Read the remaining transfer count from writeback[0]
  after quiescence. Confirm pointer and count against an indexed ramp.
- **cm9** PA25 indicates busy from TC0 overflow to TC1 MC0. The previous
  design advanced the next group when an input arrived during busy.
  TC1 MC0 now also requests a DMA byte clearing TC0 COUNT. This discards
  accumulated phase once the write synchronizes. Check COUNT sync before
  trusting the next group. Sweep the closing edge separately. Simultaneous
  set/reset, extra overflows near completion and inputs during the DMA write
  remain outside the tested envelope. No dropped-event counter is exposed.

## Test an existing capture

Export raw CSV in Logic 2 with relative numeric seconds and channels ordered
as in the table. Use exactly the listed channels, starting at channel 0.
Include an initial idle row and a final row after the last event. The first
column is Time [s]. The optional .sal path uses the local Logic 2 Automation
server and logic2-automation 1.0.7 to load and export an existing capture.
It never starts acquisition. Only the direct CSV path has been run here.
See [Saleae's API](https://saleae.github.io/logic2-automation/automation.html).

| Mode | Columns after time | Stimulus / decision |
|---|---|---|
| stream | CS, SCK, MOSI, RF7, D0 | Start 1,0,0,0,0. Toggle D0 at least twice. Check length, SPI sample stability, reserved bits and D0 commit timing. Other lanes require separate probing. |
| arm / arm8 | ARM, fault marker, one or eight PWM outputs | Start all low. Hold ARM high through a fault during high pulses. Check first shutdown and fresh rearm. |
| thermal | PA04, PA07 in V | Two thresholds and period as in LAB.md. |
| current | fault marker, PG1H | Supply measured PWM period. One fault while high. Check shutdown delay and absence of same-cycle restart. |
| capture | PA16, PA17, PA18, PA19 | At least three rises each. --ram compares four period/high pairs against a 16-byte little-endian dump within one tick. Without RAM this computes expected values only. |
| ring | Binary RAM dump instead of CSV | Supply 32 bytes and --remaining from DMA. Require 11 values below 2048, then a crossing, then four more values. Ensure a full ring first. |
| lease / cm7 | heartbeat, eight Q35 outputs or one CM output | Start all low. Renew, let expire, then restart. Check all edges. |
| wave | PA02 in V | cm8 fixed loop. Align the first row with the first 64 code. Sample at >8× the sample rate, at least 32 slots. Check centers within 24 codes. Inspect live handovers separately. |
| divide | PA16, PA07, PA25 | Start low. Send two groups of four with an extra busy edge away from expiry. Check busy and pulse edges. |
| tiny | request, permit, fault, enable, lock | Start 0,0,1,0,1. Exercise fault, held request and fresh rearm. |

Use an independent digital marker for the comparator threshold crossing.
The trip measurement includes marker skew. Choose tolerance in µs from
your setup. It defaults to 10 µs and is a screening parameter, never a
silicon limit. For lease/cm7 override the nominal timeout with --period-us.
For capture/divide this option sets the timer tick, for current the carrier
period, for wave the sample interval. A reported value describes that file
only. Exceptions and nonzero exit mean reject the trace and inspect it.

```sh
v=/tmp/cpulab/vectors
python3 saleae_check.py arm8 "$v/arm8.csv" --tol-us 5
python3 saleae_check.py current "$v/current.csv" --period-us 100
python3 saleae_check.py capture "$v/capture.csv" --ram "$v/pairs.bin"
python3 saleae_check.py ring "$v/ring.bin" --remaining 1
python3 saleae_check.py stream "$v/stream.csv" --width 82
python3 saleae_check.py thermal "$v/thermal.csv" --vdd 3.3
```

## Timing scenarios and negative tests

```sh
python3 timing.py --mhz 100 --rate 1 --poll 50 --grant 4 --block 300 --cm_mhz 4 --irq 80
```

Here MHz and Mbit/s are illustrative inputs. At 1 Mbit/s, a full 80-lane
frame occupies 248 µs versus 112 µs for seven output words. Full also sends
masks, direction and return data. Neither duration includes gaps or setup.
Polling every 50 clocks at 100 MHz already reaches half an SCK period and
leaves no margin. Polling occupies the CPU. At a hypothetical four cycles
per DMA grant, RX plus seven writes would take 0.32 µs to 3.32 µs with
0…300 extra cycles before service. Seven equally spaced writes span 0.24 µs.
Per-port arbitration can make skew worse. The DMA approach spends zero CPU
service cycles per word by design. The core still executes NOPs.

For comparison, an assumed 80-cycle interrupt per sample at 976.5625 Hz
uses 1.953125% of a 4 MHz CPU. Four 1 kHz captures would use 8%. DMA avoids
those ISR dispatches. Neither estimate accounts for bus stalls, command
interrupts, sleep current or other work. Timing CSV values are scenario
outputs. The model sweeps digital ramp feedback delays, 16384 ARM histories
and ten partial-block contamination cases. [virtual_lab.py](virtual_lab.py)
uses descriptors from the linked program in emulated memory. Ready signals,
event timing and DMA execution are models. The divider test preserves the
previous failure as a regression. No physical HIL is implied.

## Experimental automatic startup

**Review only. Do not use these three images as a known-good programming
baseline.** Start with the normal sleep image. Use the current vendor tools
to compare the startup map, full configuration defaults and SFR scan order
before any programming. CPU halt prevents normal software debugging.

[halt.py](halt.py) emits PIC-AS data sections with no reset instructions.
It requests automatic load and CPU halt, CLBSA=1. The unused CLB payload
is zero-filled and the CLB remains off. CLC uses external pins. The Q35
lease uses LFINTOSC. The check decodes the HEX, compares each address/value
against DFP headers, verifies the halt and startup fields, rejects unexpected
program words and injects five layout faults per image. Assembler warnings
1311 (unspecified configuration defaults) and 528 (no code entry) are retained.

The Q35 layout is inferred from the [Microchip auto-halt example](https://github.com/microchip-pic-avr-examples/pic18f56q35-clb-auto-configuration-mplab-mcc/tree/dc50b201d7b2a14c156b94ff999aa9a81806ea5f)
with 418 words before SFR pairs. The [PIC16 family example](https://github.com/microchip-pic-avr-examples/pic16f13276-clb-dice-mplab-mcc/tree/8a8a316dc1ae13f1781efb76708afb88255706b0)
uses 108 words and names PIC16F13214 in its device guard. It demonstrates
a payload, not the PIC16 auto-halt SFR trailer. The PIC16 trailer and both
devices' acceptance of a blank CLB payload are hypotheses. Static layout
checks cannot establish boot, latch reset, scan order or independent clock
operation. Compare against DS40002686B §29.9, DS40002671B §25.8 and errata.
No vendor bitstream or vendor source is bundled.
