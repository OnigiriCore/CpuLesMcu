# Peripheral Bento · bench guide / 評価手順

[Menu](README.md) · [日本語](README.ja.md) · [Test output](bento_results.txt)

**Logic probes only.** Disconnect loads, external drivers, inverters and motors. Reset before changing images. A linked image is not a validated board design. On a partial frame, missed pulse, unexpected pin, DMA fault, timeout or supply error, isolate and reset both ends. Never clock through an error. No flash operation is scripted.

無負荷・ロジックプローブ限定。電力段とモータを切り離す。フレーム欠落、異常出力、電源・DMA異常時は両端を停止しリセット。全構成とも実機未確認。初期設定にはCPUを使用する。個別構成の数値は同時には成立しない。

## Build / 再現

Linux, Python 3.10+, Bash. Run at the repository root with XC-DSC 4.00 on PATH and D exported as the absolute xc16 folder of dsPIC33AK-MP_DFP 1.6.273.

```sh
python3 -B bento_test.py
python3 -B bento_dfp.py
python3 -B trim_test.py
bash bento_build.sh
```

This builds 16 AK images in temporary storage. The script deletes its temporary ELFs. For individual project builds use the same compiler flags and linker script. The two duplex85 entries mean sense and duplex with BENTO_IDLE. Original [build](duplex_build.sh) retains its NOP loop. The [DFP check](bento_dfp.py) verifies pad names and selectors. Host tests exercise masks, truth tables, packet decoders and timer arithmetic. They do not emulate DMA arbitration, converter settling or CPU wake events. The original HDL proofs do not cover this new firmware.

CM and Q35 need fresh target builds. Export XC32 as its bin directory and CM as its DFP compiler folder, or XC8_ROOT and PIC18F_Q_DFP_ROOT as installation and pack roots. Use fresh output paths. No vendor tools are bundled.

```sh
LOGIC_FIXTURE=1 bash bento_other.sh /tmp/bento-cm cm
LOGIC_FIXTURE=1 bash bento_other.sh /tmp/bento-q35 q35
```

AKは一時リンクと逆アセンブルまで。CM・Q35は現版の再リンク待ち。各APPは別ビルド。旧回路の形式証明は新しいDMA経路には適用されません。

## AK · [io.c](io.c)

Use a dedicated bus. RF0 MOSI, RF1 SCK low, RF2 CS high, RF3 MISO, RF7 trigger low at reset. Check status = 0x600D0000 + APP before any trigger. APP5 uses RF0 as an analog input instead. Do not attach SPI in APP5. Check all pads against your package, programming and debug connections.

1. Pulse RF7 once while CS is high, then wait for all channels to settle. Start slowly and inspect all DMA counts. Keep inputs stable through the scan.
2. For APP1–4 exchange zeros under one CS, mode 0, MSB first, 32 bits per word. Start at 100 kHz with 100 µs at both boundaries and between words. Wait 1 ms after deselection. Use [Reader](bento_spi.py) with your own pulse/wait and transfer callbacks.
3. Check the first word against 0xB37A0000 + APP. A correct marker does not establish freshness. No DONE line in these images. Reject stale data with controlled changes during evaluation. Never overlap triggers with reads.

|APP|Input|Data after marker|SCK time at 100 kHz|
|---|---|---|---|
|1|85 pins|38 words, take every fifth from PORTA to PORTH|12.48 ms|
|2|73 pins|6 words, PORTA through PORTF|2.24 ms|
|3|RA2 RB0 RA5 RB4 RA7|5 raw words, expect unsigned 12-bit|1.92 ms|
|4|Same five|5 raw words, 16 samples per trigger, expect 14-bit|1.92 ms|
|5|26 distinct external pads|ADnCHxDATA registers only, see ordered module/channel/pad list in test output|No SPI|

Times exclude waits and sampling. APP1 and APP2 use the [85-pin order](duplex.py), input only. APP3 and APP4 use ADTRG31 on RF7. Verify CLK6, ADC readiness, data alignment, sample impedance, channel skew, DMA requests and repeated reloads before raising rates. APP5 triggers multiple channels per core. Establish arbitration and read each result before the next pulse. No simultaneous 26-channel capture claim.

RF7で取得し、全転送の完了後にSPIで回収。先頭識別子で鮮度は判定できません。上表は線上時間のみ。GPIOは順次読出し。ADCの外部トリガー共用は同時性の保証ではありません。APP5はSPIを外し、デバッガの端子競合を確認。方向変更は[従来版](DUPLEX.md)を使用。

## Q35 · [axis](axis.c) / [MVIO](bento_mvio.c)

- SCAN28 and RAIL use RC3 SCK, RC4 MISO and RD5 CS at VDDIO2. Common ground, valid VDDIO2 and VDD required. At 100 kHz, 16 clocks plus 40 µs selected and 1 ms deselected give 1.2 ms per request. Discard boot marker 0xffff. The reply lags one conversion. A scan spans 33.6 ms, with 32.4 ms first-to-last skew. RAIL adds VDDIO2/10 for 28.74 scans/s. [Decoder](q35_wire.py).
- BURST uses 1,856 RD4 edges. Check RD0 only goes high at the end, then pulse RD6 once per 16-bit read. Reset after 3,712 bytes. [Decoder](q35_burst.py).
- LIVE uses RC3 SCK, RC4 MOSI, RD5 CS. 256 rows × 6 bytes. At 100 kHz add 40 µs selection margin and 10 ms gap per table. 250 Hz playback, 7.52 writes/s. Copies can tear. For static frequency calibration measure K periods on the baseline image, run python3 trim.py K elapsed_ns and rebuild LIVE with TRIM37 using the generated trim.h and matching table. Temperature drift remains.
- SPLIT fixes eight forward and four reverse paths. It provides neither isolation nor automatic direction sensing. No CLB export is needed for SPLIT.

ADCは1語遅れ、先頭は破棄。BURSTは外部パルスで収録しRD0で完了通知。PWMの反復と更新は別。校正は個体別、一度の補正です。

## CM · [routes](routes.c) / [events](events.c)

Use a separate CM image per APP. Assume GCLK0 4 MHz. SPI PA09/10/11 = SCK/CS/MOSI at 10 kHz, mode 0, 20 µs before and after, 10 ms idle. [Encode](cm_wire.py) sends little-endian payloads without an APP header. DAC PA02, UART TX PA16. APP9 uses PA16 both edges and PA17 rising ACK with PA07 as active-high flag. Do not acknowledge during transitions. Events coalesce and an overlapping ACK can lose a change. AVG4 is a separate Pair build. Verify its scaling and timing against the MC00 pack. For events APP6 allow at least 20 samples below threshold before stepping PA02 above half scale. Extra stop latency of 2,048 clocks reaches a fifth post-trigger sample boundary.

変更通知は1入力、イベント数は保持しません。ACK競合時は欠落し得ます。トリガー記録は停止位置とADCの最終変換を確認。SPIへ自動返送する構成ではありません。

## AK · other experiments

[bench.c](bench.c) APP2–5 use RF7, plus RF6 in APP5. Stop after 1,024 edges. Verify DMA completion, ordered edges and no missed wraps before exporting 8,192 bytes from samples to [bento_read.py](bento_read.py). APP4 estimates timer rate only. [logic.c](logic.c) uses RE0/1/2 through CLCINA/D/F. Verify all eight static states against the log. Motor bits 0–5 are internal U+, U−, V+, V−, W+, W− requests. No drive, dead time or commutation fault handler. [limit.c](limit.c) uses the separate isolated [PWM bench](LAB.md). No closed-loop position control.

モータは内部論理のみ。転流保護・デッドタイム・駆動は未実装。タイマー測定と水晶なしPWMの個体補正は独立した実験です。
