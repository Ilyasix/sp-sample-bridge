"""Prepare a 10 Hz MPU clock disconnect test with the coupler chip."""
import json
from pathlib import Path

d=json.loads(Path('diagram.json').read_text())
assert not any(p['id']=='gen' for p in d['parts'])
d['parts'].append(dict(type='chip-coupler',id='gen',top=-140,left=-120,attrs={}))
next(p for p in d['parts'] if p['id']=='rate')['attrs']['value']='512'
next(p for p in d['parts'] if p['id']=='la')['attrs']['channelNames']='LED,MARK,SAMPLE,STORE,DUMP,CMD,CUT,IMU'
for wire in d['connections']:
    if wire[1]=='imu:SCL':wire[0]='gen:OUT'
    if wire[1]=='la:D6':wire[0]='gen:CUT'
d['connections']+=[['nucleo:PB8','gen:SCL','green',[]],['nucleo:PA1','gen:MARK','blue',[]]]
Path('diagram.json').write_text(json.dumps(d,indent=2,ensure_ascii=False)+'\n')
with open('wokwi.toml','a') as f:
    f.write('\n[[chip]]\nname = "coupler"\nbinary = "coupler.chip.wasm"\n')
