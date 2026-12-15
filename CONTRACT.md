# SPI bridge contract

## One command per CS assertion

Use active-low CS and SPI mode 0. SCK is low at both CS edges. The model
samples MOSI on qualified rising SCK edges, most significant bit first.
After exactly 16 such edges, the synchronized rising CS edge commits:

| First byte | Second byte | Effect |
| --- | --- | --- |
| `0x10` | GPIO value | All eight output bits change together. |
| `0x20` | Duty target | The latest request is latched at the next PWM boundary. |
| `0x30` | UART byte | The bridge produces a one-clock strobe and data. |

Short, long and unknown commands do not commit under the sampling conditions
below. Only the selected profile's outputs are exposed. The base `bridge`
also exposes internal duty, UART data and request signals for testing. It
does not serialize UART data itself. There is no ACK, readback, CRC or FIFO.

- **PWM:** The counter wraps every 256 local clocks. Values 0 through 254
  produce that many high clocks per period; 255 produces 256 high clocks.
  A request committed on the boundary itself waits one more period.
- **UART:** The paired profiles use [a logic serializer](uart_tx.sv), idle
  high, one low start bit, eight data bits LSB first and one high stop bit.
  The model's baud is the local clock divided by `DIV` (1667 by default).
  The serializer accepts only while idle, including neither the data bits
  nor the final stop-bit clock. At the default divisor, allow **more than
  16,670 local clocks** between UART requests, plus timing uncertainty.
  GPIO and PWM commands need not wait for the UART.
- **Startup:** Active-high synchronous reset clears GPIO and PWM and
  idles TX. A command that began with CS already low at reset release is
  ignored. Observe CS high first, then start a new command.

## Sampling conditions

These are conservative model assumptions, not measured board limits.
Use at least five local clock periods for CS high, CS lead and CS trail.
Hold MOSI stable for at least five periods before and after each rising SCK
edge. Allow at least five periods high and ten low for SCK when changing
MOSI on the falling edge. With these guards, SCK is at most the local clock
divided by 15.

The two-stage samplers do not prove clock-domain safety. An undersampled
extra pulse can go unseen. Physical integration still needs a clock source,
pin mapping, skew constraints, metastability analysis and measurement.

## PIC18F56Q35 target: not verified

- [Microchip DS40002671B, §25.8.3](https://onlinedocs.microchip.com/oxy/GUID-0C48BD90-048C-4F4F-9800-5D5269497C89-en-US-5/GUID-480360DC-BE8E-49B1-92DA-3A8A8DDA89FE.html):
  the proposed CPU-halt startup requires `CLBSU=0` and `CPUHALT=0`. The
  logic needs a clock independent of FOSC. This model assumes, but does not
  implement, mapping its reset state to an automatic configuration image.
- [Microchip DS80001196B, §1.1.3](https://ww1.microchip.com/downloads/aemDocuments/documents/MCU08/ProductDocuments/Errata/PIC18F26-46-56Q35-Si-Errata-Data-Sheet-Clarifications-DS80001196.pdf#page=3):
  on revision A0 the SDI1 CLB selection gives SS1 instead. A separate
  CLBINxPPS route for MOSI needs to be checked on the chosen package.

The diagram is conceptual, not a pinout or a capture. Generic LUT and
flip-flop counts depend on the synthesis tools and are not a Q35 fit report.
