<img align="right" src="onigiri-icon.svg" width="80" alt="">

# CpuLesMcu

[日本語](README.ja.md) · [10 circuits](#circuits) · [GPIO guide](#gpio) · [Bench setup](LAB.md)

**How much can a microcontroller do on its own?**  
These experiments move communication, measurement and control from the CPU to peripherals on PIC, dsPIC and PIC32CM devices.

## One SPI frame, three chips

[Swiss](Swiss.md) updates GPIO and PWM with one 16-byte SPI frame. Build the [PIC18F56Q35 DMA version](swiss_native.c) for 16 GPIO and four PWM outputs, or explore [9 GPIO and two PWMs in the CLB](SwissWide.clb). The same frame drives dsPIC33CK and AK builds with two and six PWMs. All three native targets link. Hardware tests are pending.

## PIC18F56Q35 · Which input fired first?

**PhotoFinish** captures six inputs for four clocks starting at the first nonzero sample. The configurable logic block (CLB) records and replays the trace without a CPU interrupt.

![D0 and D3 tie, then D1, a quiet sample and D5](PhotoFinish.svg)

**[Try it offline](PhotoFinish.html)** · Choose **Download raw file**, open the saved HTML and press **STEP**. The initial tie reads `09`, followed by `02 → 00 → 20`. Toggle cells and press **Capture** to try your own sequence.

[CLB project](PhotoFinish.clb) · [Verilog](PhotoFinish.v) · [Setup and test results](PhotoFinish.md) · [Separate dual UART study](Q35.md)

## Where to start

| I want to… | Start here |
|---|---|
| Test fault recovery without a board | [Run the interlock test](#quickstart) |
| Drop eight Q35 outputs on heartbeat loss | [Wire the heartbeat demo](LAB.md#pic-logic-tests) |
| Read or drive up to 85 GPIOs over SPI | [Choose a Pinzilla image](#gpio) |
| Build a feedback loop with a resistor and capacitor | [Try the PIC32CM experiment](#feedback-loop) |
| Generate a circuit model | [Browse ten circuits and their firmware](#circuits) |

**Autonomous operation on hardware remains unverified for every device.** Read the [bench precautions](LAB.md) before wiring. Disconnect motors, gate drivers, power stages and loads.

<a id="quickstart"></a>

## Run the Q35 interlock test without a board

On Linux with GCC, exercise every five-step sequence of request, permit and fault inputs. Clearing a fault should leave the output off until a fresh request arrives.

```sh
git clone https://github.com/OnigiriCore/CpuLesMcu.git
cd CpuLesMcu
cc -std=c11 -O2 -Wall -Wextra -Werror -DFEEDBACK=39 -DPIN_WIDTH=85 logic_test.c -o /tmp/q35-test
/tmp/q35-test --interlock
```

Expect `PASS 32768 interlock histories, CLC feedback 39`. This checks the logic tables in [tiny_lab.c](tiny_lab.c) on the host. This test is separate from PhotoFinish.

<a id="circuits"></a>

## Ten circuits and their bench firmware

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

<a id="gpio"></a>

## Pinzilla · Up to 85 GPIOs over SPI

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

<a id="feedback-loop"></a>

## PIC32CM · Close the loop with a resistor and capacitor

The [cm3 experiment](LAB.md#start-with-a-real-feedback-loop) uses two comparators and a latch to switch between charging and discharging a capacitor. At 3.3 V with 10 kΩ and 1 µF, the ideal period is about 2.72 ms.

<details>
<summary>Simulated hysteresis and peak current limiting</summary>

![Hysteresis control above and peak current limiting below](feedback.svg)

Blue shows feedback from the simulated load, green shows the output and red marks the thresholds. Time is in clock ticks. The lower trace shows how current can overshoot between samples.

</details>

## Tests and builds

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

## License

This source is publicly visible for review. No open-source license has been granted.
