<img align="right" src="onigiri-icon.svg" width="80" alt="">

# CpuLesMcu

[English](README.md) · [10回路の一覧](#circuits) · [GPIOの選び方](#gpio) · [実機試験](LAB.md)

**マイコンの周辺回路だけで、どこまで動かせる？**  
PIC、dsPIC、PIC32CMで、通信・計測・制御をCPUから周辺回路に任せる実験集です。

## 16バイトのSPIでGPIOとPWMをまとめて動かす

[Swissの使い方](Swiss.md) · [Q35のDMA版](swiss_native.c) · [CLB版の回路](SwissWide.clb) · [送信データ](swiss.py)

同じ16バイトで全機種のGPIO 16本とPWMを更新します。PWMはQ35で4本、dsPIC33CKで2本、AKで6本。3機種ともリンク済み、実機未確認です。別構成のQ35 CLB版は9 GPIO＋8ビットPWM 2本で公式配置配線を通過しました。

## PIC18F56Q35 ─ 最初に反応したのはどの入力？

**PhotoFinish** は、6入力のどれかがHighになった瞬間から4回分の状態を記録するCLB回路です。記録も再生もCPUの割り込みは不要です。

![D0とD3が同着。次がD1、全入力Lowを挟んでD5が反応する例](PhotoFinish.svg)

**[ブラウザで試す](PhotoFinish.html)** ─ GitHubで「Download raw file」を選び、保存したHTMLを開いて **STEP** を押すと、同着の `09` から `02 → 00 → 20` と進みます。緑のマスを変えて「記録」を押すと自分のパターンも試せます。

[公式ツール用の回路](PhotoFinish.clb) · [Verilog](PhotoFinish.v) · [配線と検証結果](PhotoFinish.md) · [別の研究例・2ch UART](Q35.md)

## まず何を試す？

| やりたいこと | 最初に開くもの |
|---|---|
| 基板なしで故障時の再起動防止を検査 | [インターロックのPCテスト](#quickstart) |
| ハートビートが途絶えたらQ35の8出力を止める | [ハートビートと配線](LAB.md#pic-logic-tests) |
| SPIで最大85本のGPIOを扱う | [Pinzillaの比較表](#gpio) |
| 抵抗とコンデンサで閉ループを作る | [PIC32CMの実験](#feedback-loop) |
| 回路モデルを生成する | [10回路と対応ファーム](#circuits) |

**実機での自律動作は全機種で未確認です。** 配線前に[試験条件](LAB.md)を確認し、モータ、ゲートドライバ、電力段、負荷を切り離してください。

<a id="quickstart"></a>

## 基板なしでQ35のインターロックを試す

LinuxとGCCで、要求・許可・故障の3入力を5ステップ変化させます。故障を解除しても、要求を入れ直すまで出力が復帰しないことを確認します。

```sh
git clone https://github.com/OnigiriCore/CpuLesMcu.git
cd CpuLesMcu
cc -std=c11 -O2 -Wall -Wextra -Werror -DFEEDBACK=39 -DPIN_WIDTH=85 logic_test.c -o /tmp/q35-test
/tmp/q35-test --interlock
```

成功時は `PASS 32768 interlock histories, CLC feedback 39` と表示されます。[実装](tiny_lab.c)の論理設定表をPCで検査します。PhotoFinishとは別の実験です。

<a id="circuits"></a>

## 10回路と対応ファーム

右端の列は[試験用ファームがある機種](LAB.md#choose-a-test)です。モデルの一部だけを実装した例もあります。たとえば `dead_man` はQ35で同じ信号を8端子に出し、CMでは1端子に出します。

| 回路名 | 試せること | ファーム |
|---|---|---|
| `pinzilla` | SPIでGPIOを読み、方向と出力を変更 | AK |
| `tripwire` | 異常で出力を遮断し、再許可まで保持 | AK, CK |
| `thermostat` | 上下2つの閾値で出力を切り替える | CM |
| `current_keeper` | 電流上限でその周期のパルスを打ち切る | AK, CK |
| `pulse_catcher` | 4入力の周期とHigh幅を測る | CM |
| `event_recorder` | 閾値を超えた前後のサンプルを残す | CM |
| `dead_man` | ハートビートが途絶えたら出力を止める | Q35, CM |
| `wave_machine` | 周期の境界で再生波形を切り替える | CM |
| `pulse_translator` | 4分周した信号から遅延パルスを作る | CM |
| `tiny_asic` | 故障解除後も新しい要求が来るまで待つ | Q35, PIC16 |

Q35 = PIC18F56Q35 · PIC16 = PIC16F13214 · CM = PIC32CM1216MC00048  
AK = dsPIC33AK512MPS512 · CK = dsPIC33CK256MP508

<details>
<summary>Pythonで回路モデルを生成する</summary>

Python 3.10以上で未使用の出力先を指定します。

```sh
python3 cook.py pinzilla /tmp/pin64 --width 64
python3 cook.py current_keeper /tmp/current --part dsPIC33CK256MP508
python3 cook.py thermostat /tmp/thermal
```

[cook.py](cook.py) は[回路の記述](recipes.sv)からSystemVerilogファイルと `recipe.json` を生成します。`--part` は移植候補を選びます。回路の動作は変わりません。実機用のビルドは[別手順](LAB.md#build-and-identify-the-image)です。

</details>

<details>
<summary>モデルの移植候補・CPUの目標・回路規模</summary>

各行の先頭の候補が既定値です。Z0はリセットからCPU命令ゼロ、Z1は初期化後にスリープ、Z2は定常処理でCPUの介入不要を目指します。LUT4とFFはYosysで合成した汎用モデルの規模です。実機での使用量は別途検証が必要です。

| モデル | 移植候補 | 目標 | LUT4 / FF |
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

## Pinzilla ─ SPIで最大85本のGPIOを扱う

対象は **dsPIC33AK512MPS512、TQFP128**。入力だけなら `sense85` から始めてください。RF7は種類によって役割が変わります。切替時はリセットし、配線を確認してください。

| 目的 | ファーム | 本数 | RF7 |
|---|---|---:|---|
| 入力専用、DMAで読み出す | [sense85](DUPLEX.md) | 85 | Low固定 |
| 入出力、DMAで方向と値を順に更新 | [duplex85](DUPLEX.md) | 85 | 照合後に24パルス |
| 入出力、CPUで指定ビットだけ更新 | [full](LAB.md#pinzilla--dspic33ak512mps512-tqfp128-only) | 64 / 80 / 85 | Highで禁止 |
| 出力専用、外部信号で更新 | [raw](LAB.md#pinzilla--dspic33ak512mps512-tqfp128-only) | 64 / 80 / 82 | 立上りで確定 |
| 出力専用、受信完了時に更新 | [stream](VALIDATION.md#pinzilla-stream) | 64 / 80 / 82 | Low固定 |

**入力がいつの値か** ─ `sense85` と `duplex85` は前フレーム末尾の値を返します。初回は無効です。`full` は今回のCS選択時に読みます。いずれもポートを順に読むため、全端子の同時サンプルにはなりません。

DMA版は不正フレームをデバイス側で拒否できません。転送が崩れたら出力を物理的に隔離し、両端をリセットしてください。

<details>
<summary>full版で出力を変えずに読む方法</summary>

モード0、MSB先頭で `A5` に続けてマスク、方向、データを各Nビット、すべてゼロで送ります。外部信号を接続する前に対象ピンを入力にしてください。方向変更時はマスクを1にして、入力なら方向0、出力なら方向1を指定します。

| パターン表示のみ | SCK数 | 最初のNビット |
|---|---:|---|
| `python3 bench_io.py full 64 0 0 0` | 200 | D63 → D0 |
| `python3 bench_io.py full 80 0 0 0` | 248 | D79 → D0 |
| `python3 bench_io.py full 85 0 0 0` | 263 | D84 → D0 |

`A5` の先頭ビットからMISOを取り込みます。出力ピンも実際の端子レベルを返します。最後のSCK立下り後にCSを戻すと更新が確定します。85本版は264クロックに丸めると拒否されます。バイト単位のホストには80本版が便利です。

</details>

<a id="feedback-loop"></a>

## PIC32CM ─ 抵抗とコンデンサで閉ループを作る

[cm3の配線と測定](LAB.md#start-with-a-real-feedback-loop)では、2個の比較器とラッチでコンデンサの充放電を切り替えます。3.3 V、10 kΩ、1 µFでの理想周期は約2.72 msです。

<details>
<summary>閾値制御とピーク電流制限のシミュレーション波形</summary>

![上段はヒステリシス制御、下段はピーク電流制限](feedback.svg)

青は模擬負荷からのフィードバック、緑は出力、赤は閾値。横軸はクロック数です。下段では次のサンプルまでの間に電流が閾値を超えます。

</details>

## 検証とビルド

| 目的 | 手順 |
|---|---|
| 実機を使わず85本のDMA処理を検査 | Linux、GCC、UBSan、Python 3.10以上で `python3 -B duplex_test.py` |
| sense85とduplex85をビルド | [専用のビルドと64語の通信手順](DUPLEX.md#build-without-programming) |
| 通常25本と起動実験3本をビルド | [環境設定](BENCH.md)と[実機用ビルド](LAB.md#build-and-identify-the-image) |
| CPUの動作と試験の限界を確認 | [逆アセンブル結果](VALIDATION.md#inspect-a-build)と[起動実験](VALIDATION.md#experimental-automatic-startup) |
| ロジアナの記録を判定 | [Logic 2のチャンネル順とCSV検査](VALIDATION.md#test-an-existing-capture) |

<details>
<summary>10回路の回帰試験を実行する</summary>

Linux、Python 3.10以上、Verilator、C++20コンパイラ、Make、ABC付きYosysを使います。

```sh
sha256sum -c SHA256SUMS
python3 verify.py
python3 mutation.py
sh check.sh
```

[verify.py](verify.py) はモデルの合成、シミュレーション、時間範囲を限定した形式検証を行います。[mutation.py](mutation.py) は5種類の故障を検出できるか確認します。[check.sh](check.sh) は[旧SPIブリッジ](CONTRACT.md)用です。

</details>

## ライセンス

ソースはレビュー用に公開しています。オープンソースライセンスは付与していません。
