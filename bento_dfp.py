import os,re
s=open(os.environ['D']+'/../atdf/dsPIC33AK512MPS512.atdf').read()
groups={n:{int(k,0):v for k,v in re.findall('<value value="([^"]+)" .*?caption="([^"]*)"',t)} for n,t in re.findall('<value-group name="([^"]+)">(.*?)</value-group>',s,re.S)}
from pathlib import Path
assert __debug__
root=Path(__file__).resolve().parent
for i in range(1,7):
    for j,sig in enumerate('ADF',1):
        assert groups[f'CLC_CLC{i}SEL__DS{j}'][4]=='CLCIN'+sig
    assert groups[f'CLC_CLC{i}CON__MODE'][2]=='4-input AND'
src=(root/'logic.c').read_text()
for pin,sig in enumerate('ADF',65):assert f'_CLCIN{sig}R={pin}' in src
assert groups['AD_CH_CON1__TRG1SRC'][31]=='ADTRG31'
assert groups['AD_CH_CON1__ACCNUM'][1].startswith('16 samples')
dma=groups['DMA_SEL__CHSEL']
for i,v in [(1,'INT1'),(2,'INT2'),(6,'SPI1 RX'),(89,'DMA0')]:assert dma[i]==v
io=(root/'io.c').read_text()
for i,irq in enumerate([47,53,59,65,72],1):
    assert dma[irq]==f'ADC{i} Done CH0' and f'CH({i+1},{irq},&AD{i}CH0DATA' in io
edc=(Path(os.environ['D']).parent/'edc/DSPIC33AK512MPS512.PIC').read_text()
pins=[set(re.findall(r'VirtualPin edc:name="([^"]+)"',p)) for p in re.findall('<edc:Pin>(.*?)</edc:Pin>',edc,re.S)]
used=[]
for a,c,p in re.findall(r'INPUT\((\d+),(\d+),(\d+)\)',io):
    pad,=[x for group in pins if f'AD{a}AN{p}' in group for x in group if re.fullmatch('R[A-H][0-9]+',x)]
    used.append(pad)
    print(a,c,pad)
assert len(set(used))==len(used)==26
assert set(used)=={p for group in pins if any(re.fullmatch('AD[1-5]AN[0-9]+',x) for x in group) for p in group if re.fullmatch('R[A-H][0-9]+',p)}
print('26 distinct ADC pads, DMA selectors and CLC A/D/F checked')
