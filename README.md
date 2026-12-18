<img align="right" src="onigiri-icon.svg" width="104" alt="CpuLesMcu">

# CpuLesMcu

**Stop the SPI clock. Watch two UARTs finish their frames.**

![PIC18F56Q35 sends A5 and 53 with SCK held low. Ideal timing diagram.](q35.svg)

Our flagship is the **PIC18F56Q35**. In the SoloV25 experiment, a 3.6864 MHz
clock drives two **115200-baud, full-duplex 8N1** channels in the configurable
logic block (CLB). The host supplies bytes. The CLB handles framing and receive
sampling even while SCK is still. Each receiver holds one byte. Continuous
traffic needs timely host service and there is no next-byte TX FIFO.

Microchip's tool routed this design twice. **Board validation is pending.**
[See the Q35 results and try the two included Q35 firmware examples](Q35.md).
SoloV25 is documented as a research result. Its design files are separate.
Then explore [85 GPIOs](#pinzilla--read-and-drive-gpio-over-spi),
[a feedback loop](#try-a-feedback-loop) or [all ten models](#ten-circuits-and-their-intended-devices).

[日本語](README.ja.md) · [Bench firmware](LAB.md) · [Input probes](BENCH.md) · [Validation](VALIDATION.md) · [Models](recipes.sv) · [Tests](recipe_tb.sv)

## Pinzilla · read and drive GPIO over SPI

On the **dsPIC33AK512MPS512, TQFP128**, pick the firmware by what you need
to do. The harness changes with the image. [Check the pin map first](LAB.md#pinzilla--dspic33ak512mps512-tqfp128-only).

| Image | GPIO counts | GPIO readback | How outputs change | RF7 |
|---|---|---|---|---|
| [sense85](DUPLEX.md) | 85 | DMA, prior frame | All lanes stay inputs | Hold low |
| [duplex85](DUPLEX.md) | 85 | DMA, prior frame | Host checks echo, DMA sequences direction and data | 24 pulses |
| full | 64, 80, 85 | Yes, via MISO | CPU polls SPI signals and updates masked direction and data | High inhibits |
| raw | 64, 80, 82 | No | DMA writes fixed output banks on a commit edge | Rising edge commits |
| stream | 64, 80, 82 | No | DMA writes fixed output banks on receive completion | Hold low |

**Build sense85 and duplex85 separately.** They use a [64-word protocol](DUPLEX.md) with mandatory gaps. The original 25 images and three startup experiments use [build_lab.sh](LAB.md).

**Read without changing any pins.** In full mode, use SPI mode 0, MSB first.
Send `A5` followed by three N-bit fields, all zero. The zero mask preserves
the current direction and data. For external inputs, first make sure the
selected pins are inputs. Set their mask bits to 1 and direction bits to 0
in a preceding transaction if needed. Direction 1 enables output.

| Example | MOSI stimulus generator | Exact clocks | First bits on MISO |
|---|---|---:|---|
| 64 GPIO | `python3 bench_io.py full 64 0 0 0` | 200 | D63 through D0 |
| 80 GPIO | `python3 bench_io.py full 80 0 0 0` | 248 | D79 through D0 |
| 85 GPIO | `python3 bench_io.py full 85 0 0 0` | 263 | D84 through D0 |

The commands only print test vectors. Capture from **the first clock**, including
the command byte. The [firmware](pin_lab.c) samples PORT banks in sequence at
selection, before committing changes at CS release. A read of an output returns
its pad level. Use 80 GPIO for a whole-byte transaction if the host cannot
clock exactly 263 bits. Padding the 85-pin frame causes rejection.

**Isolated logic bench only.** For full, raw and stream use the [slow initial timing and reset sequence](LAB.md#pinzilla--dspic33ak512mps512-tqfp128-only).
Raw and stream lack frame validation. Keep motors, gate drivers and power
stages disconnected. CPU independence of the DMA paths awaits board tests.

## Try a feedback loop

![Verilator samples from a thermal hysteresis loop and a peak current limiter](feedback.svg)

The blue signal feeds back into the circuit. The green trace drives a **simulated**
load. The red lines are thresholds. In the lower trace, a sample can overshoot
100 before the gate drops. Time is in model ticks. No board results yet.

On a bare PIC32CM1216MC00048, connect PA07 to PA04 through 10 kΩ and
PA04 to ground through 1 µF. Two comparators and a latch should alternately
charge and discharge the capacitor while the CPU sleeps. The ideal period
is 2.72 ms. [Build cm3 and measure it](LAB.md#start-with-a-real-feedback-loop).

## Generate a reference circuit

```sh
git clone https://github.com/OnigiriCore/CpuLesMcu.git
cd CpuLesMcu
sha256sum -c SHA256SUMS
python3 cook.py pinzilla /tmp/pin64 --width 64
python3 cook.py current_keeper /tmp/current --part dsPIC33CK256MP508
python3 cook.py thermostat /tmp/thermal
```

Choose fresh output directories. Each gets one synthesizable SystemVerilog module
and a JSON manifest. The first listed candidate is the default. The part selection records the intended device in the manifest.
The circuit behavior stays the same. No network,
compiler or board is needed to generate a module.

## Ten circuits and their intended devices

RTL means *register-transfer level*. Here it is a clocked model of the
circuit written in SystemVerilog. “Mapping” means choosing MCU peripherals
to reproduce the model. For example, the thermostat uses two comparators
and a latch. The generator emits a model and a manifest. The separate
[bench firmware](LAB.md#choose-a-test) shows which functions run on each MCU.

| Recipe | Reference behavior | Candidate MCU | CPU goal | Model LUT4 / FF |
|---|---|---|---|---:|
| `pinzilla` | Sample 64 inputs while updating masked direction and data | AK | Z2 | 430 / 411 |
| `tripwire` | Shut off eight gates and require a fresh arm edge | AK, CK | Z2 | 11 / 2 |
| `thermostat` | Hold state between two thresholds, turn off on invalid input | CM | Z1 | 51 / 1 |
| `current_keeper` | Limit each pulse, even when the demand stays high | AK, CK | Z2 | 23 / 2 |
| `pulse_catcher` | Measure high time and period on four independent channels | AK, CM | Z2 | 270 / 276 |
| `event_recorder` | Freeze a ring with up to 11 pre-trigger samples, the crossing and four later samples | AK, CM | Z2 | 315 / 205 |
| `dead_man` | Drop eight outputs after eight ticks without a rising heartbeat | Q, CK | Z0, Z2 respectively | 19 / 5 |
| `wave_machine` | Swap two eight-word waveform banks without tearing | AK, CM | Z2 | 219 / 213 |
| `pulse_translator` | Divide by four, delay two ticks, pulse for three | T, Q | Z0 | 13 / 7 |
| `tiny_asic` | Interlock with three inputs, two outputs and edge re-arm | T | Z0 | 4 / 2 |

AK = dsPIC33AK512MPS512 · CK = dsPIC33CK256MP508 · CM = PIC32CM1216MC00048 ·
Q = PIC18F56Q35 · T = PIC16F13214.

**Z0** aims for zero CPU instructions from reset. **Z1** allows setup then
sleep. **Z2** allows CPU activity elsewhere with no service routine in the
steady-state path. These are targets. None has passed a physical autonomy test.
The last column counts generic four-input lookup tables and flip-flops from Yosys. These numbers describe the model, not MCU resource use.
The MCU implementation needs dedicated peripherals, configuration and routing.
There is no path to flash an SV file onto a dsPIC.

## Reproduce the checks

Use Linux, Python 3.10+, Verilator, a C++20 compiler, Make and Yosys with ABC.
The scripts expect `verilator` and `yosys` on PATH.

```sh
python3 verify.py
python3 mutation.py
sh check.sh
```

- [verify.py](verify.py) checks 17 recipe/part pairs and 17 invalid requests,
  synthesizes and re-reads 11 netlists including 85-bit Pinzilla, runs ten bounded
  SAT checks and simulates all ten circuits. A second model checks all 9,096
  feedback samples and the plot.
- [mutation.py](mutation.py) introduces five faults in temporary copies. Each
  must produce a SAT counterexample. The proof bounds are 8 or 12 steps.
- [check.sh](check.sh) retains the original three [SPI bridge regressions](CONTRACT.md).
  Their two-byte frames are a separate protocol.
- [targets.sh](targets.sh) adds vendor builds, GPIO register doubles and an
  emulated Arm instruction test. See [setup and limits](BENCH.md).
- [build_lab.sh](build_lab.sh) builds the active variants separately using
  XC-DSC, XC32 and XC8. It never programs a board. See [LAB.md](LAB.md) for
  the checks, pin maps and differences from the model.
- [saleae_check.py](saleae_check.py) checks Logic 2 captures. Try the [synthetic vectors](VALIDATION.md#test-an-existing-capture) before wiring hardware.

## License

This source is publicly visible for review. No open-source license has been
selected or granted.
