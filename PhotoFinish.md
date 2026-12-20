# Logic Bento · PhotoFinish · PIC18F56Q35

[Offline demo](PhotoFinish.html) · [CLB project](PhotoFinish.clb) · [Verilog](PhotoFinish.v) · [日本語](README.ja.md)

Six status signals went high before firmware could read the port. Which were already high on the first sample? PhotoFinish keeps them **all**, including ties, and records the next three levels. Try six fault flags or six optical gates.

![Four samples of six synchronized inputs](PhotoFinish.svg)

## まず試す

1. [PhotoFinish.html](PhotoFinish.html) を **Download raw file** で保存し、ブラウザで開きます。通信やインストールは不要です。
2. 初期表示はD0とD3が同着。STEPを4回押すと、出力は16進数で `09 → 02 → 00 → 20 → 09` と一周します。全入力がLowのサンプルも残ります。
3. 「全てLow」からD5のT3だけをHighにして「記録」。最初が `20`、続く3回は `00` です。デモでは表の後ろをLowで補います。
4. [PhotoFinish.clb](PhotoFinish.clb) を同様に保存し、[Microchip CLB Synthesizer](https://logic.microchip.com/clb/) の **Load** で開きます。PIC18F56Q35を確認し **Synthesize** を実行。成功表示、Problems 0、routed.svg、timing.md を確認します。

同着は同期後の同じクロックでHighだったという意味です。ピンでの到着順や原因は断定できません。実機未確認です。書込みには別途、端子割当・クロック・CLB構成のロードと有効化が必要です。

## Run it without a board

Download [PhotoFinish.html](PhotoFinish.html) as a raw file and open it locally. The demo runs the generic gate network synthesized from the Verilog. No network requests, external scripts or installation. **Tie** plays the figure. **Cascade** gives 01, 03, 0F and 3F. Edit cells, then press **Capture**. The fixture drives zeros after the four columns. **Clear** rearms the model and keeps the edited pattern.

To reproduce the route, download [PhotoFinish.clb](PhotoFinish.clb) and select **Load** in [Microchip CLB Synthesizer](https://logic.microchip.com/clb/). Confirm the project and device, run **Synthesize** and inspect Problems, routed.svg and timing.md for this run. The project embeds the complete circuit. This standalone project is separate from the ten models produced by cook.py.

## Signals and timing

| CLB ports | Function |
|---|---|
| CLBIN0PPS | CLEAR, active high, takes priority on the clock edge |
| CLBIN1PPS | STEP, one advance per sampled rising edge after READY |
| CLBIN2PPS … CLBIN7PPS | D0 … D5, active high levels |
| CLBOUTL0 … CLBOUTL5 | Q0 … Q5, bit 0 is D0 |
| CLBOUTL6 | READY, stays high from the fourth sample to CLEAR |
| CLBOUTL7 | FIRST, high when READY and viewing the trigger sample |

All inputs use sync, outputs use async, clock divider DIV1. Logic starts at the synchronized inputs. While armed, the first nonzero level starts capture, even if it was high through CLEAR. Three consecutive clocks complete it. Before READY the outputs are zero. An edge on the last recording clock cannot advance replay. STEP held high must go low and rise again. During replay new inputs are ignored. CLEAR aborts even a partial trace. The 24 storage bits need no reset because all four samples are overwritten before display.

**On an isolated fixture only**, disconnect loads and other drivers. Configure digital pins and PPS for the board, a running CLB clock, and the synthesized configuration. Hold CLEAR high through enable for at least four running clocks with STEP and D inputs low. Use a clocked stimulus generator. At an example 1 MHz the first and last samples are 3 µs apart. Hold D0 and D3 high for at least eight clocks after rearming to test a persistent tie. Expect Q=09 on all four pages. Use debounced STEP pulses with high and low each at least four clocks. Check FIRST falls and returns on pulse four. Inspect settled levels only. Isolate and reset on any unexpected output.

Input synchronization can merge or separate close arrivals. Short pulses can be missed. This is a level recorder with no priority rule, pretrigger buffer or protection function. See the [device data sheet](https://onlinedocs.microchip.com/oxy/GUID-0C48BD90-048C-4F4F-9800-5D5269497C89-en-US-5/index.html) for clock and I/O setup.

## Evidence · 2026-12-19 JST

| Test | Observation |
|---|---|
| Microchip CLB Synthesizer | Successful route, Problems 0, 48 BLE, 28 DFF, wire length 5254. UI LUT gauge 98/128 is a different metric. |
| Preliminary 1.8 V timing | 278 ns, 3.6 MHz internal estimate. No board or pad timing claim. |
| Verilator 5.054 | All 63 × 64³ = 16,515,072 possible traces replayed, including rollover. 231,211,108 simulated clocks including reset cases. |
| Yosys 0.72 SAT | 16 time steps, CLEAR at step 1, compare steps 2–16 against four separately addressed samples. A deliberately incorrect rotation produced a counterexample. |
| Outside these checks | Unbounded equivalence, routed netlist equivalence, silicon, clock source, power and CPU-free startup. |

The exhaustive run enumerates data traces with a fixed control schedule. The bounded proof allows arbitrary input levels, resets and STEP after initial CLEAR. Neither models analog input timing.

## Reproduce from this directory

Linux, Python 3.10+, Verilator, C++20, Make and Yosys. Use an empty build directory.

```sh
python3 photo_demo.py
out=$(mktemp -d)
verilator --cc --exe --build --Mdir "$out" --top-module PhotoFinish PhotoFinish.v "$PWD/photo_test.cpp" -CFLAGS "-std=c++20 -DVL_TIME_CONTEXT"
"$out/VPhotoFinish"
yosys -s photo_prove.ys
```

Expect 16 matching connections, PASS for all traces and SAT SUCCESS.
To refresh the embedded demo after editing the design, first update its Verilog in the CLB project too. Then run the following on a working copy. The translator checks the supported cell types and assumes this single positive-edge clock.

```sh
yosys -p 'read_verilog PhotoFinish.v; synth -noabc -top PhotoFinish; write_json photo_tmp.json'
python3 photo_demo.py photo_tmp.json
```
