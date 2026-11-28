#include "sort.h"

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <nanobench.h>
#include <stdexcept>
#include <string>
#include <vector>

struct Less {
    template <typename T>
    bool operator()(const T& a, const T& b) const {
        return a < b;
    }
};

void FillArray(std::vector<int>& array, const std::string& type) {
    ankerl::nanobench::Rng rng(42);
    for (int i = 0; i < static_cast<int>(array.size()); ++i) {
        if (type == "sorted") {
            array[i] = i;
        } else if (type == "random") {
            array[i] = static_cast<int>(rng.bounded(2000001)) - 1000000;
        } else {
            array[i] = 28;
        }
    }
}

void FillArray(std::vector<std::string>& array, const std::string& type) {
    ankerl::nanobench::Rng rng(42);
    for (auto& value : array) {
        value = std::string(256, 'a');
        if (type != "all equal") {
            for (char& letter : value) {
                letter = static_cast<char>('a' + rng.bounded(26));
            }
        }
    }
    if (type == "sorted") {
        std::sort(array.begin(), array.end());
    }
}

template <typename T, typename Sort>
void RunSort(Sort sort, const std::string& name,
             const std::vector<int>& sizes, const std::string& data_type) {
    const std::filesystem::path directory =
        std::filesystem::path(QUICKSORT_BENCHMARKS_DIR) / data_type;
    std::filesystem::create_directories(directory);
    std::ofstream csv(directory / (name + ".csv"));
    if (!csv) {
        throw std::runtime_error("Cannot open CSV for " + name);
    }
    csv << std::setprecision(10);
    csv << "array_type,size,sort,time_ns,err%\n";

    for (const std::string type : {"sorted", "random", "all equal"}) {
        for (int size : sizes) {
            std::vector<T> input(size);
            FillArray(input, type);
            auto expected = input;
            std::sort(expected.begin(), expected.end());
            auto actual = input;
            sort(actual.data(), size, Less{});
            if (actual != expected) {
                throw std::runtime_error(name + " produced an incorrect result");
            }

            int batch_elements = 65536;
            if (data_type == "string") {
                batch_elements = 4096;
            }
            const int batch_size = batch_elements / size;
            std::vector<std::vector<T>> working(batch_size, input);
            auto reset = [&] {
                for (auto& array : working) {
                    array = input;
                }
            };
            auto run = [&] {
                for (auto& array : working) {
                    sort(array.data(), size, Less{});
                    ankerl::nanobench::doNotOptimizeAway(array.data());
                }
            };
            run();

            ankerl::nanobench::Bench bench;

            bench.output(nullptr).batch(batch_size).epochs(31).epochIterations(1)
                .setup(reset).run(name, run);

            const auto& result = bench.results().back();
            const auto elapsed = ankerl::nanobench::Result::Measure::elapsed;
            const double time_ns = result.median(elapsed) * 1e9 / batch_size;
            const double error = result.medianAbsolutePercentError(elapsed) * 100;
            csv << type << ',' << size << ',' << name << ','
                << time_ns << ',' << error << '\n';
        }
    }
    csv.close();
    if (!csv) {
        throw std::runtime_error("Cannot write CSV for " + name);
    }
}

template <typename T, int Threshold>
void RunHybrids(const std::vector<int>& sizes, const std::string& data_type) {
    const std::string suffix = "-" + std::to_string(Threshold);
    RunSort<T>(SwapQuickInsertionSort<T, Less, Threshold>,
               "SwapQuickInsertionSort" + suffix, sizes, data_type);
    RunSort<T>(GapQuickInsertionSort<T, Less, Threshold>,
               "GapQuickInsertionSort" + suffix, sizes, data_type);
    RunSort<T>(QuickInsertionSortOneInsertion<T, Less, Threshold>,
               "QuickInsertionSortOneInsertion" + suffix, sizes, data_type);
}

template <typename T>
void RunBenchmarks(const std::string& data_type) {
    std::vector<int> insertion_sizes;
    for (int size = 4; size <= 64; size += 2) {
        insertion_sizes.push_back(size);
    }
    std::vector<int> small_sizes;
    for (int size = 4; size <= 128; size += 2) {
        small_sizes.push_back(size);
    }
    std::vector<int> hybrid32_sizes = {2};
    for (int size : small_sizes) {
        hybrid32_sizes.push_back(size);
    }
    std::vector<int> sizes = small_sizes;
    for (int size : {192, 256, 384, 512, 768, 1024}) {
        sizes.push_back(size);
    }
    std::vector<int> comparison_sizes = sizes;
    for (int size : {1536, 2048, 3072, 4096}) {
        comparison_sizes.push_back(size);
    }
    std::vector<int> gap_hybrid_sizes = {2};
    for (int size : comparison_sizes) {
        gap_hybrid_sizes.push_back(size);
    }

    RunSort<T>(InsertionSort<T, Less>, "InsertionSort", insertion_sizes, data_type);
    RunSort<T>(InsertionSortV2<T, Less>, "InsertionSortV2", comparison_sizes, data_type);
    RunSort<T>(SwapQuickSort2Recursions<T, Less>, "SwapQuickSort2Recursions", sizes, data_type);
    RunSort<T>(SwapQuickSort1Recursion<T, Less>, "SwapQuickSort1Recursion", sizes, data_type);
    RunSort<T>(GapQuickSort1Recursion<T, Less>, "GapQuickSort1Recursion", comparison_sizes, data_type);

    RunHybrids<T, 24>(small_sizes, data_type);
    RunSort<T>(SwapQuickInsertionSort<T, Less, 32>, "SwapQuickInsertionSort-32", hybrid32_sizes, data_type);
    RunSort<T>(GapQuickInsertionSort<T, Less, 32>, "GapQuickInsertionSort-32", gap_hybrid_sizes, data_type);
    RunSort<T>(QuickInsertionSortOneInsertion<T, Less, 32>,
               "QuickInsertionSortOneInsertion-32", hybrid32_sizes, data_type);
    RunHybrids<T, 40>(small_sizes, data_type);
    RunHybrids<T, 48>(small_sizes, data_type);
    RunHybrids<T, 56>(small_sizes, data_type);
    RunHybrids<T, 64>(small_sizes, data_type);
}

int main() {
    RunBenchmarks<int>("int");
    RunBenchmarks<std::string>("string");
    return 0;
}
