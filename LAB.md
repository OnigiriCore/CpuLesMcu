# The ten circuits on a logic bench

**Active outputs. Keep the gate driver, motor, power stage, relays and other
loads physically disconnected.** Start from a bare MCU with its recommended
supply, decoupling, reset, programming and debug circuitry. Check the board
schematic, silicon revision, I/O domains, pull resistors, current limits and
errata first. Use high impedance probes and current-limited test signals.
Run only one image at a time. A DIM or evaluation board can already drive
these pins. Never connect two outputs.

**Status on 2026-12-18** · 25 cross-linked bench images on five parts. Each has a
specific experiment below. No MCU has been observed on a scope. The [reference
circuits](recipes.sv) specify the full behavior. Each row below lists the
hardware differences that still matter.

[New paths, timing and capture checks](VALIDATION.md) cover stream, -arm,
cm8live and the separate review-only startup configurations. Do not flash the
experimental directory as a normal baseline.

## Build and identify the image

Use the Linux tools and absolute paths in [BENCH.md](BENCH.md). Add XC8 4.00
in XC8_ROOT (parent of bin), PIC16F1xxxx_DFP 1.32.471 in T and PIC18F-Q_DFP
1.30.487 in Q (parents of xc8). Export all variables. Use a new directory.

```sh
LOGIC_FIXTURE=1 sh build_lab.sh /tmp/cpulab
(cd /tmp/cpulab && sha256sum -c images.sha256)
python3 bench_io.py test /tmp/cpulab
```

The build never calls a programmer. It leaves ELF, Intel HEX, pad maps,
dsPIC disassembly, PIC assembly and a HEX manifest. Inspect config words and
compare readback using the matching device in MPLAB before applying inputs.
No board pin numbers are implied by port names. Disconnect the debugger
before evaluating autonomy if it can freeze timers or contend with I/O.

For dsPIC and CM, read `lab_status` once after setup. Zero means no completion.
A high nibble of E means stop and inspect the clock, mux or synchronization
condition. CM timeouts and dsPIC clock timeouts include the source line in
the low bits. Normal setup gives 0x600D0000 plus the recipe number, except
Pinzilla which adds 0x1000 + N (raw), 0x2000 + N (full) or 0x3000 + N (stream). Setup success
does not certify any subsequent events. PIC16/18 use the output checks below.
Stop on a wrong idle level, reset, unexpected edge, missing clock, stuck busy
bit or transfer error. Isolate signals, return to reset and retain the capture.

## Choose a test

| # | Image under the output directory | First observation and boundary |
|---|---|---|
| 1 Pinzilla | full64/80/85.hex or raw/stream 64/80/82.hex | See the incompatible protocols below. Raw and stream are autonomous candidates. |
| 2 Tripwire | 33AK512MPS512-2.hex or 33CK256MP508-2.hex | Raise CMP1A through the threshold. Expect eight high outputs on AK or one on CK to go low and stay there after input falls. Reset with a low input to restart. For edge rearm see the separate -arm images. |
| 3 Thermostat | cm3.hex | PA04 → AC0/1 → CCL RS → PA07. Start above the upper threshold. Sweep down, then back up. No sensor-disconnect detector. See RC experiment. |
| 4 Current Keeper | 33AK512MPS512-4.hex or 33CK256MP508-4.hex | Ramp CMP1A through threshold during PG1H high. Expect truncation until end of cycle, no reassertion with sustained trip. No blanking or separate validity channel. |
| 5 Pulse Catcher | cm5.hex | PA16…19 → EXTINT0…3 → TC0…3 PPW → DMA. Measure the latest period and high time in capture[i][0..1]. Check the separate overflow array. |
| 6 Event Recorder | cm6.hex | Drive PA02 below half VDDANA for ≥20 samples, then step above. Check ring and TC0 STOP. Post-trigger count depends on latency. No valid mask or early-fill counter. |
| 7 Dead Man | 18F56Q35-lease/lease.hex or cm7.hex | Q35 repeats one heartbeat lease on eight pins. CM provides one output. Neither stores an eight-bit demand mask. |
| 8 Wave Machine | cm8.hex | Observe PA02 DAC at high impedance. Two fixed banks of eight codes loop via DMA. For updates use cm8live.hex. |
| 9 Pulse Translator | cm9.hex | Apply four isolated rising edges on PA16. PA07 should rise after 2000 timer ticks and fall 3000 ticks later. PA25 indicates busy. DMA clears the phase at completion. |
| 10 Tiny ASIC | 16F13214-tiny/tiny.hex or 18F56Q35-tiny/tiny.hex | Request, permit and fault feed two CLCs. Check fresh-edge restart on RA4 and lock on RA5. CPU initializes before sleep. |

## Start with a real feedback loop

Use cm3 with a common analog and digital supply. Connect **PA07 through
10 kΩ to PA04**, then **1 µF from PA04 to ground**. Remove any other source
on PA04. A discharged capacitor starts below the low threshold. PA07
charges it until AC1 clears the latch. The capacitor then discharges until
AC0 sets it. A broken wire can leave the output high.

| Quantity | Ideal value at 3.3 V with RC = 10 ms |
|---|---:|
| PA07 rises as PA04 falls through 21/64 of supply | 1.083 V |
| PA07 falls as PA04 rises through 25/64 of supply | 1.289 V |
| High duration, RC × ln(43/39) | 0.976 ms |
| Low duration, RC × ln(25/21) | 1.744 ms |
| Whole period | 2.720 ms |

These are ideal calculations. Capacitor tolerance, input leakage, output
swing, reference error and delay affect the result. Capture both pins with
a scope, ≥100 kSa/s for ≥30 ms after startup. Export numeric CSV headed
`seconds,ain,out` in seconds and volts. Supply the measured rail.

```sh
python3 bench_io.py scope capture.csv 3.3
```

The tool reports median trip levels and rising-edge period. Its default
±1.5% of supply is an adjustable screening band, not a silicon limit.
It rejects clipped/out-of-range values, reversed timestamps, poor sample
spacing, missing edges or thresholds outside the band. Check the raw trace
for glitches and compare the period separately. No scope file is supplied.

## Pinzilla · dsPIC33AK512MPS512 TQFP128 only

For the separate **sense85 and duplex85** DMA experiments, use
[their own build, pin map and 64-word procedure](DUPLEX.md). RF7 is STEP
on duplex85. The instructions below cover full, raw and stream only.

Start with CS high on RF2, idle low SCK on RF1 and MOSI on RF0. Use mode 0
MSB first. Reset between protocols. Verify only unloaded pins. Look up
the individual pad numbers before probing. External logic must provide
independent isolation during reset and on communication loss.

**Full** uses the CPU continuously. See mapN/pads.csv. Pull RF7 high to
inhibit. Pull it low with CS high to start. Send A5, mask, direction and
data, N bits per field. MISO on RF3 reports the prior sequential pad
snapshot in the first N bits. Keep CS low through the final falling edge.
Begin with 1 ms per half-cycle and ≥2 ms lead, trail and inter-frame
intervals as conservative stimulus, then verify each edge. Avoid a shared
MISO bus. The poller has finite release latency and can miss narrow events.
Monitor accepted/rejected. The 85-lane transaction is exactly 263 bits.
No padded byte is valid. There is no autonomous timeout or atomic port commit.

**Stream** uses streamN.csv, with RF7 held low. Read the
[stream conditions](VALIDATION.md#pinzilla-stream) before connecting signals.

**Raw** uses a different harness. Use **rawN.csv**. RF3 stays unused.
**RF7 is now COMMIT. Hold it low at reset. There is no inhibit on RF7.**
DMA0 collects one 16-bit SPI word per physical port. DMA1…5 or DMA1…7
copy these to LATA…E or LATA…G on the same rising INT1 request. Raw drives
all selected lanes low at initialization. It writes entire latch words,
including unused bits, with reserved pads kept as inputs. No readback, mask,
length check or framing recovery. Port H would require another DMA channel
with this allocation. Do not send the full protocol here.

1. Start with all zero words at a slow clock. Keep CS low for 80 clocks
   at N=64 or 112 clocks at N=80/82. Deassert CS and verify words[], DMA
   completion and SPI overrun status before issuing the first commit.
2. With SCK low give RF7 one positive pulse. Verify all participating DMA
   channels completed. Repeat with one walking bit, then alternating banks.
   Verify the second and third transfers, especially interrupt rearming,
   repeated source reload and inter-port skew. Do not infer a maximum SCK.
3. Reset after any short frame, extra clock, missing transfer or unexpected
   commit. No CPU code repairs the RX index. No bounded skew is guaranteed.

Offline examples set only D0 in the full frame and request D0 high with
all remaining raw outputs low. The script prints bits and emits hex only
when byte aligned.

```sh
python3 bench_io.py full 85 1 1 1
python3 bench_io.py raw 82 1 /tmp/cpulab/raw82.csv
```

## PWM logic tests

Use an isolated signal source starting near ground, with no power electronics.
AK uses RA2 and PG1H…8H on RD2, RD0, RC3, RC2, RD5, RD9, RC10, RC12.
Release JTAG and use programming pair 1. CK uses RA0 and PG1H on RB14.
DAC1 code is 2048. Check the actual reference and input common-mode limits.
The period setting is 8000 and compare is 2000 in generator clocks, with
AK fractional alignment. Check the idle duty, comparator state and trip
polarity before measuring latency. The generators start sequentially.
No complementary outputs or dead time are provided. Neither image controls
a motor. A latched trip uses manual termination without a software clear.
The current limiter requests automatic release synchronized to end of cycle.

## CM timing and memory

Start from reset with no bootloader and confirm GCLK0. The numbers here
assume 4 MHz. All seven programs request IDLE and execute WFI.

- **Capture** uses divide-by-16. Try 1, 2, 3 and 4 ms periods with 25% high.
  Expect 250, 500, 750 and 1000 counts within quantization. Discard the first
  partial period. Read after stopping the stimulus and draining DMA. Reading
  during updates can tear. Reject TC ERR, wrap and DMAC errors.
- **Recorder** uses OTP5 calibration, a 12-bit ADC and a 4096-clock cadence.
  ADC result >2047 starts TC1. After 18432 clocks a DMA byte requests STOP
  on TC0. Expect 11 earlier points, the crossing and four later points after
  fill. Inspect writeback[0].count after DMA drain. The inferred next slot is
  (16 − remaining) modulo 16. Check with an indexed ramp. A threshold
  that stays high must not postpone freeze. Verify final conversion latency.
- **Lease** routes PA16 rising edges to TC0 retrigger and CCL set. TC0 resets
  the latch after 8000 divide-by-64 ticks (128 ms). Try 50 ms between edges,
  then hold high. Avoid coincidences with expiry. Simultaneous RS inputs
  are forbidden. Repeated timeout events continue.
- **Wave** uses the same 4096-clock sample cadence, 16.384 ms per loop.
  Check the boundary from 512 to 960 and from 64 back to 64. DAC and ADC
  share PA02 across separate images.
- **Translator** counts TC0 overflow every four edges, then starts TC1.
  At divide-by-64 the delay is about 32 ms and width about 48 ms. Start
  with 100 ms between input edges. Verify the second group, then sweep
  timing while busy. Check for a missing compare or an extra output edge.

## PIC logic tests

The regular sleep images for both parts explicitly leave CPU halt and automatic CLB loading off.
They run setup code and then SLEEP. Verify wake sources and retention.

- **Tiny** holds RA0 request and RA1 permit low, fault high (RA2 on PIC16,
  RB0 on Q35) through reset. Isolate ICSP. Use external pulldowns on the
  outputs. RA5 must go high and RA4 low. Drop fault, raise permit, then
  raise request. RA4 must rise. Assert fault while holding request high.
  Clear fault. RA4 must stay low until a new request edge. Repeat with
  permit loss. Reject chatter and any restart without a fresh edge.
- **Q35 lease** holds RA0 low through startup. Probe RA1…4 and RF0…3.
  TMR2 runs from LFINTOSC, resets on rising edges and clears the CLC flip-flop
  after 248 clocks (about 8 ms at 31 kHz). Use 3 ms heartbeat intervals.
  Keep edges ≥6 timer clocks apart. Hold high or low and measure all eight
  falling edges. Sweep near expiry to identify missed renewals. Avoid
  debugger halt because hardware triggers can be ignored.

## Evidence and source notes

- [Build](build_lab.sh) checks 28 Intel HEX files including 3 data-only experiments. [Host tests](logic_test.c)
  exercise 1000 frames per full width and all 32768 five-step input histories
  for each CLC routing table. These model logic and register storage only.
- [Unicorn checks](cm_lab_test.py) execute main through WFI in seven linked
  XC32 images, plus one forced stall per image. Ready/stop bits are simulated.
  No analog behavior, timing, actual DMA beat, reset vector or sleep retention
  is proven. Use instance trigger IDs 22/25/28/31 and 36 from the device
  table. Generic component enums in this pack disagree.
- Microchip device data sheets consulted 2026-12-18:
  [AK DS70005591D](https://www.microchip.com/en-us/product/dspic33ak512mps512)
  §§11, 13, 15, 18 (Table 15-4 and Example 18-4),
  [CK DS70005349E](https://www.microchip.com/en-us/product/dspic33ck256mp508)
  PWM PCI and DAC clock fields,
  [CM DS60001638D](https://www.microchip.com/en-us/product/pic32cm1216mc00048)
  §§8, 25, 33, 35, 36, 38, 39 and DMA trigger table,
  [PIC16 DS40002686B](https://www.microchip.com/en-us/product/pic16f13214)
  Table 28-2 and [Q35 DS40002671B](https://onlinedocs.microchip.com/oxy/GUID-0C48BD90-048C-4F4F-9800-5D5269497C89-en-US-5/index.html)
  §§22, 24, 29. Recheck current errata before any physical test.
