
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <chrono>
#include <iomanip>
#include <filesystem>

using namespace std;
using namespace chrono;
namespace fs = filesystem;

struct Item {
    int index;
    long long weight;
    long long profit;
};

struct Instance {
    string id;
    string family;
    int n;
    int replicate;
    long long capacity;
    vector<Item> items;
};

struct Selection {
    int index;
    long long weight;
    long long profit;
    double fraction;
    double earnedProfit;
};

struct Result {
    double maximumProfit = 0.0;
    long long runtimeNs = 0;
    vector<Selection> selectedItems;
};

vector<string> splitCSV(const string& line) {
    vector<string> fields;
    string field;
    stringstream ss(line);

    while (getline(ss, field, ',')) {
        fields.push_back(field);
    }

    return fields;
}

// Strategy 1: Highest Value First
bool highestValue(const Item& a, const Item& b) {
    if (a.profit != b.profit) {
        return a.profit > b.profit;
    }
    return a.index < b.index;
}

// Strategy 2: Lowest Weight First
bool lowestWeight(const Item& a, const Item& b) {
    if (a.weight != b.weight) {
        return a.weight < b.weight;
    }
    return a.index < b.index;
}

// Strategy 3: Highest Value-to-Weight Ratio First
bool highestRatio(const Item& a, const Item& b) {
    long double ratioA =
        static_cast<long double>(a.profit) / a.weight;

    long double ratioB =
        static_cast<long double>(b.profit) / b.weight;

    if (ratioA != ratioB) {
        return ratioA > ratioB;
    }

    return a.index < b.index;
}

Result solveFractional(
    const Instance& instance,
    int strategy
) {
    Result result;

    auto start = high_resolution_clock::now();

    // Make a copy so the original items remain unchanged
    vector<Item> orderedItems = instance.items;

    // Sort according to the selected strategy
    if (strategy == 1) {
        sort(orderedItems.begin(), orderedItems.end(), highestValue);
    }
    else if (strategy == 2) {
        sort(orderedItems.begin(), orderedItems.end(), lowestWeight);
    }
    else {
        sort(orderedItems.begin(), orderedItems.end(), highestRatio);
    }

    long double remainingCapacity = instance.capacity;

    // Select items until the capacity is exhausted
    for (const Item& item : orderedItems) {

        if (remainingCapacity <= 0) {
            break;
        }

        double fraction = 1.0;
        bool isSplit = false;   // CHANGEMENT 2

        if (item.weight > remainingCapacity) {
            isSplit = true;
            fraction = static_cast<double>(
                remainingCapacity / item.weight
            );
        }

        if (fraction <= 0.0) {
            continue;
        }

        double earnedProfit = item.profit * fraction;

        result.maximumProfit += earnedProfit;

        result.selectedItems.push_back({
            item.index,
            item.weight,
            item.profit,
            fraction,
            earnedProfit
        });

        remainingCapacity -=
            static_cast<long double>(item.weight) * fraction;

        // CHANGEMENT 2 : on s'arrete juste apres l'objet fractionne
        if (isSplit) {
            break;
        }
    }

    auto finish = high_resolution_clock::now();

    result.runtimeNs =
        duration_cast<nanoseconds>(finish - start).count();

    return result;
}

int main() {

    vector<int> sizes = {
        10, 20, 30, 50, 75, 100, 150, 250,
        400, 650, 1000, 1600, 2500, 4000, 10000
    };

    // Create the results directory if necessary
    fs::create_directories("results");

    ofstream resultsFile("results/fractional_results_controlled.csv");
    ofstream selectionsFile("results/fractional_selections_controlled.csv");

    if (!resultsFile.is_open() || !selectionsFile.is_open()) {
        cout << "ERROR: Cannot create result files." << endl;
        return 1;
    }

    // CSV headers
    resultsFile
        << "n,instance_id,family,replicate,capacity,"
        << "strategy,maximum_profit,runtime_ns,selected_count\n";

    selectionsFile
        << "n,instance_id,strategy,item_index,weight,"
        << "profit,fraction,earned_profit\n";

    long long totalInstances = 0;
    long long totalErrors = 0;

    cout << fixed << setprecision(4);

    cout << "FRACTIONAL KNAPSACK EXPERIMENT\n";
    cout << "==============================\n\n";

    for (int n : sizes) {

        string suffix = to_string(n);

        if (n < 1000) {
            suffix = string(4 - suffix.size(), '0') + suffix;
        }

        string folder = "knapsack_n" + suffix;

        string instancesPath =
            folder + "/instances_n" + suffix + ".csv";

        string itemsPath =
            folder + "/items_n" + suffix + ".csv";

        ifstream instancesFile(instancesPath);
        ifstream itemsFile(itemsPath);

        if (!instancesFile.is_open() || !itemsFile.is_open()) {
            cout << "ERROR: Cannot open dataset n = " << n << endl;
            totalErrors++;
            continue;
        }

        // Load instance information
        vector<Instance> instances;
        unordered_map<string, size_t> instancePositions;

        string line;

        getline(instancesFile, line); // Skip header

        while (getline(instancesFile, line)) {

            if (line.empty()) {
                continue;
            }

            vector<string> fields = splitCSV(line);

            if (fields.size() != 5) {
                totalErrors++;
                continue;
            }

            try {
                Instance instance;

                instance.id = fields[0];
                instance.family = fields[1];
                instance.n = stoi(fields[2]);
                instance.replicate = stoi(fields[3]);
                instance.capacity = stoll(fields[4]);

                if (instance.n != n || instance.capacity <= 0) {
                    totalErrors++;
                    continue;
                }

                if (instancePositions.count(instance.id) > 0) {
                    totalErrors++;
                    continue;
                }

                instancePositions[instance.id] = instances.size();
                instances.push_back(instance);
            }
            catch (...) {
                totalErrors++;
            }
        }

        instancesFile.close();

        // Load items and associate them with their instances
        getline(itemsFile, line); // Skip header

        while (getline(itemsFile, line)) {

            if (line.empty()) {
                continue;
            }

            vector<string> fields = splitCSV(line);

            if (fields.size() != 4) {
                totalErrors++;
                continue;
            }

            try {
                string id = fields[0];

                int itemIndex = stoi(fields[1]);
                long long weight = stoll(fields[2]);
                long long profit = stoll(fields[3]);

                auto position = instancePositions.find(id);

                if (position == instancePositions.end()) {
                    totalErrors++;
                    continue;
                }

                if (itemIndex < 1 || weight <= 0 || profit < 0) {
                    totalErrors++;
                    continue;
                }

                Instance& instance = instances[position->second];

                if (itemIndex > instance.n) {
                    totalErrors++;
                    continue;
                }

                instance.items.push_back({
                    itemIndex,
                    weight,
                    profit
                });
            }
            catch (...) {
                totalErrors++;
            }
        }

        itemsFile.close();

        // Process all instances of this size
        long long processed = 0;
        long long errorsForSize = 0;

        cout << "Processing n = " << n << " ..." << endl;

        for (const Instance& instance : instances) {

            if (instance.items.size() != static_cast<size_t>(n)) {
                errorsForSize++;
                continue;
            }

            // Run the three greedy strategies
            for (int strategy = 1; strategy <= 3; strategy++) {

                Result result = solveFractional(instance, strategy);

                string strategyName;

                if (strategy == 1) {
                    strategyName = "Highest_Value";
                }
                else if (strategy == 2) {
                    strategyName = "Lowest_Weight";
                }
                else {
                    strategyName = "Highest_Ratio";
                }

                // Save the main result
                resultsFile
                    << n << ","
                    << instance.id << ","
                    << instance.family << ","
                    << instance.replicate << ","
                    << instance.capacity << ","
                    << strategyName << ","
                    << setprecision(10)
                    << result.maximumProfit << ","
                    << result.runtimeNs << ","
                    << result.selectedItems.size()
                    << "\n";

                // Save selected items and their fractions
                for (const Selection& selected : result.selectedItems) {

                    selectionsFile
                        << n << ","
                        << instance.id << ","
                        << strategyName << ","
                        << selected.index << ","
                        << selected.weight << ","
                        << selected.profit << ","
                        << setprecision(10)
                        << selected.fraction << ","
                        << selected.earnedProfit
                        << "\n";
                }
            }

            processed++;
        }

        resultsFile.flush();
        selectionsFile.flush();

        totalInstances += processed;
        totalErrors += errorsForSize;

        cout << "n = " << n
             << " | Processed = " << processed
             << " | Errors = " << errorsForSize
             << endl << endl;
    }

    resultsFile.close();
    selectionsFile.close();

    cout << "==============================\n";
    cout << "EXPERIMENT FINISHED\n";
    cout << "Processed instances: " << totalInstances << endl;
    cout << "Total errors: " << totalErrors << endl;

    cout << "\nFiles generated:\n";
    cout << "results/fractional_results_controlled.csv\n";
    cout << "results/fractional_selections_controlled.csv\n";

    return 0;
}
