from pathlib import Path
import pandas as pd,numpy as np
from collections import defaultdict
import csv
p=Path('results')
k='instance_id'
m=pd.read_csv('archive/member2.csv').drop(columns=['_merge'])
b=pd.read_csv('archive/bottom_up_results.csv')
f=pd.read_csv('archive/fractional_results.csv')
meta=pd.concat([pd.read_csv(x) for x in Path('data').glob('instances*.csv')])
cols=[k,'family','n','replicate','capacity']
for part in [m,b,*[x for _,x in f.groupby('strategy')]]:
 assert len(meta.merge(part,on=cols,validate='1:1'))==len(part)==len(meta)==15000
d=m.merge(b,on=cols).set_index(k)
d['bu_ms']=d.runtime_ns.where(d.status=='SUCCESS')/1e6
d['memo_bytes']=(d.n+1)*(d.capacity+1)*4
both=d.dropna(subset=['bu_ms','dp_solved_ms'])
assert (both.dp_value==both.maximum_profit).all()
dc=both.groupby('n').agg(shared=('bu_ms','size'),td=('dp_solved_ms','mean'),bu=('bu_ms','mean'),td_med=('dp_solved_ms','median'),bu_med=('bu_ms','median'))
dc['top_solved']=d.groupby('n').dp_solved_ms.count()
dc['bottom_solved']=d.groupby('n').bu_ms.count()
dc.to_csv(p/'dp_pairs.csv')
print('dp',dc,flush=True)
v=f.pivot(index=k,columns='strategy',values='maximum_profit')
assert (v.max(axis=1)==v.Highest_Ratio).all()
f['loss_percent']=100*(1-f.maximum_profit/f.instance_id.map(v.Highest_Ratio))
f['us']=f.runtime_ns/1000
fg=f.groupby(['n','strategy']).agg(mean_us=('us','mean'),median_us=('us','median'),loss_pct=('loss_percent','mean'),ties=('loss_percent',lambda x:sum(x==0))).reset_index()
fg.to_csv(p/'fractional_summary.csv',index=False)
print(f.groupby('strategy').loss_percent.mean(),f.groupby(['family','strategy']).loss_percent.mean().unstack())
raw=pd.read_csv(p/'timing.csv',keep_default_na=False,dtype={'algorithm':str})
mem=pd.read_csv(p/'memory.csv',keep_default_na=False,dtype={'algorithm':str})
probes=pd.read_csv(p/'dfs30.csv',keep_default_na=False)
print(probes.groupby(['algorithm','status']).size())
a=raw.groupby([k,'algorithm'])
assert a.size().eq(3).all() and a.profit.nunique().eq(1).all() and a.selection.nunique().eq(1).all()
avg=a.agg(n=('n','first'),ms=('ms','mean'),profit=('profit','first'),selection=('selection','first'),work=('nodes_or_states','first')).reset_index()
avg.to_csv(p/'controlled_means.csv',index=False)
items=defaultdict(dict)
for name in Path('data').glob('items*.csv'):
 for i,j,w,z in csv.reader(name.open().readlines()[1:]):items[i][int(j)]=(int(w),int(z))
ref=d.maximum_profit.to_dict()
caps=d.capacity.to_dict()
fr={(i,a):x for i,a,x in zip(f.instance_id,f.strategy,f.maximum_profit)}
st={'1':'Highest_Value','2':'Lowest_Weight','3':'Highest_Ratio'}
for row in pd.concat([avg,probes.query('status=="OK"'),mem]).itertuples():
 i=row.instance_id
 w=z=0
 seen=set()
 for x in row.selection.split():
  j,_,r=x.partition('@');j=int(j);r=float(r or 1)
  assert j not in seen and 0<r<=1
  seen.add(j)
  wt,pr=items[i][j];w+=wt*r;z+=pr*r
 assert w<=caps[i]+1e-6 and abs(float(row.profit)-z)<1e-5
 if row.algorithm in st:assert np.isclose(fr[i,st[row.algorithm]],z,rtol=1e-9,atol=1e-6)
 else:assert z==ref[i]
print('all feasible and matching')
means=avg.groupby(['n','algorithm']).ms.mean().unstack()
print('means ms',means.to_string())
heap=mem.groupby(['n','algorithm']).peak_heap_bytes.mean().unstack()/1024
print('heap KiB',heap.to_string())
heap.to_csv(p/'heap_KiB.csv')
means.to_csv(p/'means_ms.csv')
print('outliers',avg[avg.instance_id.isin(['KB006424','KB006446'])][[k,'algorithm','ms']])
print('nodes',avg.groupby(['n','algorithm']).work.mean().unstack().head(2))
print('demo',avg[avg.instance_id=='KB000001'].to_string(index=False))
print('extras',d.loc[(d.dp_status!='OK')&(d.status=='SUCCESS'),'dp_method'].value_counts())
print('all selections same',avg.query('n<=20').pivot(index=k,columns='algorithm',values='selection')[list('RIBTU')].nunique(axis=1).value_counts())
print('affected',sum(avg[avg.algorithm.isin(st)].set_index([k,'algorithm']).selection.str.split().str.len().rename('new').reset_index().assign(strategy=lambda x:x.algorithm.map(st)).merge(f,on=[k,'strategy']).eval('selected_count != new')))
combined=d.join(v).join(avg.pivot(index=k,columns='algorithm',values='ms').add_prefix('controlled_ms_'))
combined.to_csv(p/'all_instances.csv')
