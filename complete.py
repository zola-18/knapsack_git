from run import *
with open('results/extra.csv','w') as h:
 for n in [30,50,75,100,150]:
  lines=[case.replace('REPS','3')+'TU\n' for i,r,case in rows(n) if r>3 and i not in ['KB006424','KB006446']]
  subprocess.run(['./timing'],input=''.join(lines),text=True,stdout=h,check=True)
  print(n,flush=True)
with open('results/timing.csv','ab') as h:h.write(Path('results/extra.csv').read_bytes())
Path('results/extra.csv').unlink()
