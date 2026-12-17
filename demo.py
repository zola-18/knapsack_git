"""Example: python3 demo.py KB000001"""
from run import *
import sys
i=sys.argv[1] if len(sys.argv)>1 else 'KB000001'
names=dict(zip('RIBTU123',['Recursive DFS','Iterative DFS','BFS','Top-down DP','Bottom-up DP','Value first','Lightest first','Ratio first']))
if not Path('timing').exists():
 subprocess.run(['python3','build.py'],check=True)
for n in [10,20,30,50,75,100,150]:
 for key,_,line in rows(n):
  if key!=i:continue
  alg='RIBTU123' if n<=20 else 'TU123'
  data=line.split()
  items=list(zip(map(int,data[4::2]),map(int,data[5::2])))
  print(i,'items',n,'capacity',data[2])
  out=subprocess.run(['./timing'],input=line.replace('REPS','1')+alg+'\n',text=True,capture_output=True,check=True)
  for x in csv.reader(out.stdout.splitlines()):
   print('\n',names[x[2]],'profit',round(float(x[7]),6),'ms',x[4])
   print('item    weight    profit    fraction   earned')
   for token in x[8].split():
    j,_,part=token.partition('@')
    w,v=items[int(j)-1]
    r=float(part or 1)
    print(f'{j:>4} {w:9} {v:9} {r:11.7f} {v*r:10.4f}')
  sys.exit()
sys.exit('Choose an instance between KB000001 and KB007000.')
