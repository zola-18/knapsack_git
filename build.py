from pathlib import Path
import subprocess
f=Path('source')
out='#include <bits/stdc++.h>\nusing namespace std;\n'
for ns,file,start,end in [('dfs','dfs','struct Item','static void print_result'),('tree','knapsack_bfs_dp','using Clock','// ------------------------------------------------------------------ I/O'),('bottom','Bottom-Up','struct Item','int main('),('greedy','FractionalKnapsack','struct Item','int main(')]:
 s=(f/(file+'.cpp')).read_text()
 s=s[s.index(start):s.index(end)]
 if ns=='dfs':s=s[:s.index('static std::vector<std::string> split_csv_line')]+s[s.index('static Result recursive_dfs'):]
 if ns=='greedy':s=s.replace('remainingCapacity -=','if (item.weight > remainingCapacity) break;\n        remainingCapacity -=')
 if ns=='bottom':
  s=s.replace('string& method','string& method, vector<int>& selected').replace('// Method 1:', '''
    const size_t width=min(capacity,totalProfit)+1;
    vector<bool> take(width*items.size());
    auto trace=[&](long long x) {
        for(size_t i=items.size();i-->0;){
          if(take[i*width+x]){
             selected.push_back(items[i].index);
             x-=capacity<=totalProfit?items[i].weight:items[i].profit;
          }
        }
        reverse(selected.begin(),selected.end());
    };
    // Method 1:''')
  for v in ['w','p']:
   s=s.replace('dp['+v+'] = candidate;', 'take[(&item-items.data())*width+'+v+']=true; dp['+v+'] = candidate;')
  s=s.replace('return dp[capacity];','trace(capacity); return dp[capacity];').replace('return p;', 'trace(p); return p;')
 out+='namespace '+ns+' {\nusing namespace std::chrono;\n'+s+'\n}\n'
Path('kernels.h').write_text(out)
for mode in ['timing','memory']:
 subprocess.run(['g++','-O2','-std=c++17','-D'+mode.upper(),'bench.cpp','-o',mode],check=True)
