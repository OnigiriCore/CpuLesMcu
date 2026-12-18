<img align="right" src="onigiri-icon.svg" width="104" alt="CpuLesMcu">

# CpuLesMcu

**What can a microcontroller do while the CPU sits still?**

Try a 64-line SPI expander, capture the last eleven samples before a fault,
or cut a PWM pulse at a current threshold. Ten executable circuits define
what the hardware should do. Five Microchip parts now have 25 bench builds
covering these ten experiments, plus three experimental startup layouts.
See [logic captures, CPU use and measured limits of the tests](VALIDATION.md).

[日本語](README.ja.md) · [Active firmware](LAB.md) · [Passive probes](BENCH.md) · [RTL](recipes.sv) · [Tests](recipe_tb.sv)

![Verilator samples from a thermal hysteresis loop and a peak current limiter](feedback.svg)

The blue signal feeds back into the circuit. The green trace drives a **simulated**
load. The red lines are thresholds. In the lower trace, a sample can overshoot
100 before the gate drops. Time is in model ticks. No board results yet.

## Try the feedback loop

On a bare PIC32CM1216MC00048, connect PA07 to PA04 through 10 kΩ and
PA04 to ground through 1 µF. Two comparators and a latch should alternately
charge and discharge the capacitor while the CPU sleeps. The ideal period
is 2.72 ms. [Build cm3 and measure it](LAB.md#start-with-a-real-feedback-loop).

**Logic bench only.** Disconnect drivers, power stages and motors. Read the
[pin assignments and limits](LAB.md) first. Pinzilla assigns RF7 three roles.
Raw and stream attempt CPU-free transfers.
The full 85-lane version polls. No physical autonomy claim yet.

## Start with a circuit

```sh
git clone https://github.com/OnigiriCore/CpuLesMcu.git
cd CpuLesMcu
sha256sum -c SHA256SUMS
python3 cook.py pinzilla /tmp/pin64 --width 64
python3 cook.py current_keeper /tmp/current --part dsPIC33CK256MP508
python3 cook.py thermostat /tmp/thermal
```

Choose fresh output directories. Each gets one synthesizable SystemVerilog module
and a JSON manifest. The first listed candidate is the default. A different
candidate changes the intended mapping, not the reference behavior. No network,
compiler or board is needed to generate a module.

| Recipe | What to try | RTL mapping goal | LUT4 / FF |
|---|---|---|---:|
| `pinzilla` | Sample 64 inputs while updating masked direction and data | AK · Z2 | 430 / 411 |
| `tripwire` | Shut off eight gates and require a fresh arm edge | AK, CK · Z2 | 11 / 2 |
| `thermostat` | Hold state between two thresholds, turn off on invalid input | CM · Z1 | 51 / 1 |
| `current_keeper` | Limit each pulse, even when the demand stays high | AK, CK · Z2 | 23 / 2 |
| `pulse_catcher` | Measure high time and period on four independent channels | AK, CM · Z2 | 270 / 276 |
| `event_recorder` | Freeze a ring with up to 11 pre-trigger samples, the crossing and four later samples | AK, CM · Z2 | 315 / 205 |
| `dead_man` | Drop eight outputs after eight ticks without a rising heartbeat | Q · Z0, CK · Z2 | 19 / 5 |
| `wave_machine` | Swap two eight-word waveform banks without tearing | AK, CM · Z2 | 219 / 213 |
| `pulse_translator` | Divide by four, delay two ticks, pulse for three | T, Q · Z0 | 13 / 7 |
| `tiny_asic` | Interlock with three inputs, two outputs and edge re-arm | T · Z0 | 4 / 2 |

AK = dsPIC33AK512MPS512 · CK = dsPIC33CK256MP508 · CM = PIC32CM1216MC00048 ·
Q = PIC18F56Q35 · T = PIC16F13214.

**Z0** aims for zero CPU instructions from reset. **Z1** allows setup then
sleep. **Z2** allows CPU activity elsewhere with no service routine in the
steady-state path. These are targets. None has passed a physical autonomy test.
Generic Yosys LUT4 and flip-flop counts describe the reference model only.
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
