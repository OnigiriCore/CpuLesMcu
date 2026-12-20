<img align="right" src="onigiri-icon.svg" width="80" alt="">

# CpuLesMcu

[日本語](README.ja.md)

**What can a microcontroller do while its CPU is idle?** Explore how PIC and dsPIC peripherals capture events, drive outputs and close feedback loops. Some designs use the CPU for setup. Each experiment explains what still needs software.

## Peripheral Bento · Menu

[Task index](#index) · [More recipes](#special) · [Wiring, rates and builds](BENTO.md) · [Evidence](#tests)

Start with [Logic Bento](#photo) in a browser. Colors show functions. Numbers are design values awaiting board tests.

![GPIO · PWM · ADC · UART · Logic · MVIO](bento.svg)

| Menu | Ingredients · MCU | What it does |
|---|---|---|
| [GPIO Bento 85](#gpio) | dsPIC33AK | Share 85 pins between input and output |
| [Mixed Bento](#swiss) | PIC18F56Q35 | Update GPIO and PWM in one 16-byte SPI frame |
| [PWM Bento 37](axis.c) | PIC18F56Q35 | 37 outputs at 250 Hz. Budget 7.52 table updates/s at 256 steps |
| [ADC Bento 28](axis.c) | PIC18F56Q35 | Scan 28 inputs at 10 bits and 29.76 S/s each |
| [UART Bento](routes.c) | PIC32CM | SPI to 115.2 kbaud UART, transmit only |
| [Logic Bento](#photo) | PIC18F56Q35 | Capture ties on six inputs and the next three samples |
| [MVIO Bento 12](bento_mvio.c) | PIC18F56Q35 | Shift 12 logic levels with eight fixed forward and four return paths |
| [ADC MVIO Bento](axis.c) | PIC18F56Q35 | Read 28 inputs on the 3.3 V side and VDDIO2 over 1.8 V SPI |

PWM table updates and ADC sampling assume 100 kHz SPI and include transaction gaps.

<a id="special"></a>

## What do you need next?

<details>
<summary>Compare 20 more profiles on the same six axes</summary>

![Peripheral Bento](specials.svg)

</details>

AK = dsPIC33AK512MPS512 · CM = PIC32CM1216MC00048 · Q35 = PIC18F56Q35

AK linked in this run. CM and Q35 need a fresh build. Select one row per image.

| Menu | MCU | APP / flag | Use and limits |
|---|---|---|---|
| [ADC Max](io.c) | AK | 5 | 26 pads across five converters. Debug read only |
| [ADC Sync / Turbo](io.c) | AK | 3 | Shared trigger, five 12-bit inputs in 24 B |
| [ADC Filter](io.c) | AK | 4 | 16× oversampling, 14-bit format. ENOB unknown |
| [GPIO Turbo](io.c) | AK | 2 | Read 73 inputs in 28 B |
| [GPIO Snapshot](io.c) | AK | 1 | 85 inputs in 156 B, ports read sequentially |
| [GPIO Change](routes.c) | CM | 9 | PA16 edges set PA07. PA17 rising clears it |
| [Clock](bench.c) | AK | 4 | 1,024 reference edges. No automatic tracking |
| [Capture](bench.c) | AK | 2 / 5 | RF7 width or RF7 to RF6 phase with DMA latency |
| [Capture ×4](events.c) | CM | 5 | Period and pulse width on PA16–19 |
| [Trigger](events.c) | CM | 6 | PA02 above 2047 schedules a 16-sample ring freeze. Stop index varies |
| [Encoder](bench.c) | AK | 1 | Four A/B pairs on RE0–7, no index |
| [DAC](routes.c) | CM | 3 | One 10-bit PA02 output, 2 B, budget 85.91 writes/s |
| [Safety](limit.c) | AK | 2 | Trip request for eight outputs. Reset to rearm. No safety rating |
| [Lease](bento_lease.c) | Q35 | BENTO_LEASE | Fan out one RA0 heartbeat lease to eight lines |
| [Sequence](routes.c) | CM | 7 | Walk 36 pins at 10 ms per step. Port skew possible |
| [Servo](events.c) | CM | 3 | PA04 to two comparators to PA07. Hysteresis only |
| [Pulse limit](limit.c) | AK | 4 | Cycle-by-cycle cutoff, no position controller |
| [Scope](bench.c) | AK | 3 | 1,024 RE0–7 samples on RF7. RAM readout |
| [Motor](logic.c) | AK | 7 | Six Hall states, internal logic only. No pin or motor drive |
| [Bridge](routes.c) | CM | 4 | SPI to UART TX only. 115.2 kbaud, input budget 92.25 B/s |
| [Filter](logic.c) | AK | 6 | Majority of three RE inputs at one instant |
| [ADC Burst](bento_mvio.c) | Q35 | BURST | 28 inputs plus rail, 64 each. 34.48 S/s each at 1 ms spacing. RD0 done |
| [ADC Pair](routes.c) | CM | 6 | Two 12-bit channels at 1 kS/s each, 2,048 samples to RAM |

<a id="index"></a>

## Start with a task

| I want to… | Chapter | What I need |
|---|---|---|
| See which inputs fired together | [1 · Logic Bento](#photo) | Browser only |
| Drive GPIO and PWM in one SPI frame | [2 · Mixed Bento](#swiss) | Q35, dsPIC33CK or AK |
| Read or drive up to 85 pins over SPI | [3 · GPIO Bento 85](#gpio) | dsPIC33AK, TQFP128 |
| See why two thresholds prevent chatter | [4 · Feedback](#feedback-loop) | PIC32CM + resistor + capacitor |
| Check that fault recovery requires a new request | [5 · Interlock](#quickstart) | Linux + GCC |
| Find a circuit and its matching firmware | [6 · Ten recipes](#circuits) | Python for model generation |
| Check what was proved, built or measured | [7 · Verification](#tests) | Tools by test |
| Check reuse terms | [8 · License](#license) | Review only |

**Before wiring** — Autonomous operation remains unverified on hardware for every device. Read the [bench precautions](LAB.md) and disconnect motors, gate drivers, power stages and loads.

<a id="photo"></a>

## 1. Logic Bento (PhotoFinish) · Which input fired first?

Two inputs can arrive in the same clock cycle. The PIC18F56Q35 configurable logic block (CLB) saves all six input levels for four clocks starting with the first High. Replay the samples to spot ties without relying on interrupt order.

![D0 and D3 tie, then D1, a quiet sample and D5](PhotoFinish.svg)

**[Try it offline](PhotoFinish.html)** · Choose **Download raw file**, open the saved HTML and press **STEP**. The initial tie reads `09`, followed by `02 → 00 → 20`. Toggle cells and press **Capture** to try your own sequence.

[CLB project](PhotoFinish.clb) · [Verilog](PhotoFinish.v) · [Setup and test results](PhotoFinish.md) · [Separate dual UART study](Q35.md)

<a id="swiss"></a>

## 2. Mixed Bento (Swiss) · Drive GPIO and PWM with one SPI frame

Keep the host packet unchanged when moving between chips. Send 16 bytes over SPI and the peripherals update the outputs without a per-frame interrupt. For input readback, use [Pinzilla](#gpio), which has its own protocol.

| Target | GPIO out | PWM out | Pick this for |
|---|---:|---:|---|
| [PIC18F56Q35 DMA](swiss_native.c) | 16 | 4 | First build without a CLB export |
| [PIC18F56Q35 SwissWide](SwissWide.clb) | 9 | 2 × 8-bit | Studying a CLB implementation |
| [dsPIC33CK256MP508](swiss_dsc.c) | 16 | 2 | Two PWM channels on CK |
| [dsPIC33AK512MPS512](swiss_dsc.c) | 16 | 6 | Most PWM channels |

**Try it on a PC.** Run `python3 swiss.py 0x25 0x4000 0xc000` to print a frame for GPIO 0, 2 and 5 High and PWM duties near 25% and 75%. [See the expected bytes, wiring and builds](Swiss.md).

The three DMA builds linked. SwissWide passed official routing, but its own export is still pending. Outputs can hold their last value indefinitely. Reset after any bus error.

[Back to index](#index)

<a id="gpio"></a>

## 3. GPIO Bento 85 (Pinzilla) · Read and drive up to 85 pins

Choose whether to sample inputs, change pin direction or commit outputs on an external edge. For byte-only hosts that need masked writes, choose 80-pin `full`.

Use the **dsPIC33AK512MPS512 in TQFP128**. Start with `sense85` for inputs. RF7 changes function across images. Reset and check the wiring whenever you switch.

| Task | Image | Pins | RF7 |
|---|---|---:|---|
| Read inputs via DMA | [sense85](DUPLEX.md) | 85 | Hold low |
| Read and update direction and data via DMA | [duplex85](DUPLEX.md) | 85 | 24 pulses after echo check |
| Read and update selected bits via CPU polling | [full](LAB.md#pinzilla--dspic33ak512mps512-tqfp128-only) | 64 / 80 / 85 | High inhibits |
| Drive outputs on an external edge | [raw](LAB.md#pinzilla--dspic33ak512mps512-tqfp128-only) | 64 / 80 / 82 | Rising edge commits |
| Drive outputs on receive completion | [stream](VALIDATION.md#pinzilla-stream) | 64 / 80 / 82 | Hold low |

**When was the input sampled?** `sense85` and `duplex85` return levels from the end of the previous frame. Discard the first sample. `full` samples when CS selects the device. All three read the ports in sequence, so the pins are sampled at slightly different times.

The DMA images cannot reject malformed frames on the device. If alignment is lost, physically isolate outputs and reset both ends.

<details>
<summary>Read without changing outputs in full mode</summary>

Use mode 0, MSB first. Send `A5` followed by N bits each of mask, direction and data, all zero. Configure inputs before connecting external signals. To change direction, set the mask bit and use direction 0 for input or 1 for output.

| Print stimulus only | SCK clocks | First N bits |
|---|---:|---|
| `python3 bench_io.py full 64 0 0 0` | 200 | D63 → D0 |
| `python3 bench_io.py full 80 0 0 0` | 248 | D79 → D0 |
| `python3 bench_io.py full 85 0 0 0` | 263 | D84 → D0 |

Capture MISO from the first clock of `A5`. Outputs return actual pad levels. Release CS after the last falling clock edge to commit. Padding the 85-pin frame to 264 clocks causes rejection. Use 80 pins for byte-only hosts.

</details>

[Back to index](#index)

<a id="feedback-loop"></a>

## 4. PIC32CM · Control a capacitor with two thresholds

The upper threshold stops charging. The lower one starts it again. Holding the output between thresholds prevents repeated switching when the voltage hovers near one limit.

The [cm3 experiment](LAB.md#start-with-a-real-feedback-loop) uses two comparators and a latch to switch between charging and discharging a capacitor. At 3.3 V with 10 kΩ and 1 µF, the ideal period is about 2.72 ms.

<details>
<summary>Simulated hysteresis and peak current limiting</summary>

![Hysteresis control above and peak current limiting below](feedback.svg)

Blue shows feedback from the simulated load, green shows the output and red marks the thresholds. Time is in clock ticks. The lower trace shows how current can overshoot between samples.

</details>

<a id="quickstart"></a>

## 5. Q35 · Can an output restart after a fault?

On Linux with GCC, exercise every five-step sequence of request, permit and fault inputs. Clearing a fault should leave the output off until a fresh request arrives.

```sh
git clone https://github.com/OnigiriCore/CpuLesMcu.git
cd CpuLesMcu
cc -std=c11 -O2 -Wall -Wextra -Werror -DFEEDBACK=39 -DPIN_WIDTH=85 logic_test.c -o /tmp/q35-test
/tmp/q35-test --interlock
```

Expect `PASS 32768 interlock histories, CLC feedback 39`. This checks the logic tables in [tiny_lab.c](tiny_lab.c) on the host. This test is separate from PhotoFinish.

For loss of communication, try the [heartbeat test](LAB.md#pic-logic-tests). One missing heartbeat stream can shut off eight Q35 outputs together.

<a id="circuits"></a>

## 6. Ten circuits and their bench firmware

Pick a behavior first, then check the firmware column before choosing a board. Expand the tables below to compare CPU goals and generate a model without hardware.

The last column lists devices with [bench firmware](LAB.md#choose-a-test). Some implement only part of the model. For example, `dead_man` repeats one signal on eight Q35 pins and uses one pin on CM.

| Circuit | What to try | Firmware |
|---|---|---|
| `pinzilla` | Read GPIO and change direction and output over SPI | AK |
| `tripwire` | Latch outputs off after a fault | AK, CK |
| `thermostat` | Switch at two thresholds and hold between them | CM |
| `current_keeper` | Cut the current pulse short at the limit | AK, CK |
| `pulse_catcher` | Measure period and high time on four inputs | CM |
| `event_recorder` | Keep samples before and after a threshold crossing | CM |
| `dead_man` | Drop outputs when the heartbeat stops | Q35, CM |
| `wave_machine` | Switch waveforms at a period boundary | CM |
| `pulse_translator` | Generate a delayed pulse every fourth edge | CM |
| `tiny_asic` | Require a fresh request after a fault clears | Q35, PIC16 |

Q35 = PIC18F56Q35 · PIC16 = PIC16F13214 · CM = PIC32CM1216MC00048  
AK = dsPIC33AK512MPS512 · CK = dsPIC33CK256MP508

<details>
<summary>Generate a circuit model with Python</summary>

Use Python 3.10+ and a fresh output directory for each command.

```sh
python3 cook.py pinzilla /tmp/pin64 --width 64
python3 cook.py current_keeper /tmp/current --part dsPIC33CK256MP508
python3 cook.py thermostat /tmp/thermal
```

[cook.py](cook.py) extracts a SystemVerilog module from [recipes.sv](recipes.sv) and writes `recipe.json`. The `--part` option selects a candidate in the JSON. Circuit behavior stays the same. [Build firmware separately](LAB.md#build-and-identify-the-image).

</details>

<details>
<summary>Model candidates, CPU goals and circuit size</summary>

The first candidate is the default. Z0 targets zero CPU instructions from reset, Z1 targets sleep after setup and Z2 targets no steady-state CPU service. LUT4 and flip-flop counts describe generic Yosys synthesis. Actual device resource use requires separate validation.

| Model | Candidates | Goal | LUT4 / FF |
|---|---|---|---:|
| `pinzilla` (64) | AK | Z2 | 430 / 411 |
| `tripwire` | AK, CK | Z2 | 11 / 2 |
| `thermostat` | CM | Z1 | 51 / 1 |
| `current_keeper` | AK, CK | Z2 | 23 / 2 |
| `pulse_catcher` | AK, CM | Z2 | 270 / 276 |
| `event_recorder` | AK, CM | Z2 | 315 / 205 |
| `dead_man` | Q35, CK | Z0, Z2 | 19 / 5 |
| `wave_machine` | AK, CM | Z2 | 219 / 213 |
| `pulse_translator` | PIC16, Q35 | Z0 | 13 / 7 |
| `tiny_asic` | PIC16 | Z0 | 4 / 2 |

</details>

[Back to index](#index)

<a id="tests"></a>

## 7. Verification and builds

Use model tests to check behavior, disassembly to inspect CPU work and captures to check timing on a board. A successful build alone cannot establish pin timing or CPU inactivity.

| Task | Start here |
|---|---|
| Test 85-pin DMA on a PC | Run `python3 -B duplex_test.py` on Linux with GCC, UBSan and Python 3.10+ |
| Build sense85 and duplex85 | [Dedicated build and 64-word protocol](DUPLEX.md#build-without-programming) |
| Build 25 standard images and three startup experiments | [Environment](BENCH.md) and [bench build](LAB.md#build-and-identify-the-image) |
| Check what the CPU actually does | [Disassembly checks](VALIDATION.md#inspect-a-build) and [startup experiments](VALIDATION.md#experimental-automatic-startup) |
| Check logic analyzer captures | [Logic 2 channels and CSV checks](VALIDATION.md#test-an-existing-capture) |

<details>
<summary>Run regression tests for all ten circuits</summary>

Use Linux, Python 3.10+, Verilator, a C++20 compiler, Make and Yosys with ABC.

```sh
sha256sum -c SHA256SUMS
python3 verify.py
python3 mutation.py
sh check.sh
```

[verify.py](verify.py) synthesizes, simulates and runs bounded proofs on the models. [mutation.py](mutation.py) checks that five injected faults are detected. [check.sh](check.sh) tests the [original SPI bridge](CONTRACT.md).

</details>

<a id="license"></a>

## 8. License

This source is publicly visible for review. No open-source license has been granted.

[Back to index](#index)
