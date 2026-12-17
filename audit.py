"""Independent objective checks on every available item file. No timing data are used."""
import numpy as np, csv
from fractions import Fraction
from run import rows
import pandas as pd
d=pd.read_csv('archive/bottom_up_results.csv').set_index('instance_id')
f=pd.read_csv('archive/fractional_results.csv').pivot(index='instance_id',columns='strategy',values='maximum_profit')
with open('results/independent.csv','w') as h:
 out=csv.writer(h);out.writerow(['instance_id','zero_one','Highest_Value','Lowest_Weight','Highest_Ratio'])
 for n in [10,20,30,50,75,100,150]:
  for i,_,line in rows(n):
   tok=line.split()
   cap=int(tok[2])
   it=list(zip(map(int,tok[4::2]),map(int,tok[5::2])))
   dp=np.zeros(cap+1,dtype=np.int64)
   for w,v in it:
    if w<=cap:dp[w:]=np.maximum(dp[w:],dp[:-w]+v)
   assert dp[-1]==d.at[i,'maximum_profit']
   answer=[i,dp[-1]]
   for label,key in [('Highest_Value',lambda a:-a[1]),('Lowest_Weight',lambda a:a[0]),('Highest_Ratio',lambda a:-Fraction(a[1],a[0]))]:
    x=cap;s=0
    for w,v in sorted(it,key=key):
     if w>=x:
      s+=Fraction(x*v,w);break
     s+=v;x-=w
    assert np.isclose(float(s),f.at[i,label],rtol=1e-9,atol=1e-6)
    answer.append(float(s))
   out.writerow(answer)
  print(n,flush=True)
