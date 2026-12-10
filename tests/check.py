from pathlib import Path
import re,sys
for directory in ('App','Devices'):
    for path in (Path('firmware')/directory).glob('*.[ch]'):
        for header in re.findall(r'^\s*#\s*include\s*[<"]([^>"]+)',path.read_text(),re.M):
            if path.name=='actors.h' and header in {'qpc.h','measure.h'}:
                continue
            if '/' in header or not (header in {'stdbool.h','stdint.h','stddef.h','string.h','limits.h','stdio.h'} or (path.parent/header).is_file()):
                sys.exit(f'forbidden dependency {path}: {header}')
print('PASS layer dependencies')
p=Path('docs/captures/lab2')
data=re.findall('Data read: ([A-F0-9]{2})',(p/'i2c.decode').read_text())
assert data[:3]==['68','40','00']
assert 'imu=0 z_mg=1000' in (p/'rate1023.raw').read_text()
for case,code,hz in [('rate0',0,5),('gpio',2050,10),('rate1023',4095,20)]:
    text=(p/(case+'.raw')).read_text()
    assert 'SELF imu=0 id=68 adc=0' in text and 'nack69=1' in text
    times=[int(x) for x in re.findall(fr'READ t=(\d+) imu=0 z_mg=1000 raw={code} hz={hz} ',text)]
    assert len(times)>=30 and all(b-a==1000//hz for a,b in zip(times,times[1:]))
    assert text.count('MARK t=')==(case!='gpio')
    print('PASS',case,len(times),'samples',1000//hz,'ms')
