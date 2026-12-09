"""Check a full UART session and compare against the logic analyzer on MCU time."""
from collections import Counter, defaultdict
from bisect import bisect_right
from pathlib import Path
import binascii
import hashlib
import json
import math
import struct
import sys
from partner import checksum

def dist(series):
    if not series:return None
    seq=sorted(series)
    return dict(n=len(seq),min=seq[0],mean=round(sum(seq)/len(seq),3),max=seq[-1],p99=seq[math.ceil(.99*len(seq))-1])

def trace(path):
    pins,states,intervals={}, {},defaultdict(list)
    for row in path.read_text().splitlines():
        if row.startswith('$var'):
            _,_,_,key,name,_=row.split()
            pins[key]=name
        elif row.startswith('#'):ns=int(row[1:])
        elif len(row)==2 and row[0] in '01':
            tag=pins[row[1]]
            if states.get(tag)!=row[0]:
                intervals[tag].append((ns/1000,int(row[0])))
                states[tag]=row[0]
    return intervals

def windows(events):
    return [(a,b) for (a,x),(b,y) in zip(events,events[1:]) if x==1 and y==0]

def decode_image(rows):
    data={}
    for i,words in rows.items():
        assert sorted(words)==list(range(16))
        record=struct.pack('<16I',*(words[k] for k in range(16)))
        assert words[0]==0x53424a31 and words[14]==0x554c4253
        assert binascii.crc_hqx(record[:60],0xffff)==words[15]
        assert words[2]==sum(words[k] for k in (3,4,5,13))
        data[i]=record
    return data

def process(folder,case):
    raw=(folder/'uart.raw').read_bytes()
    assert raw.endswith(b'\n')
    events=Counter()
    stats,live,first={}, {}, {}
    shots=defaultdict(dict)
    pulse,marks,acks,delays,outs,measure,errors=[],[],[],[],[],[],[]
    resets=[];io=[];mem=[];tries=[];faults=[];saves=[];valid_crc=0
    last=seq=pending=merge=0
    held=False
    attempts=[]; replies=[]; admitted=[]; rejected=[]; timed_out=[]; at_stats=None
    for idx,line in enumerate(raw.decode('ascii').splitlines(),1):
        p=line.split()
        if not p:continue
        kind=p.pop(0)
        events[kind]+=1
        if kind=='BOOT':
            boot=p
            continue
        if kind=='STAT':
            if at_stats is None:at_stats=[seq,len(acks),len(outs),events['FULL'],len(live)]
            stats[p[0]]=dict(zip('n min_us avg_us max_us jmin_us jmax_us miss gaps'.split(),map(int,p[1:])))
            continue
        if kind in ('TASKS','STACK','QSTAT','TRACE','RT','TASK','Q','CPU'):continue
        a=list(map(int,p))
        if kind=='LOAD':duration,work,stack,ore,overflow,peak,txerr=a
        elif kind=='FIRST':first_z=a
        elif kind=='D':
            n,stamp,mg,flag,crc,attempt,now=a
            assert checksum(a)==crc and checksum([n,stamp,mg^1,flag])!=crc,(idx,a)
            assert 980<=mg<=1020
            valid_crc+=1
            attempts.append(n)
            if attempt==1:
                assert n==seq+1 and n not in live and not held,(idx,a)
                assert flag==pending,(idx,a,pending)
                pending=0
                seq=n;first[n]=now;admitted.append(n)
                measure.append(stamp)
            else:
                old=live[n]
                assert old[:5]==a[:5] and attempt==old[5]+1 and attempt<=3
                delays.append(now-old[6])
            live[n]=a
            assert len(live)<=3
        elif kind=='FULL':
            assert a[0]==seq+1 and len(live)==3 and not held
            seq=a[0];rejected.append(seq);measure.append(a[1])
        elif kind in ('OK','TIMEOUT'):
            n,now,ms=a
            old=live.pop(n)
            if kind=='OK':
                assert now-first[n]==ms
                acks.append(ms);replies.append(n)
            else:
                assert old[5]==3
                timed_out.append(n);outs.append(now-old[6])
        elif kind in ('STRAY','DUP'):
            assert a[0] not in live
            replies.append(a[0])
        elif kind=='H':
            assert len(a)==21
            if a[1:7]!=[seq,events['OK'],events['TIMEOUT'],events['FULL'],len(live),len(delays)]:
                errors.append([idx,a])
            assert a[1]==sum(a[2:6])
            assert a[8:12]==[events['DUP'],events['STRAY'],len(marks),merge]
            assert a[0]>=last
            last=a[0];pulse.append(a[0])
            io.append(a)
        elif kind=='MARK':
            marks.append(a[0]);merge+=pending;pending=1
            assert a[1:]==[len(marks),merge]
        elif kind=='PAUSED':held=True
        elif kind=='RESUMED':held=False
        elif kind in ('FAULT','RECOVER'):faults.append([kind]+a)
        elif kind=='SAVE':saves.append(a)
        elif kind=='WORD':shots[a[0]][a[1]]=a[2]
        elif kind=='ROW':
            assert a[1] in (0,1) and 0<=a[0]<32
            if a[1]:mem.append(a)
        elif kind not in ('ERR','END'):raise ValueError((idx,kind,a))
    image=decode_image(shots)
    assert events['BOOT']==1 and events['LOAD']==1 and not errors
    assert seq==len(acks)+events['FULL']+len(outs)+len(live)
    assert events['D']==len(first)+len(delays)
    gaps=[b-a for a,b in zip(pulse,pulse[1:])]
    elapsed=pulse[-1]-pulse[0]
    v=trace(folder/'trace.vcd')
    widths={pin:dist([round(b-a,3) for a,b in windows(e)]) for pin,e in v.items()}
    falls=[a for a,b in v['MARK'] if not b and a>10000]
    led=[a for a,b in v['LED'] if a>10000]
    pairs=[]
    for b in led:
        index=bisect_right(falls,b)-1
        assert index>=0 and (not pairs or pairs[-1][0]<falls[index])
        pairs.append((falls[index],b))
    response=[round(b-a,3) for a,b in pairs]
    overlap=[(a,b,c,d) for a,b in windows(v['DUMP']) for c,d in pairs if a<c<b]
    pressed=sum(a<c<b for a,b in windows(v['DUMP']) for c in falls)
    stages=[b-a for a,b in zip(measure,measure[1:])]
    op=[round((measured-us),3) for measured,us in zip(led,marks)]
    result=dict(scenario=case,boot=boot,first_z=first_z,events=events,elapsed_ms=elapsed,heartbeat_ms=dist(gaps),
        fw=(folder/'firmware.sha256').read_text().split()[0],sample_spacing_ms=dist(stages),
        confirmed_ms=dist(acks),retry_ms=dist(delays),timeout_ms=dist(outs),stats=stats,
        fails=dict(retry=sum(not 180<=x<=195 for x in delays+outs),reaction=sum(x>50000 for x in response)),
        max_ack_us=max(h[18] for h in io),max_cmd_us=max(h[17] for h in io),
        duration_us=duration,work_us=work,load_pct=round(work*100/duration,4),msp_B=stack,
        ore=ore,overflow=overflow,rxpeak=peak,txerr=txerr,crc_verified=valid_crc,last=io[-1],
        balance=[seq,len(acks),len(outs),events['FULL'],len(live)],faults=faults,
        journal=mem,verified_records=len(image),save_us=dist([a[2] for a in saves]),return_codes=[a[0] for a in saves],
        width_us=widths,reaction_us=dist(response),stimuli=len(falls),led_edges=len(led),within_dump=pressed,responded_in_test=len(overlap),missed_presses=len(falls)-len(led),vcd_minus_log_us=dist(op),
        sha256={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in folder.iterdir()
                if p.suffix in ('.vcd','.raw','.jsonl','.toml','.sha256') or p.name=='diagram.json'})
    if v['ADC']:result['adc_first_us']=windows(v['ADC'])[0][1]
    if overlap:
        result['example_us']=max(overlap,key=lambda e:e[3]-e[2])
    if case in ('S2','rehearsal'):
        assert elapsed >= (3600000 if case=='S2' else 180000)
        assert max(gaps)<1200 and not (ore or overflow or txerr)
        assert len(falls)==len(led)==len(marks)>=6
        assert len(saves)==len(image)>0 and len(stats)>=8
        assert all(a[0]==j for j,a in enumerate(saves))
        # FULL consumes a number but emits no D. Verify every number,
        # including these omissions, independently against the ACK sender.
        assert sorted(admitted+rejected)==list(range(1,seq+1))
        commands=[json.loads(r)[1] for r in (folder/'commands.jsonl').read_text().splitlines()]
        sent_ack=[int(c.split()[1]) for c in commands if c.startswith('ACK ')]
        assert attempts==sent_ack
        assert replies==sent_ack[:len(replies)]
        assert set(sent_ack[len(replies):]).issubset(live)
        assert events['FAULT']==0 and at_stats and at_stats[0]==sum(at_stats[1:])
        result.update(at_stats=at_stats,ack_commands=len(sent_ack),ack_results=len(replies),
                      full_ids=rejected,timeout_ids=timed_out,
                      lossless=not rejected and not timed_out)
        assert first_z[1:]==[104,1000] and all(h[16]==10 for h in io)
    if case in ('sweep','flood'):
        result['bursts']={}
        for i,size in enumerate((1,4,8,16,40,80)):
            sample=[h for h in io if (1+i*6)*1000<h[0]<=(7+i*6)*1000]
            if sample:
                result['bursts'][size]=dict(last=sample[-1][0],responses=len(sample),
                    cumulative_ore=sample[-1][12],cumulative_drops=sample[-1][13],
                    max_cmd_us=sample[-1][17],max_ack_us=sample[-1][18])
    result['validated']=True
    return result

if __name__=='__main__':
    directory=Path(sys.argv[1]);scenario=sys.argv[2] if len(sys.argv)>2 else directory.name
    result=process(directory,scenario)
    (directory/(scenario+'.result.json')).write_text(json.dumps(result,indent=2)+'\n')
    print(scenario,result['elapsed_ms'],result['balance'],result['reaction_us'],result['load_pct'])
