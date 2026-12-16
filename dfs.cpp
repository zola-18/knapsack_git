// Recursive and iterative DFS for the 0/1 Knapsack benchmark.
// Build: g++ -std=c++17 -O2 -Wall -Wextra -pedantic dfs_knapsack.cpp -o dfs_knapsack
// Run:   ./dfs_knapsack --data-dir knapsack_dataset_students --n 10
//          --instance KB000001 --repeats 3
//
// Both algorithms have O(2^n) worst-case time complexity. This exhaustive
// search runner refuses n > 25 by default to help avoid accidental long runs.

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <functional>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <fstream>
#include <filesystem>

namespace fs = std::filesystem;

struct Item {
    std::string csv_index;
    int index_number;
    long long weight;
    long long profit;
};

struct InstanceData {
    std::string id;
    std::string family;
    long long capacity;
    std::vector<Item> items;
};

struct Result {
    long long best_profit = 0;
    std::vector<int> chosen_positions;  // zero-based positions in InstanceData::items
    unsigned long long visited_nodes = 0;
};

struct RunSummary {
    Result result;
    double average_seconds = 0.0;
    std::vector<double> run_seconds;
};

static std::vector<std::string> split_csv_line(const std::string& line) {
    // The supplied benchmark CSV files use plain fields without quoted commas.
    std::vector<std::string> fields;
    std::stringstream stream(line);
    std::string field;
    while (std::getline(stream, field, ',')) {
        fields.push_back(field);
    }
    if (!line.empty() && line.back() == ',') fields.emplace_back();
    return fields;
}

static std::string padded_n(int n) {
    std::ostringstream out;
    out << std::setw(4) << std::setfill('0') << n;
    return out.str();
}

static InstanceData load_instance(const fs::path& data_dir, int n,
                                  const std::string& requested_id) {
    const std::string n_tag = "n" + padded_n(n);
    const fs::path folder = data_dir / ("knapsack_" + n_tag);
    const fs::path instances_path = folder / ("instances_" + n_tag + ".csv");
    const fs::path items_path = folder / ("items_" + n_tag + ".csv");

    std::ifstream instances_file(instances_path);
    if (!instances_file) {
        throw std::runtime_error("Cannot open " + instances_path.string() +
                                 ". Check --data-dir and --n.");
    }

    std::string line;
    std::getline(instances_file, line);  // header
    bool found = false;
    InstanceData data;
    while (std::getline(instances_file, line)) {
        const auto fields = split_csv_line(line);
        if (fields.size() < 5) continue;
        if (!requested_id.empty() && fields[0] != requested_id) continue;
        data.id = fields[0];
        data.family = fields[1];
        data.capacity = std::stoll(fields[4]);
        found = true;
        break;
    }
    if (!found) {
        throw std::runtime_error(requested_id.empty()
            ? "No instance found in " + instances_path.string()
            : "Instance " + requested_id + " was not found in " + instances_path.string());
    }

    std::ifstream items_file(items_path);
    if (!items_file) {
        throw std::runtime_error("Cannot open " + items_path.string());
    }
    std::getline(items_file, line);  // header
    while (std::getline(items_file, line)) {
        const auto fields = split_csv_line(line);
        if (fields.size() < 4 || fields[0] != data.id) continue;
        data.items.push_back({fields[1], std::stoi(fields[1]),
                              std::stoll(fields[2]), std::stoll(fields[3])});
    }
    std::sort(data.items.begin(), data.items.end(),
              [](const Item& a, const Item& b) { return a.index_number < b.index_number; });

    if (static_cast<int>(data.items.size()) != n) {
        throw std::runtime_error("Expected " + std::to_string(n) + " items for " +
            data.id + ", found " + std::to_string(data.items.size()) + ".");
    }
    return data;
}

static Result recursive_dfs(const std::vector<Item>& items, long long capacity) {
    Result result;
    std::vector<int> current_selection;
    const int n = static_cast<int>(items.size());

    std::function<void(int, long long, long long)> visit =
        [&](int i, long long current_weight, long long current_profit) {
            ++result.visited_nodes;
            if (i == n) {
                if (current_profit > result.best_profit) {
                    result.best_profit = current_profit;
                    result.chosen_positions = current_selection;
                }
                return;
            }

            // Explore include first, but only if the item fits.
            if (current_weight + items[i].weight <= capacity) {
                current_selection.push_back(i);
                visit(i + 1, current_weight + items[i].weight,
                      current_profit + items[i].profit);
                current_selection.pop_back();
            }
            // Then explore exclude.
            visit(i + 1, current_weight, current_profit);
        };

    visit(0, 0, 0);
    return result;
}

static Result iterative_dfs(const std::vector<Item>& items, long long capacity) {
    struct State {
        int next_item;
        long long current_weight;
        long long current_profit;
        std::vector<int> chosen_positions;
    };

    Result result;
    std::vector<State> stack;
    stack.push_back({0, 0, 0, {}});
    const int n = static_cast<int>(items.size());

    while (!stack.empty()) {
        State state = std::move(stack.back());
        stack.pop_back();
        ++result.visited_nodes;

        if (state.next_item == n) {
            if (state.current_profit > result.best_profit) {
                result.best_profit = state.current_profit;
                result.chosen_positions = std::move(state.chosen_positions);
            }
            continue;
        }

        const int i = state.next_item;
        // Push exclude first, so the LIFO stack explores include first.
        stack.push_back({i + 1, state.current_weight, state.current_profit,
                         state.chosen_positions});
        if (state.current_weight + items[i].weight <= capacity) {
            std::vector<int> include_selection = std::move(state.chosen_positions);
            include_selection.push_back(i);
            stack.push_back({i + 1, state.current_weight + items[i].weight,
                             state.current_profit + items[i].profit,
                             std::move(include_selection)});
        }
    }
    return result;
}

template <typename Algorithm>
static RunSummary run_repeatedly(Algorithm algorithm, const std::vector<Item>& items,
                                 long long capacity, int repeats) {
    using Clock = std::chrono::steady_clock;
    RunSummary summary;
    for (int run = 0; run < repeats; ++run) {
        const auto start = Clock::now();
        Result current = algorithm(items, capacity);
        const auto stop = Clock::now();
        const double seconds = std::chrono::duration<double>(stop - start).count();
        summary.run_seconds.push_back(seconds);
        if (run == 0) summary.result = std::move(current);
        else if (current.best_profit != summary.result.best_profit ||
                 current.chosen_positions != summary.result.chosen_positions ||
                 current.visited_nodes != summary.result.visited_nodes) {
            throw std::runtime_error("An algorithm returned inconsistent results between runs.");
        }
    }
    summary.average_seconds = std::accumulate(summary.run_seconds.begin(),
        summary.run_seconds.end(), 0.0) / summary.run_seconds.size();
    return summary;
}

static void print_result(const std::string& name, const RunSummary& summary,
                         const InstanceData& data) {
    long long total_weight = 0;
    std::cout << "\n" << name << "\n"
              << "  Best profit: " << summary.result.best_profit << "\n";
    std::cout << "  Total selected weight: ";
    for (int position : summary.result.chosen_positions)
        total_weight += data.items[position].weight;
    std::cout << total_weight << " / " << data.capacity << "\n";
    std::cout << "  Selected item_index values: [";
    for (std::size_t j = 0; j < summary.result.chosen_positions.size(); ++j) {
        if (j) std::cout << ", ";
        std::cout << data.items[summary.result.chosen_positions[j]].csv_index;
    }
    std::cout << "]\n"
              << "  Visited search-tree nodes: " << summary.result.visited_nodes << "\n"
              << "  Average time (" << summary.run_seconds.size() << " run(s)): "
              << std::fixed << std::setprecision(6) << summary.average_seconds << " s\n";
    if (summary.run_seconds.size() > 1) {
        std::cout << "  Individual times (s): ";
        for (std::size_t i = 0; i < summary.run_seconds.size(); ++i) {
            if (i) std::cout << ", ";
            std::cout << std::fixed << std::setprecision(6) << summary.run_seconds[i];
        }
        std::cout << "\n";
    }
}

int main(int argc, char* argv[]) {
    try {
        fs::path data_dir = "knapsack_dataset_students";
        int n = -1;
        int repeats = 3;
        int max_n = 25;
        std::string instance_id;
        std::string algorithm = "both";
        bool allow_large = false;

        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            auto need_value = [&](const std::string& option) -> std::string {
                if (i + 1 >= argc) throw std::runtime_error("Missing value after " + option);
                return argv[++i];
            };
            if (arg == "--data-dir") data_dir = need_value(arg);
            else if (arg == "--n") n = std::stoi(need_value(arg));
            else if (arg == "--instance") instance_id = need_value(arg);
            else if (arg == "--algorithm") algorithm = need_value(arg);
            else if (arg == "--repeats") repeats = std::stoi(need_value(arg));
            else if (arg == "--max-n") max_n = std::stoi(need_value(arg));
            else if (arg == "--allow-large") allow_large = true;
            else if (arg == "--help" || arg == "-h") {
                std::cout << "Usage: ./dfs_knapsack --n N [--data-dir DIR] [--instance ID] "
                             "[--algorithm recursive|iterative|both] [--repeats R] "
                             "[--max-n N] [--allow-large]\n";
                return 0;
            } else {
                throw std::runtime_error("Unknown option: " + arg);
            }
        }

        if (n < 0) throw std::runtime_error("--n is required and must be non-negative.");
        if (repeats < 1) throw std::runtime_error("--repeats must be at least 1.");
        if (algorithm != "recursive" && algorithm != "iterative" && algorithm != "both")
            throw std::runtime_error("--algorithm must be recursive, iterative, or both.");
        if (n > max_n && !allow_large) {
            throw std::runtime_error("n=" + std::to_string(n) + " exceeds safety limit " +
                std::to_string(max_n) + ". DFS takes exponential time; use a smaller instance "
                "or explicitly pass --allow-large.");
        }

        const InstanceData data = load_instance(data_dir, n, instance_id);
        std::cout << "Instance: " << data.id << " | family=" << data.family
                  << " | n=" << n << "\nCapacity: " << data.capacity << "\n";

        bool have_recursive = false;
        bool have_iterative = false;
        RunSummary recursive_summary, iterative_summary;

        if (algorithm == "recursive" || algorithm == "both") {
            recursive_summary = run_repeatedly(recursive_dfs, data.items, data.capacity, repeats);
            print_result("Recursive DFS", recursive_summary, data);
            have_recursive = true;
        }
        if (algorithm == "iterative" || algorithm == "both") {
            iterative_summary = run_repeatedly(iterative_dfs, data.items, data.capacity, repeats);
            print_result("Iterative DFS", iterative_summary, data);
            have_iterative = true;
        }
        if (have_recursive && have_iterative) {
            if (recursive_summary.result.best_profit != iterative_summary.result.best_profit) {
                throw std::runtime_error("Correctness check failed: optimal profits differ.");
            }
            std::cout << "\nCorrectness check: both DFS implementations return the same optimal profit.\n";
        }
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << "\nUse --help for usage.\n";
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
