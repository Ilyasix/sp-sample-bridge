"""Validate isolated probes and derive task shares from the raw UART counters."""
import json
from pathlib import Path
from analyze import trace,windows,dist
import sys

def rows(root,tag):
    return [l.split()[1:] for l in (root/'uart.raw').read_text().splitlines() if l.startswith(tag+' ')]
def stats(root):
    rate,total,switches,count=map(int,rows(root,'TASKS')[-1])
    tasks=rows(root,'TASK')[-count:]
    stack=dict((n,int(value)) for n,value in rows(root,'STACK')[-count:])
    assert len(tasks)==len(stack)==count
    shares={n:[int(pr),int(t),round(100*int(t)/total,4),stack[n]] for n,pr,t,state in tasks}
    assert abs(sum(r[2] for r in shares.values())-100)<2
    rt={name:list(map(int,raw)) for name,*raw in rows(root,'RT')}
    result=dict(hz=rate,total_us=total,switches=switches,tasks=shares,rt=rt,
                non_idle_pct=round(100-shares['IDLE'][2],4))
    for name,(n,low,mean,high,acc) in rt.items():
        if high>=0x80000000:
            result[name+'_invalid']=True
        elif name in ('tick','switch'):
            result[name+'_pct']=round(100*acc/total,4)
    return result

def diagnostics(folder):
    case=lambda i:folder/f'diag{i}'/'run'
    log=lambda i:(case(i)/'uart.raw').read_text()
    results={}
    pi=[list(map(int,r)) for r in rows(case(1),'PI')]
    assert [x[0] for x in pi]==list(range(60))
    results['notify_us']=dist([r[1] for r in pi])
    results['mutex_us']=dist([r[2] for r in pi[:30]])
    results['binary_us']=dist([r[2] for r in pi[30:]])
    q=rows(case(1),'QUEUE')
    assert len(q)==30 and all(r[1:]==['4','28'] for r in q)
    results['rejected']=sum(int(r[2]) for r in q)
    blocked=rows(case(1),'STARVE')
    assert len(blocked)==30
    results['lower_stalled_us']=dist([int(r[1]) for r in blocked])
    results['idle_starved_us']=dist([int(r[2]) for r in blocked])
    results['idle_restored_us']=dist([int(r[3]) for r in blocked])
    results['hook']='OVERFLOW small' in log(2)
    results['unchecked']=log(3)
    results['heap']=log(6)
    results['irq_us']=dist([int(r[1]) for r in rows(case(4),'WAKE')])
    assert results['irq_us']['n']==40
    signals=trace(folder/'timing/run/trace.vcd')
    results['tick_vcd_us']=dist([round(b-a,3) for a,b in windows(signals['TICK'])])
    results['tick_period_us']=dist([round(b-a,3) for (a,_),(b,_) in zip(windows(signals['TICK']),windows(signals['TICK'])[1:])])
    return results

if __name__=='__main__':
    base=Path(sys.argv[1])
    d={name:stats(base/name) for name in sys.argv[2:]}
    if (base/'diag6/run/uart.raw').exists():
        d['diag']=diagnostics(base)
    print(json.dumps(d,indent=1))
