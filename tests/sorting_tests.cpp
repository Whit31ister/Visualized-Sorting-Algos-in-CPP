#include "../Sorting.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <random>
#include <vector>

namespace
{
    using SortFunction = void (*)(std::vector<int>&, Sorting::Visualizer*);

    struct Algorithm
    {
        const char* name;
        SortFunction sort;
    };

    const std::vector<Algorithm> algorithms = {
        {"bubble sort", Sorting::bubble_sort},
        {"selection sort", Sorting::selection_sort},
        {"insertion sort", Sorting::insertion_sort},
        {"merge sort", Sorting::merge_sort},
        {"quick sort", Sorting::quick_sort},
        {"shell sort", Sorting::shell_sort},
        {"heap sort", Sorting::heap_sort},
        {"counting sort", Sorting::counting_sort},
        {"cocktail sort", Sorting::cocktail_sort},
        {"comb sort", Sorting::comb_sort},
    };

    void checkAlgorithm(const Algorithm& algorithm, const std::vector<int>& input)
    {
        std::vector<int> actual = input;
        std::vector<int> expected = input;
        std::sort(expected.begin(), expected.end());

        algorithm.sort(actual, nullptr);
        if (actual != expected)
        {
            std::cerr << "FAIL: " << algorithm.name << '\n';
            std::cerr << "Expected:";
            for (const int value : expected) std::cerr << ' ' << value;
            std::cerr << "\nActual:";
            for (const int value : actual) std::cerr << ' ' << value;
            std::cerr << '\n';
            std::abort();
        }
    }
}

int main()
{
    const std::vector<std::vector<int>> fixedCases = {
        {},
        {42},
        {5, 1, 5, -3, 0, 12, -3, 8},
        {1, 2, 3, 4, 5, 6},
        {6, 5, 4, 3, 2, 1},
        {7, 7, 7, 7, 7},
    };

    std::mt19937 engine(12345);
    std::uniform_int_distribution<int> valueDistribution(-100, 100);
    std::vector<int> randomCase(100);
    for (int& value : randomCase)
    {
        value = valueDistribution(engine);
    }

    for (const Algorithm& algorithm : algorithms)
    {
        for (const std::vector<int>& input : fixedCases)
        {
            checkAlgorithm(algorithm, input);
        }
        checkAlgorithm(algorithm, randomCase);
        std::cout << "PASS: " << algorithm.name << '\n';
    }

    std::cout << "All sorting algorithms passed.\n";
    return 0;
}
