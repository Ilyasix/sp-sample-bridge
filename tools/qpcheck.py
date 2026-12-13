"""Summarise stable TASKS/STACK snapshots and check event integrity, independent of STATS."""
from pathlib import Path
import json
import sys
from rtcheck import rows, stats
from analyze import dist,trace,windows

def snapshot(directory):
    result=stats(directory)
    bridge,key,archive,minimum,free=map(int,rows(directory,'QSTAT')[-1])
    assert set(result['tasks'])=={'Bridge','Key','Archive','IDLE'}
    assert 0<minimum<=free<=14
    assert 0<bridge<=16 and 0<key<=5 and 0<archive<=5
    qguard=[a for a in rows(directory,'TRACE') if a[0]=='GUARD']
    assert len(qguard)==1
    return dict(**result,peak=[bridge,key,archive],pool_min=minimum,pool_free=free,
                deferred=list(map(int,qguard[0][1:])))

def outages(directory):
    v=trace(directory/'trace.vcd')
    periods=windows(v['CUT'])
    faults=[int(a[0]) for a in rows(directory,'FAULT')]
    entries=[int(a[1]) for a in rows(directory,'TRACE') if a[0]=='FAULT']
    valid=[int(a[0]) for a in rows(directory,'RECOVER')]
    transfers=windows(v['IMU'])
    latency=[];response=[];interval=[]
    assert len(periods)==len(faults)==len(entries)==len(valid)>=30
    for (a,b),failed,entered,restored in zip(periods,faults,entries,valid):
        assert a-2000<=failed*1000<=entered*1000<b and b-2000<=restored*1000
        assert not any(failed<=int(r[1])<restored for r in rows(directory,'D') if r[5]=='1')
        burst=[y for x,y in transfers if b<=x<b+300000]
        assert len(burst)>=4
        latency.append(round(1000*entered-a,3))
        interval.append(entered-failed)
        response.append(round(burst[3]-b,3))
    return dict(cut_to_fault_us=dist(latency),first_to_fault_ms=dist(interval),
                restore_to_valid_z_us=dist(response))

if __name__=='__main__':
    root=Path(sys.argv[1])
    report={}
    for name in sys.argv[2:]:
        directory=root/name
        record=snapshot(directory)
        if name.split('/')[0]=='cut':
            record.update(outages(directory))
        report[name]=record
    print(json.dumps(report,indent=1))
