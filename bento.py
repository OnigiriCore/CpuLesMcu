from math import radians,cos,sin
from pathlib import Path
D=Path(__file__).resolve().parent
labels='GPIO PWM ADC UART LOGIC MVIO'.split()
colors='#c0a0ff #ff9073 #ffd66a #4ce0ba #76baff #ff97c9'.split()
rows=[
('GPIO Bento 85','AK','0','85 pins','入出力を切り替える','Switch pin directions'),
('Mixed Bento','Q35','01','GPIO + 4 PWM','SPI 16バイトで一括制御','Drive both in 16 bytes'),
('PWM Bento 37','Q35','1','37 ch · 250 Hz','幅と位相を個別に設定','Set width and phase'),
('ADC Bento 28','Q35','2','28 ch · 10 bit','入力を順番に読み出す','Scan analog inputs'),
('UART Bento','PIC32CM','3','115.2 kbaud','SPIからUARTに送信','Send SPI bytes over TX'),
('Logic Bento','Q35','4','6 in × 4 samples','同着した入力を残す','Capture ties on first hit'),
('MVIO Bento 12','Q35','5','12 ch · 8 + 4','異電圧間で信号を渡す','Shift logic levels'),
('ADC MVIO Bento','Q35','25','28 ch + VDDIO2','1.8 V側から3.3 V側を測る','Read 3.3 V via 1.8 V SPI')]
lab=[
('ADC Max','AK','2','26 pads','外部入力を順次変換','Scan to registers'),
('ADC Sync','AK','2','5 × 12 bit','共通トリガーで取得','Share a trigger'),
('ADC Turbo','AK','2','24 B / SPI','5入力をまとめて読む','Read five results'),
('ADC Filter','AK','2','16× · 14 bit','オーバーサンプリング','Oversample each input'),
('GPIO Turbo','AK','0','73 in · 28 B','短いフレームで読む','Read six ports'),
('GPIO Snapshot','AK','0','85 in · 156 B','外部エッジで記録','Trigger a port scan'),
('GPIO Change','CM','04','1 in · 1 IRQ','入力変化を保持','Latch an input change'),
('Clock','AK','4','1,024 edges','基準周期を測る','Estimate timer rate'),
('Capture','CM','4','4 ch','周期と幅を記録','Capture period and width'),
('Trigger','CM','24','16 samples','閾値を超えたら停止','Freeze a ring buffer'),
('Encoder','AK','04','4 × A/B','回転位置を数える','Count quadrature'),
('DAC','CM','','10 bit','電圧を指定する','Set a voltage'),
('Safety','AK','14','8 PWM','遮断要求を保持','Latch a trip request'),
('Sequence','CM','0','36 pins','順に1本ずつ出力','Walk one active pin'),
('Servo','CM','4','2 thresholds','上下限で出力を制御','Switch at two limits'),
('Scope','AK','0','8 × 1,024','ロジック波形を保存','Sample eight lines'),
('Motor','AK','4','6 states','内部転流論理のみ','Internal Hall logic'),
('Bridge','CM','3','SPI → UART','片方向で送信','Transmit bytes'),
('Filter','AK','4','2 of 3','3入力で多数決','Vote on three inputs'),
('ADC Burst','Q35','25','1,856 samples','記録後にSPIで回収','Read after capture')]
for section,items in [('bento',rows),('specials',lab)]:
 for ext in ['.ja','']:
  s=['<svg xmlns="http://www.w3.org/2000/svg" width="1200" height="HEIGHT" viewBox="0 0 1200 HEIGHT"><rect width="1200" height="HEIGHT" rx="20" fill="#080f1b"/>']
  for i,(name,chip,active,val,ja,en) in enumerate(items):
   s.append(f'<g transform="translate({12+i%2*594} {12+i//2*266})"><rect width="582" height="254" rx="15" fill="#131f31"/>')
   def txt(x,y,t,size,c='#f2f6ff',a='start',w=700):
    s.append(f'<text x="{x}" y="{y}" text-anchor="{a}" fill="{c}" font-family="DejaVu Sans,Noto Sans CJK JP,sans-serif" font-size="{size}" font-weight="{w}">{t}</text>')
   def p(k,r):
    t=radians(k*60-90)
    return (137+r*cos(t),127+r*sin(t))
   def poly(pts,c,stroke):
    points=' '.join('%.2f,%.2f'%q for q in pts)
    s.append(f'<polygon points="{points}" fill="{c}" stroke="{stroke}" stroke-width="1.6"/>')
   if not active:
    txt(137,139,'DAC',36,'#ffcf86','middle')
   for r in ([83,55,27] if active else []):poly([p(k,r) for k in range(6)],'none','#394c64')
   for k,l in enumerate(labels if active else []):
    on=str(k) in active
    c=colors[k] if on else '#94a6bd'
    if on:poly([p(k,0),p(k-.5,32),p(k,83),p(k+.5,32)],c,c)
    x,y=p(k,108)
    txt(x,y+6,l,17,c,'middle')
   txt(278,48,chip,19,'#a3b5cd')
   live=chip=='AK' or section=='bento' and i in (1,5)
   tag=(('ソース' if live else '要ビルド') if ext else ('SOURCE' if live else 'BUILD TBD'))
   txt(553,48,tag,17,'#4ce0ba' if live else '#ffcf86','end')
   txt(278,98,name,30)
   txt(278,151,val,28,colors[int(active[0])] if active else "#ffcf86")
   txt(278,207,ja if ext else en,21,'#d3deee',w=400)
   s.append('</g>')
  (D/(section+ext+'.svg')).write_text('\n'.join(s+['</svg>']).replace('HEIGHT',str(16+266*(len(items)//2))))
