"""Supplementary depth study of the 30-item benchmarks and extra heap measurements."""
from run import rows
import subprocess,csv,collections
from pathlib import Path
DEPTHS=(10,12,15,18,20,22,24,25,30)
ALGS='RIBTU'
LIMIT=2
def trial(row,depth,algo,mode,repeat,writer):
    code,_,cap,_,*flat=row.split()
    payload=' '.join([code,str(depth),cap,'1',*flat[:2*depth],algo])+'\n'
    fields=[code,depth,int(cap),algo,mode,repeat]
    try:
        r=subprocess.run(['./'+mode],input=payload,text=True,capture_output=True,timeout=LIMIT if mode=='timing' else 6)
    except subprocess.TimeoutExpired:
        writer.writerow(fields+['TIMEOUT']+['']*5)
        return False
    if r.returncode:
        assert r.stderr.strip() in ('MEMORY_LIMIT','TIMEOUT'),r.stderr
        writer.writerow(fields+[r.stderr.strip()]+['']*5)
        return False
    _,_,_,_,ms,heap,visits,profit,sel=next(csv.reader([r.stdout.strip()]))
    writer.writerow(fields+['OK',ms if mode=='timing' else '',heap if mode=='memory' else '',visits,profit,sel])
    return True
def study():
    parents=[s for i,r,s in rows(30) if r==1]
    with open('results/depth.csv','w') as h:
        w=csv.writer(h);w.writerow('parent_id,depth,capacity,algorithm,mode,repeat,status,ms,peak_heap_bytes,work,profit,selection'.split(','))
        for depth in DEPTHS:
            for j,case in enumerate(parents):
                failed=set()
                for rep in range(3):
                    off=(rep+j)%len(ALGS)
                    for a in ALGS[off:]+ALGS[:off]:
                        if a not in failed and not trial(case,depth,a,'timing',rep+1,w):failed.add(a)
                for a in ALGS:
                    if a not in failed:trial(case,depth,a,'memory',1,w)
                h.flush()
            print('Depth',depth,flush=True)
    with open('results/dp_heap.csv','w') as h:
        h.write('instance_id,n,algorithm,repeat,ms,peak_heap_bytes,nodes_or_states,profit,selection\n');h.flush()
        for n in (10,20,30,50,75,100,150):
            s=''.join(case.replace('REPS','1')+'TU\n' for i,r,case in rows(n))
            subprocess.run(['./memory'],input=s,text=True,stdout=h,check=True)
            print('Heap',n,flush=True)
if __name__=='__main__':study()
