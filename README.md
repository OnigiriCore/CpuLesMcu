<img align="right" src="onigiri-icon.svg" width="104" alt="CpuLesMcu">

# CpuLesMcu

Drive two peripheral functions with a two-byte SPI command. The bridge uses
clocked logic rather than a CPU or an interrupt handler.

![SPI bridge concept: choose two of GPIO, PWM and UART TX](assets/bridge.svg)

**RTL preview, not firmware.** The goal is to boot a PIC18F56Q35 without
executing a CPU instruction. The simulation runs on a host and starts with
an explicit reset. It does not prove that the logic fits the chip or boots
on a board.

## Choose a profile

| Top module | Outputs | Example commands (hex) |
| --- | --- | --- |
| [`bridge`](bridge.sv) | 8 GPIO + PWM | `10 A5` sets all eight pins together; `20 80` requests 50% duty |
| [`gpio_uart`](profiles.sv) | 8 GPIO + UART TX | `10 A5` sets GPIO; `30 41` sends ASCII A when idle |
| [`pwm_uart`](profiles.sv) | PWM + UART TX | `20 00` requests off; `30 41` sends ASCII A when idle |

Each command is one 16-bit, mode-0, MSB-first transaction. Keep CS low
across both bytes, then raise CS to commit. PWM changes at a period boundary.
UART is **TX-only, 8N1**. Requests received while busy are **dropped**, not
queued. Leave more than ten bit periods between UART commits. There is no
busy pin on the paired profiles, no SPI readback and no ADC.

See [the interface contract](CONTRACT.md) for sampling margins, reset,
the full-on duty special case and the target clock constraints.

## Run the checks

On Linux with Verilator 5.x, a C++ compiler, Make, Yosys and coreutils:

```sh
git clone https://github.com/nekonoe41/CpuLesMcu.git
cd CpuLesMcu
sha256sum -c SHA256SUMS
sh check.sh
```

The script uses a temporary build directory. The checks cover:

- [SPI frames](tb.sv): 256 GPIO values, 48 wrong lengths, five PWM duty
  settings, unknown opcode, boot with CS low and reset recovery.
- [UART serializer](bench.cpp): all 256 byte values, ten reset positions
  and repeated requests during transmission.
- [Both UART profiles](paired.cpp): SPI-to-TX waveform, malformed frames,
  GPIO and PWM updates during TX and a dropped second byte.
- Generic LUT4 synthesis and Verilog netlist reparse for each top module.

Verified with Verilator 5.020, GCC 15 and Yosys 0.33. Generic synthesis is
not device placement, routing or timing closure. No pin map, board proof,
bitstream, HEX, vendor SDK or flash procedure is included.

## License

This source is publicly visible for review. No open-source license has been
selected or granted.
