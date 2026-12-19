# Swiss · one SPI frame, three chips

[Host encoder](swiss.py) · [Q35 wide](SwissWide.clb) · [Q35 compact](Swiss.clb) · [Q35 checked](SwissCheck.clb) · [dsPIC](swiss_dsc.c)

SPIの16バイトでGPIOとPWMをまとめて更新します。先頭の例はGPIOの0、2、5をHigh、PWM1を約25%、PWM2を約75%にします。実機未確認です。Q35は公式合成まで、dsPICは初期化後にIdleに入る試験用ファームまで。Q35のXC8単体ビルドは出力を有効にしません。

**Logic probes only.** Isolate all loads, drivers, power stages and other bus masters. Outputs can retain the last command indefinitely. Start with an all-zero frame. No hardware safety function is claimed.

## Try one pattern

```sh
python3 swiss.py 0x25 0x4000 0xc000
# 0000 4000 c000 0000 0000 0000 0025 40c0
```

Use the raw 16 bytes returned by `swiss.encode(0x25, 0x4000, 0xc000)`. The printed text is for inspection. One active-low CS pulse, 128 clocks, mode 0, MSB first, high byte first. No address, dummy prefix, or MISO response. For the first bench test try 100 kHz SCK, 20 µs lead and trail, and at least 10 ms between frames. Verify each interval on the pins. These are starting conditions, not measured limits.

| Zero-based word | Meaning |
|---|---|
| 0 | PWM6 |
| 1 through 5 | PWM1 through PWM5 |
| 6 | GPIO bitmap, bit 0 first in pin numbering |
| 7 | High byte of PWM1 followed by high byte of PWM2 |

The last word gives DMA time to drain word 6. It also places both duties next to the GPIO bits so a small shift register can decode the tail. The host supplies one consistent image. Call `swiss.validate(data)` before replaying stored frames. Only the host checks the duplicate bytes. Omitted duties become zero. Use multiples of 16 from 0 to 65520, with 32768 near half scale. A common 12-bit input grid avoids depending on fractional PWM hardware. Use multiples of 256 for the same nominal settings on the 8-bit variants. Top code and minimum pulse behavior need measurement.

## Pick a target

| Build | GPIO outputs | PWM outputs | Update path |
|---|---:|---:|---|
| [SwissWide](SwissWide.v) | 9 | 2 × 8 bits | Last 25 bits |
| [Swiss](Swiss.v) | 6 | 2 × 8 bits | Last 22 bits |
| [SwissCheck](SwissCheck.v) | 6 | 2 × 4 bits | Exactly 128 rising edges, duty from words 1 and 2 |
| dsPIC33CK256MP508 | 16 | 2 | 4 DMA channels |
| dsPIC33AK512MPS512 | 16 | 6 | 8 DMA channels |

All counts refer to designs. Initial setup uses the CPU. The steady-state paths have no polling, frame ISR or software duty update. No board has demonstrated idle operation yet. Unused fields are ignored. No readback, CRC, timeout or channel discovery. A malformed transfer can change outputs or permanently offset the DMA cursor. **Reset after any bus error**, including a truncated frame. SwissCheck guards length only. Q35 duty changes can cut a pulse short mid-period.

### PIC18F56Q35

Load one .clb in [Microchip CLB Synthesizer](https://logic.microchip.com/clb/), check the device, then Synthesize. All projects use internal module Swiss. Compile each separately. Inputs CLBIN0/1/2 are synchronized CSn, SCK, MOSI. CLBOUTL0…5 are GPIO0…5 and L6/L7 are PWM1/2. Wide adds H0…2 for GPIO6…8. Hold SCK low and CS high while starting. Allow at least four CLB clocks per SCK half-cycle and stable CS before and after clocking. Sample MOSI on rising edges. PWM runs for 256 CLB clocks per period (16 for Check).

| Official run, 2026-12-19 | BLE | DFF | Wire length | Preliminary 1.8 V estimate |
|---|---:|---:|---:|---|
| Wide | 84 | 59 | 7495 | 253 ns, 4.0 MHz |
| Compact | 78 | 53 | 6851 | 187 ns, 5.3 MHz |
| Check | 67 | 41 | 6026 | 197 ns, 5.1 MHz |

All three showed success and Problems 0. These estimates apply to CLB logic, not SPI clock rates. With two 8-bit PWMs the same tail architecture failed routing for 7, 8 and 10…14 GPIO in this sweep. Neither BLE count nor a single run proves a device limit.

[XC8 fixture](swiss_q35.c) proposes RA0/1/2 for CSn/SCK/MOSI, RF0…7 for L0…7 and RC0…2 for H0…2. Verify package and PPS reachability. **The standalone image stays high impedance.** The online result download was unavailable. For a board build integrate the generated configuration, implement `swiss_clb_start()` to load, clock and enable that exact design, then compile with SWISS_IMAGE and add SWISS_WIDE only for Wide. Keep the clock running in Idle. Verify the CLB image and output levels before attaching any load.

### dsPIC fixtures

| Device | MOSI / SCK / CSn | GPIO | PWM high pins in order | Optional threshold |
|---|---|---|---|---|
| CK, 80 pins | RD3 / RD4 / RD5 | RC0…15 | RB14, RB12 | RA0 |
| AK, TQFP128 | RF0 / RF1 / RF2 | RA0…15 | RD2, RD0, RC3, RC2, RD5, RD9 | RA2 replaces GPIO2 |

Reserve the full output port and use a nonconflicting programmer pair. Reset with CS high and SCK low. SPI1 RX triggers DMA0 into eight 16-bit words with automatic reload. CSn also drives rising INT1. The other channels copy one word each to LAT and PGxDC. CS release requests the transfers. Bus writes are sequential and each PWM uses its local update boundary. No inter-channel simultaneity guarantee. The limit builds add DAC1 code 2048 and CMP1 to the cycle-by-cycle PWM current-limit inputs. Start below threshold, check the analog reference and common-mode limits, then test truncation on every channel without sending a frame. GPIO stays unchanged. This is an experimental comparator path.

Check swiss_ready=1, DMA address limits, eight RX triggers, repeated INT1 fan-out and PWM duty writes in Idle. Alternate zeros and the example, then walk each GPIO bit and each duty separately. Observe at least three frames, check DMA reload, check that no CPU wake is needed and measure skew. Stop on a missing update, unexpected edge, overflow or stuck output. Disconnect, reset and inspect channel flags before retrying. See the Microchip DMA trigger tables in [CK DS70005349K §10](https://ww1.microchip.com/downloads/aemDocuments/documents/MCU16/ProductDocuments/DataSheets/dsPIC33CK256MP508-Family-Data-Sheet-DS70005349.pdf) and [AK DS70005591D §13](https://ww1.microchip.com/downloads/aemDocuments/documents/MCU16/ProductDocuments/DataSheets/dsPIC33AK512MPS512-Family-Data-Sheet-DS70005591.pdf).

## Reproduce from the repository root

```sh
sh swiss_test.sh
python3 swiss_proof.py
python3 swiss_dma.py
sh swiss_build.sh "$PWD/new-swiss-build"
```

- Verilator 5.054, Python 3 and a C++20 compiler. Each design passed 4096 transactions with varied bit timing, GPIO checks and PWM high counts. Half of Check traffic has invalid lengths. Set VERILATOR to override the executable.
- Yosys 0.72 SAT with YOSYS set to yowasp-yosys here. Five bounded RTL checks cover all data values at fixed synchronized timing for one 128-bit frame per design plus 127 and 129 bits on Check. The harness compares active registers, phase and output logic. Two further checks extract the C channel assignments and prove the source-to-destination mapping over three ideal frames each. They assume delivery and reload. They do not prove silicon, compiler output, arbitrary clocks or analog timing.
- Linux, XC-DSC 4.00 and XC8 4.00. Set XC to the XC-DSC bin directory, XC8_ROOT to the parent of its own bin, DFP to the AK MP 1.6.273 pack root, CK to CK MP 1.16.521 and PIC18F_Q_DFP_ROOT to PIC18F-Q 1.30.487. Use absolute paths. Both dsPIC profiles linked on both targets with Idle instructions. XC8 linked both passive fixtures and compiled the active branches to objects. No programming step.
