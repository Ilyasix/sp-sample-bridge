"""Locate the first reset without combining observations from different boots."""
import hashlib,json,re,sys
from collections import Counter
from pathlib import Path
from partner import checksum

def until_reset(folder):
    raw=(folder/'uart.raw').read_bytes()
    sessions=raw.split(b'BOOT ')
    assert b'ASSERT qf_port ' in raw and len(sessions)>=2 and not sessions[0]
    segments=[]
    for block in sessions[1:]:
        rows=block.split(b'ASSERT')[0].splitlines()
        h=[list(map(int,r.split()[1:])) for r in rows
           if r.startswith(b'H ') and len(r.split())==22 and all(x.isdigit() for x in r.split()[1:])]
        errors=re.findall(rb'ASSERT (\w+) (\d+)',block)
        segments.append(dict(last_H=h[-1] if h else [],assertions=[(mod.decode(),int(code)) for mod,code in errors]))
    prefix=sessions[1].split(b'ASSERT')[0]
    if not prefix.endswith(b'\n'):prefix=prefix.rsplit(b'\n',1)[0]
    h=[];counts=Counter();live={};attempts=0;seq=0;latest=0
    for row in prefix.splitlines()[1:]:
        words=row.split()
        if not words:continue
        kind=words[0].decode()
        counts[kind]+=1
        if kind=='H':
            a=list(map(int,words[1:]))
            assert len(a)==21 and a[1:6]==[seq,counts['OK'],counts['TIMEOUT'],counts['FULL'],len(live)]
            assert a[0]>=latest
            latest=a[0]
            h.append(a)
        if kind=='D':
            a=list(map(int,words[1:]));attempts+=1
            assert checksum(a)==a[4]
            n=a[0]
            if a[5]==1:
                assert n==seq+1 and n not in live;seq=n
            else:
                assert a[:5]==live[n][:5] and a[5]==live[n][5]+1<=3
            live[n]=a
            assert len(live)<=3
        if kind in ('OK','TIMEOUT'):
            old=live.pop(int(words[1]))
            if kind=='TIMEOUT':assert old[5]==3
        if kind=='FULL':
            seq+=1
            assert seq==int(words[1]) and len(live)==3
    assert seq==counts['OK']+counts['TIMEOUT']+counts['FULL']+len(live)
    commands=[json.loads(x) for x in (folder/'commands.jsonl').read_text().splitlines()]
    bursts=[(t,c.count('STATUS')) for t,c in commands if 'STATUS' in c]
    bins={}
    for i,k in enumerate([1,4,8,16,40,80]):
        first=(1+6*i)*1000
        a=[x for x in h if first<=x[0]<first+6000]
        if a:
            # First H of a second triggered the burst. Its counters describe the preceding burst.
            end=next((x for x in h if x[0]>=first+6000),a[-1])
            bins[k]=dict(last_ms=end[0],cumulative_ore=end[12],cumulative_drops=end[13],
                         max_cmd_us=end[17],max_ack_us=end[18],txerr=end[20])
    return dict(scenario=folder.name,validated=False,reason='queue overflow and restart' if len(sessions)>2 else 'queue overflow, no second BOOT observed',
                boots=segments,unbroken_prefix=True,prefix_crc=attempts,prefix_events=counts,
                balance=[seq,counts['OK'],counts['TIMEOUT'],counts['FULL'],len(live)],
                elapsed_ms=h[-1][0]-h[0][0],bursts=bins,commands=bursts,
                fw=(folder/'firmware.sha256').read_text().split()[0],
                sha256={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in folder.iterdir()
                        if p.suffix in ('.vcd','.raw','.sha256','.jsonl','.toml') or p.name=='diagram.json'})

if __name__=='__main__':
    for name in sys.argv[1:]:
        directory=Path(name)
        result=until_reset(directory)
        (directory/(directory.name+'.result.json')).write_text(json.dumps(result,indent=2)+'\n')
        print(directory.name,len(result['boots']),result['balance'],result['bursts'])
