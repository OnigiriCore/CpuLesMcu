<img align="right" src="onigiri-icon.svg" width="104" alt="CpuLesMcu">

# CpuLesMcu

**マイコンのCPUを止めたら、どこまで動かせる？**

64本のGPIOをまとめて操作する。電流の上限に達した瞬間にパルスを切る。
異常が起きる直前のデータを残す。そんな専用ICの動作を、まずPCで試せます。

[English](README.md) · [実機用ファームと試験手順](LAB.md) · [出力を有効にしない検査](BENCH.md) · [回路モデル](recipes.sv)

![閉ループのシミュレーション。上段がヒステリシス制御、下段がピーク電流制限](feedback.svg)

青が模擬負荷から戻ってきた値、緑が制御出力、赤が閾値。横軸はクロック数です。
下段では電流に相当する値が100に達すると、その周期の残りは出力を止めます。
サンプル間の増加分だけ閾値を超える様子も確認できます。実測波形はまだありません。

## まずは抵抗とコンデンサで閉ループを作る

PIC32CM1216MC00048 の PA07 と PA04 の間に 10 kΩ、PA04 と GND の間に 1 µF を接続。
cm3 では、2個の比較器とRSラッチがコンデンサの充放電を切り替えます。
3.3 V電源なら理想値は約1.083 Vで出力が上がり、約1.289 Vで下がり、1周期は約2.72 ms。
[オシロのCSVから切替電圧と周期を求める手順](LAB.md#start-with-a-real-feedback-loop)もあります。

**ベンチ用ファームは5品種・通常25本、起動データ実験3本。実機での自律動作は未確認です。**
モータ、ゲートドライバ、電力段、負荷は物理的に外し、各ピンの既存配線を確認してください。
下表は回路モデルの目標です。各ファームで省いた機能は[レシピ別の差分](LAB.md#choose-a-test)に記載しています。

## 最初の10レシピ

| 名前 | 試せること | 移植候補 |
|---|---|---|
| Pinzilla | SPIの1フレームで入力を読みながら、方向と出力をビット単位で一括更新 | AK |
| Tripwire | 異常時に8出力を遮断。再アーム信号の入れ直しを要求 | AK・CK |
| Thermostat | 2つの閾値で加熱と冷却を切り替え、範囲内では状態を保持 | CM |
| Current Keeper | 周期ごとにピーク電流を制限。上限超過中は再開しない | AK・CK |
| Pulse Catcher | 独立4入力の周期とHigh幅を取得。カウンタ飽和を通知 | AK・CM |
| Event Recorder | 最大11点の履歴、トリガ点、その後の4点を保持 | AK・CM |
| Dead Man | ハートビートの立ち上がりが8クロック途絶えると出力を停止 | Q35・CK |
| Wave Machine | 再生しながら別の波形を書き込み、周期の境界で切り替え | AK・CM |
| Pulse Translator | 4分周して2クロック遅延、3クロック幅のパルスを生成 | PIC16・Q35 |
| Tiny ASIC | 許可、要求、故障の3入力から動作許可とロック状態を生成 | PIC16 |

## 試し方

Python 3.10以降で、未使用の出力先を指定します。

```sh
python3 cook.py pinzilla /tmp/port64 --width 64
python3 cook.py thermostat /tmp/heat
python3 cook.py current_keeper /tmp/peak --part dsPIC33CK256MP508
```

生成物は単体のSystemVerilogと対象候補を記したJSONです。品種指定は候補の照合に使います。
専用周辺回路への変換や書き込みイメージ生成は未実装です。

LinuxでVerilatorとYosysを用意したら次を実行します。

```sh
sha256sum -c SHA256SUMS
python3 verify.py
python3 mutation.py
sh check.sh
```

回帰試験は10回路の動作、汎用論理合成、時間範囲を限定した形式検証、故障を注入した
コピーの検出、従来のSPI変換回路を対象にします。旧版の2バイト形式はPinzillaと別です。

## ベンチ用ファーム

[環境変数](BENCH.md)と[XC8の設定](LAB.md#build-and-identify-the-image)を確認後、Linuxで実行します。
下記はビルドと自己試験までです。書き込みは行いません。

```sh
LOGIC_FIXTURE=1 sh build_lab.sh /tmp/cpulab
(cd /tmp/cpulab && sha256sum -c images.sha256)
python3 bench_io.py test /tmp/cpulab
```

- **AK** は dsPIC33AK512MPS512 の TQFP128。CPUでマスク・方向・入力読出しを扱う full 版は64・80・85本。85本では263クロック厳守。SPIとDMAを使う raw 版は64・80・82本の固定出力専用です。stream 版はDMAの受信完了を契機に出力を更新します。**RF7は full 版の出力禁止、raw 版の書込確定、stream 版ではLow固定です。** 対応するピン表を使ってください。DMA版は不正フレームを遮断できません。転送が崩れたらリセットしてください。
- **AK・CK** は比較器からPWMを直接制限する試験用。従来の -2 版はリセットで復帰、-arm 版は故障解除後に新しい立ち上がりで再開。周期ごとの制限は入力が下がった後の周期境界で復帰する設計です。故障ラッチの出力はAKが8本、dsPIC33CK256MP508 が1本です。
- **CM** は上記の閉ループに加え、4入力計測、ADC記録、無通信停止、DAC波形、分周遅延の6系統。PA16で次の波形を予約する cm8live を含む7本。リンク済みコードをArmエミュレータで検査しました。DMA転送やイベントの実時間動作、スリープ維持は実測待ちです。
- **PIC16F13214・PIC18F56Q35** は初期化後にSLEEPするインターロック。Q35には8出力のハートビート監視もあります。CPU停止と自動ロードを指定した実験用3本は別ディレクトリに分けています。Z0の実証はまだです。

測定異常、競合、想定外の出力やリセットがあれば試験を停止し、信号を切り離してログを保存してください。

## ロジアナの波形を検査する

ビルドで合成波形を生成します。次の例では、8出力の遮断、分周器の処理中に入った余分なエッジ、記録器のRAMを検査します。

```sh
python3 saleae_check.py arm8 /tmp/cpulab/vectors/arm8.csv --tol-us 5
python3 saleae_check.py divide /tmp/cpulab/vectors/divide.csv
python3 saleae_check.py ring /tmp/cpulab/vectors/ring.bin --remaining 1
```

実測では、[チャンネル順と刺激条件](VALIDATION.md#test-an-existing-capture)どおりにLogic 2で相対秒のRaw CSVを保存し、合成ファイルを差し替えます。検査項目はモードごとに異なります。実機での自律性、タイミング、電力は別に確認してください。

動作中のCPUは、通常版25本のうち12本がNOPループ、7本がWFI、3本がSLEEP、3本がポーリングです。NOPではCPUが動き続けます。cm8live は波形変更指令で起床します。[性能試算と起動形式の前提](VALIDATION.md)を確認してください。
