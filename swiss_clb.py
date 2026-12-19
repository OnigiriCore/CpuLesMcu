"""Link and verify a locally exported Q35 firmware-mode clbBitstream.S.
Only the 418 plain DW values are imported. No archive code is executed.
Selecting the matching synthesis project is the caller's responsibility.
"""
import hashlib, os, re, subprocess, sys, tempfile, zipfile
from pathlib import Path

def words(path):
    if zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as z:
            files=[f for f in z.infolist() if Path(f.filename).name.lower()=="clbbitstream.s"]
            if len(files)!=1 or files[0].file_size>200000:
                raise ValueError("Expected one clbBitstream.S")
            data=z.read(files[0])
    else:
        data=path.read_bytes()
    text=data.decode('latin1')
    body=text.split('_start_clb_config:')[1].split('_end_clb_config:')
    if len(body)!=2:
        raise ValueError("Missing or duplicate end marker")
    result=[]
    for line in body[0].splitlines():
        line=line.split(';')[0].strip()
        if not line: continue
        m=re.fullmatch(r'DW\s+0x([\da-f]{1,4})',line,re.I)
        if not m: raise ValueError("Expected plain DW words")
        result.append(int(m[1],16))
    if len(result)!=418 or len(set(result))<2:
        raise ValueError("Expected 418 firmware-mode Q35 words")
    return result

def read_hex(path):
    base=0
    mem={}
    for row in path.read_text().splitlines():
        record=bytes.fromhex(row.removeprefix(':'))
        if not row.startswith(':') or len(record)!=record[0]+5 or sum(record)%256:
            raise ValueError("Invalid Intel HEX")
        addr=int.from_bytes(record[1:3],'big')
        typ=record[3]
        payload=record[4:-1]
        if typ==4: base=int.from_bytes(payload,'big')<<16
        elif typ==0:
            for i,b in enumerate(payload):
                key=base+addr+i
                if key in mem: raise ValueError("Duplicate address")
                mem[key]=b
        elif typ==1: return mem
        else: raise ValueError("Unexpected record")
    raise ValueError("Missing EOF")

def build(name, image, out):
    if name not in ('Swiss','SwissWide','SwissCheck'):
        raise ValueError("Select Swiss, SwissWide or SwissCheck")
    data=words(image)
    src=Path(__file__).resolve().parent
    out.mkdir()
    tool=Path(os.environ['XC8_ROOT'])/'bin'/'xc8-cc'
    pack=Path(os.environ['PIC18F_Q_DFP_ROOT'])/'xc8'
    opt=['-DSWISS_WIDE'] if name=='SwissWide' else []
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        d=Path(tmp)
        (d/'image.S').write_text('#include <xc.inc>\nGLOBAL _start_clb_config\nGLOBAL _end_clb_config\n'
            'PSECT clb_config,global,class=CONST,delta=1,noexec,keep,reloc=100h\n_start_clb_config:\n'
            +''.join(f' DW 0x{x:04X}\n' for x in data)+'_end_clb_config:\n')
        subprocess.run([tool,'-mcpu=18F56Q35','-mdfp='+str(pack),'-O1','-DLOGIC_FIXTURE',
            '-DSWISS_IMAGE',*opt,src/'swiss_q35.c',src/'swiss_scan.c','image.S',
            '-Wl,-Map=sw.map','-o','sw.elf'],cwd=d,check=True)
        mapping=(d/'sw.map').read_text()
        start,end=[int(re.search('^_'+n+r'_clb_config\s+clb_config\s+([0-9a-f]+)',mapping,re.M|re.I)[1],16)
                   for n in ('start','end')]
        mem=read_hex(d/'sw.hex')
        packed=b''.join(x.to_bytes(2,'little') for x in data)
        if start%256 or end>65536 or bytes(mem[i] for i in range(start,end))!=packed:
            raise ValueError("Image mismatch")
        if not re.search(r'^\s*sleep\b',(d/'sw.s').read_text(),re.M|re.I):
            raise ValueError("No Idle instruction")
        for ext in ('hex','map','s','elf'):
            (d/('sw.'+ext)).rename(out/(name+'.'+ext))
        print(f"Matched {len(packed)} bytes at {start:#x}, SHA256 {hashlib.sha256(packed).hexdigest()}")
        print("Build label only. Verify the project identity before using any image.")

if __name__=='__main__':
    if len(sys.argv)!=4: raise SystemExit("swiss_clb.py PROJECT export.zip NEW_DIRECTORY")
    build(sys.argv[1],Path(sys.argv[2]),Path(sys.argv[3]).resolve())
