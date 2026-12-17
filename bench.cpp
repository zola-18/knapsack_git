#include "kernels.h"
#ifdef MEMORY
size_t live=0,peak=0;
void* operator new(size_t n){
 auto p=(size_t*)malloc(n+16); if(!p)throw bad_alloc(); *p=n;
 live+=n;peak=max(peak,live); return p+2;
}
void operator delete(void* p) noexcept{if(p){auto x=(size_t*)p-2;live-=*x;free(x);}}
void operator delete(void* p,size_t) noexcept{operator delete(p);}
#endif
int main(int argc,char** argv){
 string id;int n,rep;long long cap;
 cout<<setprecision(16);
 while(cin>>id>>n>>cap>>rep){
  vector<dfs::Item> ds;tree::Instance t;t.cap=cap;t.n=n;
  vector<bottom::Item> b;greedy::Instance g;g.n=n;g.capacity=cap;
  for(int j=1;j<=n;++j){int w,v;cin>>w>>v;ds.push_back({"",j,w,v});t.w.push_back(w);t.p.push_back(v);b.push_back({w,v,j});g.items.push_back({j,w,v});}
  string alg;cin>>alg;
  for(int r=0;r<rep;r++){
   for(char a:alg){
    double val=0,ms;long long nodes=0,mem=0;string method;vector<int> sel;vector<greedy::Selection> part;
#ifdef MEMORY
    size_t baseline=live;peak=live;
#endif
    auto start=chrono::steady_clock::now();
    if(a=='R'||a=='I'){
     auto z=a=='R'?dfs::recursive_dfs(ds,cap):dfs::iterative_dfs(ds,cap);
     val=z.best_profit;nodes=z.visited_nodes;sel=move(z.chosen_positions);
    }else if(a=='B'||a=='T'){
     auto z=a=='B'?tree::runBFS(t):tree::runTopDown(t);
     if(z.status!="OK"){cerr<<z.status;return 2;}
     val=z.value;nodes=z.work;sel=move(z.sel);
    }else if(a=='U') val=bottom::knapsackBottomUp(b,cap,mem,method,sel);
    else {auto z=greedy::solveFractional(g,a-'0');val=z.maximumProfit;part=move(z.selectedItems);}
    ms=chrono::duration<double,milli>(chrono::steady_clock::now()-start).count();
#ifdef MEMORY
    mem=peak-baseline;
#else
    mem=0;
#endif
    cout<<id<<','<<n<<','<<a<<','<<r+1<<','<<ms<<','<<mem<<','<<nodes<<','<<val<<',';
    for(int j:sel) cout<<(j+(a=='R'||a=='I'))<<' ';
    for(auto &p:part)cout<<p.index<<'@'<<p.fraction<<' ';
    cout<<'\n';
   }
   rotate(alg.begin(),alg.begin()+1,alg.end());
  }
  cout.flush();
 }
}
