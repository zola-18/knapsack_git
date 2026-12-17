
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <unordered_map>
#include <algorithm>
#include <chrono>
#include <limits>
#include <climits>
#include <stdexcept>

using namespace std;
using namespace chrono;

struct Item {
    long long weight;
    long long profit;
    int index;
};

struct Instance {
    string id;
    string family;
    int n;
    int replicate;
    long long capacity;
};

const long long MAX_DP_STATES = 50000000;
const long long MAX_DP_OPERATIONS = 300000000;

// Remove unnecessary spaces
string trim(string s) {
    size_t first = s.find_first_not_of(" \r\n\t");

    if (first == string::npos)
        return "";

    size_t last = s.find_last_not_of(" \r\n\t");

    return s.substr(first, last - first + 1);
}

// Split CSV line
vector<string> splitCSV(const string& line) {

    vector<string> fields;
    string field;

    stringstream ss(line);

    while (getline(ss, field, ',')) {
        fields.push_back(trim(field));
    }

    return fields;
}

// Find column position
int columnIndex(
    const vector<string>& header,
    const string& name
) {

    for (int i = 0; i < (int)header.size(); i++) {

        if (header[i] == name)
            return i;
    }

    return -1;
}

// Convert string to number
long long toNumber(const string& s) {
    return stoll(s);
}

// Exact Bottom-Up Dynamic Programming
// Uses the smaller dimension: Capacity or Total Profit

long long knapsackBottomUp(
    const vector<Item>& items,
    long long capacity,
    long long& memoryBytes,
    string& method,
    vector<int>& selected   // CHANGEMENT 1 : objets choisis
) {

    long long totalProfit = 0;

    for (const Item& item : items) {

        if (item.weight < 0 || item.profit < 0)
            throw runtime_error("Negative weight or profit");

        if (totalProfit > LLONG_MAX - item.profit)
            throw runtime_error("Profit overflow");

        totalProfit += item.profit;
    }

    // Method 1: Capacity-based DP

    if (capacity <= totalProfit) {

        method = "Capacity_DP";

        vector<long long> dp(
            (size_t)capacity + 1, 0
        );

        memoryBytes = dp.size() * sizeof(long long);

        // CHANGEMENT 1 : table de decisions (1 = dp ameliore par l'objet i)
        vector<vector<bool>> take(items.size(), vector<bool>(dp.size(), false));
        memoryBytes += (long long)(items.size() * dp.size() / 8);

        for (size_t i = 0; i < items.size(); i++) {

            const Item& item = items[i];

            if (item.weight > capacity)
                continue;

            for (long long w = capacity;
                 w >= item.weight; w--) {

                long long candidate =
                    dp[w - item.weight] + item.profit;

                if (candidate > dp[w]) {
                    dp[w] = candidate;
                    take[i][w] = true;
                }
            }
        }

        // CHANGEMENT 1 : retour en arriere, du dernier objet au premier
        long long w = capacity;
        for (size_t i = items.size(); i-- > 0; ) {
            if (take[i][w]) {
                selected.push_back(items[i].index);
                w -= items[i].weight;
            }
        }

        return dp[capacity];
    }

    // Method 2: Profit-based DP

    method = "Profit_DP";

    const long long INF = LLONG_MAX / 4;

    vector<long long> dp(
        (size_t)totalProfit + 1, INF
    );

    dp[0] = 0;

    memoryBytes = dp.size() * sizeof(long long);

    // CHANGEMENT 1 : meme table de decisions, indexee par le profit
    vector<vector<bool>> take(items.size(), vector<bool>(dp.size(), false));
    memoryBytes += (long long)(items.size() * dp.size() / 8);

    for (size_t i = 0; i < items.size(); i++) {

        const Item& item = items[i];

        for (long long p = totalProfit;
             p >= item.profit; p--) {

            if (dp[p - item.profit] == INF)
                continue;

            long long candidate =
                dp[p - item.profit] + item.weight;

            if (candidate < dp[p]) {
                dp[p] = candidate;
                take[i][p] = true;
            }
        }
    }

    for (long long p = totalProfit; p >= 0; p--) {

        if (dp[p] <= capacity) {
            long long q = p;
            for (size_t i = items.size(); i-- > 0; ) {
                if (take[i][q]) {
                    selected.push_back(items[i].index);
                    q -= items[i].profit;
                }
            }
            return p;
        }
    }

    return 0;
}

int main(int argc, char** argv) {

    cout << "BOTTOM-UP KNAPSACK EXPERIMENT" << endl;
    cout << "=============================" << endl;

    // Dataset root directory

    string root =
        argc > 1 ? argv[1] : R"(C:\Users\Dell\Desktop\projet ai)";

    vector<string> datasets = {

        "knapsack_n0010",
        "knapsack_n0020",
        "knapsack_n0030",
        "knapsack_n0050",
        "knapsack_n0075",
        "knapsack_n0100",
        "knapsack_n0150",
        "knapsack_n0250",
        "knapsack_n0400",
        "knapsack_n0650",
        "knapsack_n1000",
        "knapsack_n1600",
        "knapsack_n2500",
        "knapsack_n4000",
        "knapsack_n10000"
    };

    // Output CSV file

    ofstream output(root + "/results/bottom_up_results_controlled.csv");

    if (!output.is_open()) {

        cerr << "Cannot create output CSV!" << endl;

        return 1;
    }

    output
        << "n,instance_id,family,replicate,capacity,"
        << "maximum_profit,runtime_ns,memory_bytes,"
        << "dp_method,status,selected_items\n";

    long long processed = 0;
    long long skipped = 0;
    long long errors = 0;

    // Process all datasets

    for (const string& folder : datasets) {

        cout << "\nProcessing: " << folder << endl;

        // IMPORTANT: Extract digits after knapsack_n

        string number = folder.substr(10);

        string instanceFile =
            root + "/" + folder +
            "/instances_n" + number + ".csv";

        string itemFile =
            root + "/" + folder +
            "/items_n" + number + ".csv";

        ifstream instancesCSV(instanceFile);
        ifstream itemsCSV(itemFile);

        if (!instancesCSV.is_open() ||
            !itemsCSV.is_open()) {

            cerr << "Cannot open files in "
                 << folder << endl;

            errors++;

            continue;
        }

        string line;
        vector<string> header;

        // Read instances header

        if (!getline(instancesCSV, line)) {

            cerr << "Empty instances CSV!" << endl;

            errors++;

            continue;
        }

        header = splitCSV(line);

        int idCol = columnIndex(header, "instance_id");
        int familyCol = columnIndex(header, "family");
        int nCol = columnIndex(header, "n");
        int repCol = columnIndex(header, "replicate");
        int capCol = columnIndex(header, "capacity");

        if (idCol < 0 || familyCol < 0 ||
            nCol < 0 || repCol < 0 || capCol < 0) {

            cerr << "Invalid instances CSV header!" << endl;

            errors++;

            continue;
        }

        // Load instances

        unordered_map<string, Instance> instanceMap;

        while (getline(instancesCSV, line)) {

            if (trim(line).empty())
                continue;

            try {

                vector<string> row = splitCSV(line);

                if ((int)row.size() <=
                    max({idCol, familyCol, nCol, repCol, capCol}))
                    continue;

                Instance inst;

                inst.id = row[idCol];
                inst.family = row[familyCol];
                inst.n = (int)toNumber(row[nCol]);
                inst.replicate = (int)toNumber(row[repCol]);
                inst.capacity = toNumber(row[capCol]);

                instanceMap[inst.id] = inst;

            }
            catch (const exception&) {

                errors++;
            }
        }

        // Read items header

        if (!getline(itemsCSV, line)) {

            cerr << "Empty items CSV!" << endl;

            errors++;

            continue;
        }

        header = splitCSV(line);

        idCol = columnIndex(header, "instance_id");

        int indexCol = columnIndex(header, "item_index");
        int weightCol = columnIndex(header, "weight");
        int profitCol = columnIndex(header, "profit");

        if (idCol < 0 || indexCol < 0 ||
            weightCol < 0 || profitCol < 0) {

            cerr << "Invalid items CSV header!" << endl;

            errors++;

            continue;
        }

        // Load items

        unordered_map<string, vector<Item>> itemMap;

        while (getline(itemsCSV, line)) {

            if (trim(line).empty())
                continue;

            try {

                vector<string> row = splitCSV(line);

                if ((int)row.size() <=
                    max({idCol, indexCol, weightCol, profitCol}))
                    continue;

                Item item;

                item.index = (int)toNumber(row[indexCol]);
                item.weight = toNumber(row[weightCol]);
                item.profit = toNumber(row[profitCol]);

                itemMap[row[idCol]].push_back(item);

            }
            catch (const exception&) {

                errors++;
            }
        }

        // Process every instance

        for (const auto& entry : instanceMap) {

            const Instance& inst = entry.second;

            auto found = itemMap.find(inst.id);

            if (found == itemMap.end() ||
                (int)found->second.size() != inst.n) {

                output
                    << inst.n << ","
                    << inst.id << ","
                    << inst.family << ","
                    << inst.replicate << ","
                    << inst.capacity
                    << ",0,0,0,NONE,INVALID_ITEMS,\n";

                errors++;

                continue;
            }

            const vector<Item>& items = found->second;

            // Calculate total profit safely

            long long totalProfit = 0;

            bool invalid = false;

            for (const Item& item : items) {

                if (item.weight < 0 || item.profit < 0) {

                    invalid = true;

                    break;
                }

                if (totalProfit > LLONG_MAX - item.profit) {

                    invalid = true;

                    break;
                }

                totalProfit += item.profit;
            }

            if (invalid || inst.capacity < 0) {

                output
                    << inst.n << ","
                    << inst.id << ","
                    << inst.family << ","
                    << inst.replicate << ","
                    << inst.capacity
                    << ",0,0,0,NONE,INVALID_DATA,\n";

                errors++;

                continue;
            }

            // Choose the smaller DP dimension

            long long dimension =
                min(inst.capacity, totalProfit);

            // Avoid excessive memory and runtime

            if (dimension >= MAX_DP_STATES ||
                dimension + 1 >
                    MAX_DP_OPERATIONS / inst.n) {

                output
                    << inst.n << ","
                    << inst.id << ","
                    << inst.family << ","
                    << inst.replicate << ","
                    << inst.capacity
                    << ",0,0,0,NONE,SKIPPED_LIMIT,\n";

                skipped++;

                continue;
            }

            try {

                long long memoryBytes = 0;

                string method;

                vector<int> selected;

                // Measure execution time

                auto start = high_resolution_clock::now();

                long long maximumProfit =
                    knapsackBottomUp(
                        items,
                        inst.capacity,
                        memoryBytes,
                        method,
                        selected
                    );

                auto finish = high_resolution_clock::now();

                long long runtime =
                    duration_cast<nanoseconds>(
                        finish - start
                    ).count();

                // Save results

                output
                    << inst.n << ","
                    << inst.id << ","
                    << inst.family << ","
                    << inst.replicate << ","
                    << inst.capacity << ","
                    << maximumProfit << ","
                    << runtime << ","
                    << memoryBytes << ","
                    << method << ",SUCCESS,";

                for (size_t k = selected.size(); k-- > 0; )
                    output << selected[k] << (k ? ";" : "");

                output << "\n";

                processed++;

            }
            catch (const exception& e) {

                output
                    << inst.n << ","
                    << inst.id << ","
                    << inst.family << ","
                    << inst.replicate << ","
                    << inst.capacity
                    << ",0,0,0,NONE,ERROR,\n";

                errors++;

                cerr << "Instance error: "
                     << inst.id << " : "
                     << e.what() << endl;
            }
        }

        output.flush();

        cout << "Finished: " << folder << endl;
    }

    output.close();

    // Final summary

    cout << "\n==================================" << endl;
    cout << "       BOTTOM-UP SUMMARY" << endl;
    cout << "==================================" << endl;

    cout << "Processed: " << processed << endl;
    cout << "Skipped:   " << skipped << endl;
    cout << "Errors:    " << errors << endl;

    cout << "\nResults saved in:" << endl;
    cout << root << "/results/bottom_up_results_controlled.csv" << endl;

    cout << "\nEXPERIMENT FINISHED!" << endl;

    return 0;
}
