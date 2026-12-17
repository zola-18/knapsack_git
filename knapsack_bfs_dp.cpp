#ifdef _WIN32
  #define WIN32_LEAN_AND_MEAN  
  #define NOMINMAX
  #include <windows.h>        
#endif
#include <bits/stdc++.h>
#include <filesystem>
using namespace std;
namespace fs = std::filesystem;
using Clock = chrono::steady_clock;

struct TimeoutEx {};
struct MemoryEx  {};

struct Config {
    double bfsTimeout = 10, dpTimeout = 60;
    int bfsSkip = 10, reps = 1;
    long long maxLevel = 1LL << 25, maxCells = 300000000LL;
    int limit = 0;
} cfg;

struct Instance {
    string id, family;
    int n = 0;
    long long cap = 0;
    vector<int> w, p;            // weights / profits, index i  <->  item_index i+1
};

struct Result {
    string status = "OK";        // OK | TIMEOUT | MEMORY_LIMIT | SKIPPED
    long long value = -1;
    double ms = 0;
    long long work = 0;          // BFS: nodes generated, DP: states computed
    vector<int> sel;             // 1-based item indices
};

static double msSince(Clock::time_point t) {
    return chrono::duration<double, milli>(Clock::now() - t).count();
}

// ------------------------------------------------------------------ BFS
// Level k = all feasible partial decisions on items 0..k-1.
// Each node stores (weight, value); the parent link + "taken" bit of every level are
// kept (4 bytes/node) so that the selected items can be rebuilt at the end.
static Result runBFS(const Instance& I) {
    Result r;
    auto t0 = Clock::now();
    const int n = I.n;
    vector<vector<uint32_t>> link(n);              // link[k][j] = parent<<1 | taken
    vector<int> cw{0}, cv{0}, nw, nv;              // current level (root: empty set)
    long long total = 1, tick = 0;
    const long long maxTotal = cfg.maxLevel * 2;
    try {
        for (int k = 0; k < n; k++) {
            size_t m = cw.size();
            nw.clear(); nv.clear();
            if ((long long)m * 2 > cfg.maxLevel * 2) throw MemoryEx();
            nw.reserve(m * 2); nv.reserve(m * 2);
            link[k].reserve(m * 2);
            for (size_t j = 0; j < m; j++) {
                nw.push_back(cw[j]); nv.push_back(cv[j]);                 // exclude item k
                link[k].push_back((uint32_t)j << 1);
                if ((long long)cw[j] + I.w[k] <= I.cap) {                 // include item k
                    nw.push_back(cw[j] + I.w[k]); nv.push_back(cv[j] + I.p[k]);
                    link[k].push_back(((uint32_t)j << 1) | 1u);
                }
                if ((++tick & 0xFFFF) == 0 && msSince(t0) > cfg.bfsTimeout * 1000) throw TimeoutEx();
            }
            total += (long long)nw.size();
            if ((long long)nw.size() > cfg.maxLevel || total > maxTotal) throw MemoryEx();
            cw.swap(nw); cv.swap(nv);
        }
        size_t best = 0;                                                  // best leaf
        for (size_t j = 1; j < cv.size(); j++) if (cv[j] > cv[best]) best = j;
        r.value = cv[best];
        size_t cur = best;
        for (int k = n - 1; k >= 0; k--) {
            uint32_t e = link[k][cur];
            if (e & 1u) r.sel.push_back(k + 1);
            cur = e >> 1;
        }
        reverse(r.sel.begin(), r.sel.end());
        r.work = total;
    } catch (TimeoutEx&) { r.status = "TIMEOUT"; r.value = -1; r.sel.clear(); r.work = total; }
      catch (MemoryEx&)  { r.status = "MEMORY_LIMIT"; r.value = -1; r.sel.clear(); r.work = total; }
      catch (bad_alloc&) { r.status = "MEMORY_LIMIT"; r.value = -1; r.sel.clear(); r.work = total; }
    r.ms = msSince(t0);
    return r;
}

// ------------------------------------------------------------ Top-Down DP
// State  : f(i, c) = best value using items i..n-1 with remaining capacity c
// Base   : f(n, c) = 0
// Rec.   : f(i, c) = f(i+1, c)                                   if w_i > c
//                  = max( f(i+1, c), p_i + f(i+1, c - w_i) )     otherwise
// Answer : f(0, W).  Memo table: (n+1) x (W+1), -1 = "not computed yet".
struct TopDown {
    const Instance& I;
    int W;
    vector<int> memo;
    long long calls = 0, states = 0;
    Clock::time_point t0;
    explicit TopDown(const Instance& inst, Clock::time_point start) : I(inst), W((int)inst.cap), t0(start) {}

    int f(int i, int c) {
        if (i == I.n) return 0;
        size_t idx = (size_t)i * (W + 1) + c;
        int& m = memo[idx];
        if (m != -1) return m;
        if ((++calls & 0xFFFFF) == 0 && msSince(t0) > cfg.dpTimeout * 1000) throw TimeoutEx();
        int best = f(i + 1, c);
        if (I.w[i] <= c) best = max(best, I.p[i] + f(i + 1, c - I.w[i]));
        states++;
        return m = best;
    }
};

static Result runTopDown(const Instance& I) {
    Result r;
    auto t0 = Clock::now();
    if ((long long)(I.n + 1) * (I.cap + 1) > cfg.maxCells) {
        r.status = "MEMORY_LIMIT"; r.ms = msSince(t0); return r;
    }
    try {
        TopDown td(I, t0);
        td.memo.assign((size_t)(I.n + 1) * (td.W + 1), -1);
        r.value = td.f(0, td.W);
        int c = td.W;                                     // rebuild the solution
        for (int i = 0; i < I.n; i++) {
            int a = (i + 1 == I.n) ? 0 : td.memo[(size_t)(i + 1) * (td.W + 1) + c];
            if (td.f(i, c) != a) { r.sel.push_back(i + 1); c -= I.w[i]; }
        }
        r.work = td.states;
    } catch (TimeoutEx&) { r.status = "TIMEOUT"; r.value = -1; r.sel.clear(); }
      catch (bad_alloc&) { r.status = "MEMORY_LIMIT"; r.value = -1; r.sel.clear(); }
    r.ms = msSince(t0);
    return r;
}

// ------------------------------------------------------------------ I/O
static vector<string> splitCSV(const string& s) {
    vector<string> out; string cur;
    for (char ch : s) { if (ch == ',') { out.push_back(cur); cur.clear(); } else if (ch != '\r' && ch != '\n') cur += ch; }
    out.push_back(cur);
    return out;
}

static string joinSel(const vector<int>& v) {
    string s;
    for (size_t i = 0; i < v.size(); i++) { if (i) s += ' '; s += to_string(v[i]); }
    return s;
}

static bool validSolution(const Instance& I, const Result& r) {
    long long W = 0, P = 0;
    for (int idx : r.sel) { W += I.w[idx - 1]; P += I.p[idx - 1]; }
    return W <= I.cap && P == r.value;
}

static void processFolder(const fs::path& dir) {
    string name = dir.filename().string();
    string tag = name.substr(name.find('_') + 1);                     // n0010
    fs::path instF = dir / ("instances_" + tag + ".csv");
    fs::path itemF = dir / ("items_" + tag + ".csv");
    if (!fs::exists(instF) || !fs::exists(itemF)) return;

    // instances (small file)
    vector<Instance> insts; unordered_map<string, int> pos;
    { ifstream f(instF.string()); string line; getline(f, line);
      while (getline(f, line)) { if (line.empty()) continue; auto c = splitCSV(line);
        Instance I; I.id = c[0]; I.family = c[1]; I.n = stoi(c[2]); I.cap = stoll(c[4]);
        pos[I.id] = (int)insts.size(); insts.push_back(move(I)); } }
    if (cfg.limit > 0 && (int)insts.size() > cfg.limit) {
        insts.resize(cfg.limit);
        for (auto it = pos.begin(); it != pos.end();) it = (it->second >= cfg.limit) ? pos.erase(it) : next(it);
    }

    ofstream out((dir / "result.csv").string());
    out << "instance_id,family,n,capacity,"
           "bfs_status,bfs_value,bfs_time_ms,bfs_nodes,bfs_selected,"
           "dp_status,dp_value,dp_time_ms,dp_states,dp_selected,values_match\n";

    FILE* fp = fopen(itemF.string().c_str(), "r");
    char* buf = (char*)malloc(1 << 16);
    if (!fgets(buf, 1 << 16, fp)) { fclose(fp); free(buf); return; }   // header
    string curId; Instance* cur = nullptr; int bfsFails = 0, done = 0;
    auto flush = [&]() {
        if (!cur) return;
        Instance& I = *cur;
        Result b, d;
        long long sumW = 0, sumP = 0;                       // int is used for weights/profits/values:
        for (size_t q = 0; q < I.w.size(); q++) { sumW += I.w[q]; sumP += I.p[q]; }
        bool unsafe = sumP > INT_MAX || sumW > INT_MAX || I.cap > INT_MAX;   // refuse instead of overflowing
        if (unsafe) { b.status = d.status = "INT_OVERFLOW_RISK"; }
        else {
        if (cfg.bfsSkip > 0 && bfsFails >= cfg.bfsSkip) { b.status = "SKIPPED"; }
        else {
            double tsum = 0; int runs = 0;
            for (int k = 0; k < cfg.reps; k++) { Result t = runBFS(I); tsum += t.ms; runs++; if (k == 0) b = t; if (t.status != "OK") break; }
            b.ms = (b.status == "OK") ? tsum / runs : b.ms;      // average only over runs actually executed
            bfsFails = (b.status == "OK") ? 0 : bfsFails + 1;
        }
        { double tsum = 0; int runs = 0;
          for (int k = 0; k < cfg.reps; k++) { Result t = runTopDown(I); tsum += t.ms; runs++; if (k == 0) d = t; if (t.status != "OK") break; }
          d.ms = (d.status == "OK") ? tsum / runs : d.ms; }
        }
        if (b.status == "OK" && !validSolution(I, b)) b.status = "INVALID";
        if (d.status == "OK" && !validSolution(I, d)) d.status = "INVALID";
        string match = (b.status == "OK" && d.status == "OK") ? (b.value == d.value ? "1" : "0") : "NA";
        out << I.id << ',' << I.family << ',' << I.n << ',' << I.cap << ','
            << b.status << ',' << (b.status == "OK" ? to_string(b.value) : "") << ',' << fixed << setprecision(3) << b.ms
            << ',' << (b.status == "SKIPPED" ? 0 : b.work) << ',' << joinSel(b.sel) << ','
            << d.status << ',' << (d.status == "OK" ? to_string(d.value) : "") << ',' << d.ms << ',' << d.work << ',' << joinSel(d.sel)
            << ',' << match << '\n';
        out.flush();
        I.w.clear(); I.w.shrink_to_fit(); I.p.clear(); I.p.shrink_to_fit();
        if (++done % 100 == 0) fprintf(stderr, "  [%s] %d/%zu instances\n", tag.c_str(), done, insts.size());
    };
    while (fgets(buf, 1 << 16, fp)) {
        char* c1 = strchr(buf, ','); if (!c1) continue; *c1 = 0;
        string id = buf;
        if (id != curId) {
            flush(); curId = id;
            auto it = pos.find(id); cur = (it == pos.end()) ? nullptr : &insts[it->second];
            if (!cur && cfg.limit > 0) break;                          // past --limit
        }
        if (!cur) continue;
        char* c2 = strchr(c1 + 1, ','); *c2 = 0;                        // item_index (ignored: file order)
        char* c3 = strchr(c2 + 1, ','); *c3 = 0;
        cur->w.push_back(atoi(c2 + 1)); cur->p.push_back(atoi(c3 + 1));
    }
    flush();
    fclose(fp); free(buf);
    fprintf(stderr, "[%s] done -> %s\n", tag.c_str(), (dir / "result.csv").string().c_str());
}

static bool isDatasetFolder(const fs::path& p) {
    string nm = p.filename().string();
    if (nm.rfind("knapsack_n", 0) != 0 || !fs::is_directory(p)) return false;
    return fs::exists(p / ("instances_" + nm.substr(nm.find('_') + 1) + ".csv"));
}

static int realMain(int argc, char** argv) {
    fs::path root = ".";                       // default: current folder (searched recursively)
    bool rootGiven = false;
    for (int i = 1; i < argc; i++) {
        string a = argv[i];
        if (a.rfind("--", 0) != 0) { if (!rootGiven) { root = a; rootGiven = true; } continue; }
        if (i + 1 >= argc) break;
        if (a == "--bfs-timeout") cfg.bfsTimeout = atof(argv[++i]);
        else if (a == "--dp-timeout") cfg.dpTimeout = atof(argv[++i]);
        else if (a == "--bfs-skip") cfg.bfsSkip = atoi(argv[++i]);
        else if (a == "--reps") cfg.reps = max(1, atoi(argv[++i]));
        else if (a == "--max-level") cfg.maxLevel = atoll(argv[++i]);
        else if (a == "--max-cells") cfg.maxCells = atoll(argv[++i]);
        else if (a == "--limit") cfg.limit = atoi(argv[++i]);
        else { fprintf(stderr, "unknown option %s\n", a.c_str()); return 1; }
    }
    if (!fs::exists(root)) { fprintf(stderr, "Path not found: %s\n", root.string().c_str()); return 1; }
    vector<fs::path> dirs;
    if (isDatasetFolder(root)) dirs.push_back(root);
    else for (auto& e : fs::recursive_directory_iterator(root))   // works with nested folders
        if (isDatasetFolder(e.path())) dirs.push_back(e.path());
    sort(dirs.begin(), dirs.end());
    if (dirs.empty()) {
        fprintf(stderr, "No knapsack_nXXXX folders (with instances_nXXXX.csv) found under %s\n"
                        "usage: knapsack_bfs_dp [dataset_root_or_n_folder] [options]\n", root.string().c_str());
        return 1;
    }
    fprintf(stderr, "Found %zu dataset folder(s).\n", dirs.size());
    for (auto& d : dirs) processFolder(d);
    return 0;
}

// The recursive Top-Down DP can go 10 000 calls deep. Windows gives the main thread only
// 1 MB of stack, so on Windows the whole run happens in a thread with a 512 MB stack.
#ifdef _WIN32
struct Args { int argc; char** argv; int rc; };
static DWORD WINAPI worker(LPVOID p) { Args* a = (Args*)p; a->rc = realMain(a->argc, a->argv); return 0; }
int main(int argc, char** argv) {
    Args a{argc, argv, 0};
    HANDLE h = CreateThread(nullptr, (SIZE_T)512 * 1024 * 1024, worker, &a, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    if (!h) return realMain(argc, argv);
    WaitForSingleObject(h, INFINITE);
    return a.rc;
}
#else
int main(int argc, char** argv) { return realMain(argc, argv); }
#endif
