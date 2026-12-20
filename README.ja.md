<img align="right" src="onigiri-icon.svg" width="80" alt="">

# CpuLesMcu

[English](README.md)

**CPUが休んでいる間、マイコンだけで何ができる？** 通信、計測、制御をPICやdsPICの周辺回路に任せる実験集です。初期化にCPUを使う構成もあります。

## Peripheral Bento · Menu

[目的別索引](#index) · [追加レシピ](#special) · [配線・速度・ビルド](BENTO.md) · [検証範囲](#tests)

まずはブラウザだけで [Logic Bento](#photo) を試せます。色は用途、数字は設計値です。実機未検証。

![GPIO · PWM · ADC · UART · Logic · MVIO](bento.ja.svg)

| Menu | Ingredients · MCU | できること |
|---|---|---|
| [GPIO Bento 85](#gpio) | dsPIC33AK | GPIO 85本を入出力で共用 |
| [Mixed Bento](#swiss) | PIC18F56Q35 | SPI 16バイトでGPIOとPWMを更新 |
| [PWM Bento 37](axis.c) | PIC18F56Q35 | 37出力を250 Hzで反復。256段階で表更新は毎秒7.52回 |
| [ADC Bento 28](axis.c) | PIC18F56Q35 | 28入力を順に計測。各10 bit、29.76 S/s |
| [UART Bento](routes.c) | PIC32CM | SPIから115.2 kbaudで送信。受信なし |
| [Logic Bento](#photo) | PIC18F56Q35 | 6入力の同着と続く3サンプルを記録 |
| [MVIO Bento 12](bento_mvio.c) | PIC18F56Q35 | 12本をレベル変換。例は往路8本、復路4本で固定 |
| [ADC MVIO Bento](axis.c) | PIC18F56Q35 | 1.8 VのSPIから3.3 V側の28入力とVDDIO2を読む |

PWMの表更新とADCの取得速度は、SPI 100 kHzで待ち時間を含めた試算です。

<a id="special"></a>

## 何を増やしたい？

<details>
<summary>追加20構成を6軸で見る</summary>

![Peripheral Bento](specials.ja.svg)

</details>

AK = dsPIC33AK512MPS512 · CM = PIC32CM1216MC00048 · Q35 = PIC18F56Q35

AKは今回リンク済み。CM・Q35は現版の再ビルド待ち。各行は別ビルド。

| Menu | MCU | APP / flag | 用途と制約 |
|---|---|---|---|
| [ADC Max](io.c) | AK | 5 | 26端子、5基の結果レジスタを読む。SPIなし |
| [ADC Sync / Turbo](io.c) | AK | 3 | 5入力共通トリガー。SPI 24 B、12 bit |
| [ADC Filter](io.c) | AK | 4 | 16回の積算による14 bit形式、実効分解能は未測定 |
| [GPIO Turbo](io.c) | AK | 2 | 入力専用73本、28 B |
| [GPIO Snapshot](io.c) | AK | 1 | 85本、156 B。各ポートは順次取得 |
| [GPIO Change](routes.c) | CM | 9 | PA16両エッジでPA07をセット。PA17立上りで解除 |
| [Clock](bench.c) | AK | 4 | 基準周期を1024エッジ記録。自動追従なし |
| [Capture](bench.c) | AK | 2 / 5 | RF7の幅またはRF7→RF6位相差。DMA遅延あり |
| [Capture ×4](events.c) | CM | 5 | PA16〜19で4本の周期と幅を取得 |
| [Trigger](events.c) | CM | 6 | PA02が2047超で16点リング停止を予約。停止位置は遅延依存 |
| [Encoder](bench.c) | AK | 1 | RE0〜7を2本ずつ4軸に割当。Z相なし |
| [DAC](routes.c) | CM | 3 | PA02に10 bit、SPI 2 B、最大予算85.91更新/s |
| [Safety](limit.c) | AK | 2 | 8出力に遮断要求。復帰はリセット。安全保証なし |
| [Lease](bento_lease.c) | Q35 | BENTO_LEASE | RA0の生存信号で許可を8本に複製 |
| [Sequence](routes.c) | CM | 7 | 36本を10 msごとに順送り。ポート境界にずれあり |
| [Servo](events.c) | CM | 3 | PA04→比較器2個→PA07。ヒステリシス制御 |
| [Pulse limit](limit.c) | AK | 4 | 周期途中にパルスを打ち切る。位置制御なし |
| [Scope](bench.c) | AK | 3 | RF7でRE0〜7を1024回収録。RAMから回収 |
| [Motor](logic.c) | AK | 7 | Hall 6状態の内部論理のみ。端子出力・駆動なし |
| [Bridge](routes.c) | CM | 4 | SPI→UART送信専用。115.2 kbaud、投入予算92.25 B/s |
| [Filter](logic.c) | AK | 6 | RE0〜2の同時多数決。時間平均とは別 |
| [ADC Burst](bento_mvio.c) | Q35 | BURST | 28入力＋電源、各64点。1 ms間隔なら各34.48 S/s。RD0完了通知 |
| [ADC Pair](routes.c) | CM | 6 | 12 bit × 2、各1 kS/s × 2048点。RAMへ記録 |

<a id="index"></a>

## 目的別の索引

| やりたいこと | 読む章 | 用意するもの |
|---|---|---|
| 入力の同着を見分ける | [1 · Logic Bento](#photo) | ブラウザだけ |
| SPIでGPIOとPWMを一括更新 | [2 · Mixed Bento](#swiss) | Q35 / dsPIC33CK / AK |
| SPIで最大85本を読み書き | [3 · GPIO Bento 85](#gpio) | dsPIC33AKのTQFP128版 |
| 2つの閾値で出力を安定させる | [4 · 閉ループ制御](#feedback-loop) | PIC32CM、抵抗、コンデンサ |
| 故障解除後の再起動を防ぐ | [5 · インターロック](#quickstart) | LinuxとGCC |
| 手持ちのマイコンで回路を選ぶ | [6 · 10回路の一覧](#circuits) | モデル生成にはPython |
| 証明・ビルド・実測の範囲を知る | [7 · 検証とビルド](#tests) | 試験ごとに記載 |
| 再利用の条件を確認する | [8 · ライセンス](#license) | レビュー用に公開 |

**配線する前に**　全機種とも実機での自律動作は未確認です。[試験条件](LAB.md)を読み、モータ、ゲートドライバ、電力段、負荷を切り離してください。

<a id="photo"></a>

## 1. Logic Bento (PhotoFinish) ─ どの入力が最初に反応した？

同じクロックで反応した入力を、割り込みの処理順に左右されずに見分けられます。PIC18F56Q35の構成可能なロジックブロック（CLB）が、最初のHighから4クロック分、6入力をまとめて記録します。

![D0とD3が同着。次がD1、全入力Lowを挟んでD5が反応する例](PhotoFinish.svg)

**[ブラウザで試す](PhotoFinish.html)** ─ GitHubで「Download raw file」を選び、保存したHTMLを開いて **STEP** を押すと、同着の `09` から `02 → 00 → 20` と進みます。緑のマスを変えて「記録」を押すと自分のパターンも試せます。

[公式ツール用の回路](PhotoFinish.clb) · [Verilog](PhotoFinish.v) · [配線と検証結果](PhotoFinish.md) · [別の研究例・2ch UART](Q35.md)

<a id="swiss"></a>

## 2. Mixed Bento (Swiss) ─ SPIでGPIOとPWMをまとめて動かす

マイコンを替えても、ホストは同じ16バイトを送れます。初期化後はフレームごとの割り込み処理が不要な設計です。入力も読みたい場合は、通信形式が異なる[Pinzilla](#gpio)を選んでください。

| 対象 | GPIO出力 | PWM出力 | 選ぶ理由 |
|---|---:|---:|---|
| [PIC18F56Q35 DMA版](swiss_native.c) | 16 | 4 | CLBの合成データなしでビルドできる |
| [PIC18F56Q35 SwissWide](SwissWide.clb) | 9 | 2 × 8ビット | CLBで受信からPWM生成まで追える |
| [dsPIC33CK256MP508](swiss_dsc.c) | 16 | 2 | CKで2本のPWMを使える |
| [dsPIC33AK512MPS512](swiss_dsc.c) | 16 | 6 | PWMを最も多く使える |

**PCで試す**　`python3 swiss.py 0x25 0x4000 0xc000` で、GPIOの0、2、5をHigh、PWMを約25%と75%にする送信データを表示できます。[期待値・配線・ビルド手順](Swiss.md)

DMA版は3機種ともリンク済みです。SwissWideは公式配置配線を通過し、専用の合成結果の取得待ちです。通信が止まっても出力は保持され得ます。通信エラー後は必ずリセットしてください。

[索引に戻る](#index)

<a id="gpio"></a>

## 3. GPIO Bento 85 (Pinzilla) ─ 最大85本の端子を読み書きする

入力の監視、方向の切り替え、外部信号に合わせた出力更新を選べます。バイト単位でしか送れないホストから一部の端子だけを書き換えるなら、80本版の `full` が便利です。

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

[索引に戻る](#index)

<a id="feedback-loop"></a>

## 4. PIC32CM ─ 2つの閾値で充放電を制御する

上限で充電を止め、下限で再開します。途中では出力を保持するので、電圧が閾値付近で揺れても切り替えを繰り返しにくくなります。

[cm3の配線と測定](LAB.md#start-with-a-real-feedback-loop)では、2個の比較器とラッチでコンデンサの充放電を切り替えます。3.3 V、10 kΩ、1 µFでの理想周期は約2.72 msです。

<details>
<summary>閾値制御とピーク電流制限のシミュレーション波形</summary>

![上段はヒステリシス制御、下段はピーク電流制限](feedback.svg)

青は模擬負荷からのフィードバック、緑は出力、赤は閾値。横軸はクロック数です。下段では次のサンプルまでの間に電流が閾値を超えます。

</details>

<a id="quickstart"></a>

## 5. Q35 ─ 故障を解除しただけで出力が戻らないか？

LinuxとGCCで、要求・許可・故障の3入力を5ステップ変化させます。故障を解除しても、要求を入れ直すまで出力が復帰しないことを確認します。

```sh
git clone https://github.com/OnigiriCore/CpuLesMcu.git
cd CpuLesMcu
cc -std=c11 -O2 -Wall -Wextra -Werror -DFEEDBACK=39 -DPIN_WIDTH=85 logic_test.c -o /tmp/q35-test
/tmp/q35-test --interlock
```

成功時は `PASS 32768 interlock histories, CLC feedback 39` と表示されます。[実装](tiny_lab.c)の論理設定表をPCで検査します。PhotoFinishとは別の実験です。

通信断への対策を試すなら[ハートビート試験](LAB.md#pic-logic-tests)へ。信号が途絶えたとき、Q35の8出力をまとめて停止する構成です。

<a id="circuits"></a>

## 6. 10回路と対応ファーム

用途で回路を絞り、右端の列で手持ちのマイコンに対応するか確認できます。表の下では、CPUの介入をどこまで減らせる設計かを比較し、基板なしで回路モデルを生成できます。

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

[索引に戻る](#index)

<a id="tests"></a>

## 7. 検証とビルド

論理の動作はモデル試験、CPUが実行する処理は逆アセンブル、端子のタイミングは実測波形で確認します。ビルドの成功だけでは、実機のタイミングやCPUの停止は確認できません。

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

<a id="license"></a>

## 8. ライセンス

ソースはレビュー用に公開しています。オープンソースライセンスは付与していません。

[索引に戻る](#index)
