"""Prepare one run from the default SampleBridge diagram and firmware."""
import json
from pathlib import Path
import sys

inputs={
    'S1':(0,0,402000),
    'S2':(2,512,3601500),
    'rehearsal':(2,512,185000),
    'hold':(3,1023,43000),
    'S3':(3,1023,114000),
    'merge':(1,1023,34000),
    'edge':(1,1023,36500),
    'rate':(4,512,93500),
    'fault':(4,512,94000),
    'reset':(0,512,5000),
    'sweep':(1,1023,40500),
    'flood':(3,1023,40500)
}

def prepare(name, document):
    mode,rate,duration=inputs[name]
    assert not any(p['id']=='gen' for p in document['parts'])
    next(p for p in document['parts'] if p['id']=='rate')['attrs']['value']=str(rate)
    wires=document['connections']
    if name=='hold':
        next(p for p in document['parts'] if p['id']=='la')['attrs']['channelNames']='LED,MARK,SAMPLE,STORE,DUMP,CMD,TX,IMU'
        next(c for c in wires if c[1]=='la:D6')[0]='nucleo:PA2'
    if mode==2:
        wires[:]=[c for c in wires if c[1] not in ['la:D2','la:D5','la:D6','la:D7']]
    if mode==4:
        wires[:]=[c for c in wires if c[1]!='rate:SIG']
        wires.extend([['nucleo:PA0','gen:RATE','purple',[]],['nucleo:PB9','gen:FAULT','green',[]]])
    if name=='rate':
        wires[:]=[c for c in wires if c[1]!='gen:FAULT']
    if mode:
        document['parts'].append({'type':'chip-stimulus','id':'gen','top':-150,'left':-100,
                                  'attrs':{'mode':str(mode)}})
        wires.extend([['nucleo:PA1','gen:KEY','blue',[]],['nucleo:PB2','gen:BUSY','gray',[]]])
    return duration,mode

if __name__=='__main__':
    name=sys.argv[1]
    path=Path('diagram.json')
    cfg=Path('wokwi.toml')
    data=json.loads(path.read_text())
    duration,mode=prepare(name,data)
    assert '[[chip]]' not in cfg.read_text()
    path.write_text(json.dumps(data,indent=2,ensure_ascii=False)+'\n')
    if mode:
        with cfg.open('a') as f:f.write('\n[[chip]]\nname = "stimulus"\nbinary = "stimulus.chip.wasm"\n')
    if name=='rate':cfg.write_text(cfg.read_text().replace('stimulus.chip.wasm','rate.chip.wasm'))
    if name=='hold':cfg.write_text(cfg.read_text().replace('stimulus.chip.wasm','hold.chip.wasm'))
    print(f'python3 -B tools/partner.py {name} {duration} run/{name}')
