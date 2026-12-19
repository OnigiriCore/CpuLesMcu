"""Refresh the offline simulator in place from Yosys JSON. No eval of HDL."""
import json
import sys
from pathlib import Path

project = json.loads(Path('PhotoFinish.clb').read_text())
rtl, diagram = project['documentModels']
assert project['device'] == 'PIC18F56Q35'
assert rtl['text'] == Path('PhotoFinish.v').read_text()
graph = diagram['data']
nodes = {p['key']: p for p in graph['nodeDataArray']}
ports = {n['portname']: n for n in nodes.values() if 'portname' in n}
links = graph['linkDataArray']
assert len(links) == len(ports) == 16
for k, pin in enumerate(['clear', 'step'] + list('d'+str(i) for i in range(6))):
    node = ports[f'CLBIN{k}PPS']
    assert node['settings']['inputmodifier'] == 'sync'
    assert any(x['from']==node['key'] and x['to']==1 and x['toPort']==pin for x in links)
for k, pin in enumerate(['q'+str(i) for i in range(6)] + ['ready','first']):
    node = ports[f'CLBOUTL{k}']
    assert node['settings']['outputmodifier'] == 'async'
    assert any(x['from']==1 and x['to']==node['key'] and x['fromPort']==pin for x in links)
print('Embedded RTL and 16 connections match')
if len(sys.argv)==1:
    sys.exit(0)

net = json.loads(Path(sys.argv[1]).read_text())['modules']['PhotoFinish']
def port(name):
    return net['ports'][name]['bits'][0]

gates, regs = {}, []
for cell in net['cells'].values():
    kind = cell['type'][2:-1]
    p = {name: bits[0] for name,bits in cell['connections'].items()}
    if 'Q' in p:
        assert kind in ('DFF_P','DFFE_PP','SDFFE_PP0P') and p['C']==port('CLK')
        regs.append([p['Q'],p['D'],p.get('E',1),p.get('R',0)])
    else:
        assert kind in ('AND','OR','XOR','NOT','MUX')
        gates[p['Y']] = [kind,p['Y'],p['A'],p.get('B',0),p.get('S',0)]

order = []
while gates:
    for y, gate in list(gates.items()):
        if not any(i in gates for i in gate[2:]):
            order.append(gates.pop(y))
            break
    else:
        raise ValueError('combinational loop')
data = dict(inputs=[port(n) for n in ['clear','step']+[f'd{i}' for i in range(6)]],
            outputs=[port(n) for n in [f'q{i}' for i in range(6)]+['ready','first']],
            gates=order, regs=regs)
html = Path('PhotoFinish.html')
before, rest = html.read_text().split('const net = ')
_, after = rest.split('; // net end')
html.write_text(before+'const net = '+json.dumps(data,separators=(',',':'))+'; // net end'+after)
