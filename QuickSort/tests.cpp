#include <gtest/gtest.h>

#include <algorithm>
#include <functional>
#include <limits>
#include <random>
#include <string>
#include <vector>

#include "sort.h"

template <typename T, typename Sort>
void CheckSort(std::vector<T> array, Sort sort) {
    auto expected = array;
    std::sort(expected.begin(), expected.end());
    sort(array.data(), static_cast<int>(array.size()), std::less<T>{});
    EXPECT_EQ(array, expected);
}

template <typename Sort>
void CheckRandomIntegers(Sort sort) {
    CheckSort(std::vector<int>{std::numeric_limits<int>::max(), 0,
                              std::numeric_limits<int>::min(), -1, 1}, sort);
    std::mt19937 random(42);
    std::uniform_int_distribution<int> value(-1000000, 1000000);
    for (int size : {0, 1, 2, 3, 4, 5, 29, 30, 31, 32, 100, 1024}) {
        for (int repeat = 0; repeat < 10; ++repeat) {
            std::vector<int> array(size);
            for (int& element : array) {
                element = value(random);
            }
            CheckSort(array, sort);
        }
    }
}

template <typename Sort>
void CheckEqualValues(Sort sort) {
    std::mt19937 random(42);
    std::uniform_int_distribution<int> value(-2, 2);
    for (int size : {2, 3, 4, 29, 30, 31, 100, 1024}) {
        for (int equal : {-7, 0, 7}) {
            CheckSort(std::vector<int>(size, equal), sort);
        }
        std::vector<int> array(size);
        for (int& element : array) {
            element = value(random);
        }
        CheckSort(array, sort);
    }
    CheckSort(std::vector<int>{1, 1, 1, 0, 1, 1}, sort);
    CheckSort(std::vector<int>{1, 1, 1, 2, 1, 1}, sort);
}

template <typename Sort>
void CheckSmallAndOrderedArrays(Sort sort) {
    sort(static_cast<int*>(nullptr), 0, std::less<int>{});
    CheckSort(std::vector<int>{}, sort);
    CheckSort(std::vector<int>{42}, sort);
    // Every ordering of small arrays, including repeated values.
    for (std::vector<int> array : std::vector<std::vector<int>>{
             {-1, 1}, {-1, 0, 1}, {0, 0, 1}, {0, 1, 1}, {-2, -1, 0, 1, 2}}) {
        do {
            CheckSort(array, sort);
        } while (std::next_permutation(array.begin(), array.end()));
    }
    for (int size : {29, 30, 31, 100, 1024}) {
        std::vector<int> array(size);
        for (int i = 0; i < size; ++i) {
            array[i] = i - size / 2;
        }
        CheckSort(array, sort);
        std::reverse(array.begin(), array.end());
        CheckSort(array, sort);
    }
}

template <typename Sort>
void CheckStrings(Sort sort) {
    CheckSort(std::vector<std::string>{}, sort);
    CheckSort(std::vector<std::string>{"hello"}, sort);
    CheckSort(std::vector<std::string>{"banana", "", "apple", "Apple", "apple", "a"}, sort);
    std::mt19937 random(42);
    std::uniform_int_distribution<int> letter(0, 25);
    std::uniform_int_distribution<int> length(0, 20);
    for (int size : {2, 3, 29, 30, 31, 100}) {
        std::vector<std::string> array(size);
        for (auto& word : array) {
            word.resize(length(random));
            for (char& character : word) {
                character = static_cast<char>('a' + letter(random));
            }
        }
        CheckSort(array, sort);
        std::sort(array.begin(), array.end());
        CheckSort(array, sort);
        std::reverse(array.begin(), array.end());
        CheckSort(array, sort);
        CheckSort(std::vector<std::string>(size, "same"), sort);
        for (int i = 0; i < size; ++i) {
            array[i] = (i % 2 == 0) ? "apple" : "banana";
        }
        CheckSort(array, sort);
    }
    std::vector<std::string> array;
    for (int i = 100; i > 0; --i) {
        array.push_back(std::string(1000, 'a') + std::to_string(i));
    }
    CheckSort(array, sort);
}

template <typename Sort>
void CheckBigValues(Sort sort) {
    std::vector<long long> array;
    for (int i = 0; i < 20; ++i) {
        for (long long value : {std::numeric_limits<long long>::min(),
                               std::numeric_limits<long long>::max(),
                               0LL, -1LL, 1LL, -5000000000LL, 5000000000LL}) {
            array.push_back(value);
        }
    }
    CheckSort(array, sort);
}

template <typename Sort>
void CheckDescendingOrder(Sort sort) {
    std::vector<int> array = {3, -1, 0, 3, 8, -9, 2};
    for (int i = 0; i < 100; ++i) {
        array.push_back(i % 11 - 5);
    }
    auto expected = array;
    std::sort(expected.begin(), expected.end(), std::greater<int>{});
    sort(array.data(), static_cast<int>(array.size()), std::greater<int>{});
    EXPECT_EQ(array, expected);
}

TEST(InsertionSort, RandomIntegers) {
    CheckRandomIntegers(InsertionSort<int, std::less<int>>);
}
TEST(InsertionSort, EqualValues) {
    CheckEqualValues(InsertionSort<int, std::less<int>>);
}
TEST(InsertionSort, SmallAndOrderedArrays) {
    CheckSmallAndOrderedArrays(InsertionSort<int, std::less<int>>);
}
TEST(InsertionSort, Strings) {
    CheckStrings(InsertionSort<std::string, std::less<std::string>>);
}
TEST(InsertionSort, BigValues) {
    CheckBigValues(InsertionSort<long long, std::less<long long>>);
}
TEST(InsertionSort, DescendingOrder) {
    CheckDescendingOrder(InsertionSort<int, std::greater<int>>);
}

TEST(InsertionSortV2, RandomIntegers) {
    CheckRandomIntegers(InsertionSortV2<int, std::less<int>>);
}
TEST(InsertionSortV2, EqualValues) {
    CheckEqualValues(InsertionSortV2<int, std::less<int>>);
}
TEST(InsertionSortV2, SmallAndOrderedArrays) {
    CheckSmallAndOrderedArrays(InsertionSortV2<int, std::less<int>>);
}
TEST(InsertionSortV2, Strings) {
    CheckStrings(InsertionSortV2<std::string, std::less<std::string>>);
}
TEST(InsertionSortV2, BigValues) {
    CheckBigValues(InsertionSortV2<long long, std::less<long long>>);
}
TEST(InsertionSortV2, DescendingOrder) {
    CheckDescendingOrder(InsertionSortV2<int, std::greater<int>>);
}

TEST(SwapQuickSort2Recursions, RandomIntegers) {
    CheckRandomIntegers(SwapQuickSort2Recursions<int, std::less<int>>);
}
TEST(SwapQuickSort2Recursions, EqualValues) {
    CheckEqualValues(SwapQuickSort2Recursions<int, std::less<int>>);
}
TEST(SwapQuickSort2Recursions, SmallAndOrderedArrays) {
    CheckSmallAndOrderedArrays(SwapQuickSort2Recursions<int, std::less<int>>);
}
TEST(SwapQuickSort2Recursions, Strings) {
    CheckStrings(SwapQuickSort2Recursions<std::string, std::less<std::string>>);
}
TEST(SwapQuickSort2Recursions, BigValues) {
    CheckBigValues(SwapQuickSort2Recursions<long long, std::less<long long>>);
}
TEST(SwapQuickSort2Recursions, DescendingOrder) {
    CheckDescendingOrder(SwapQuickSort2Recursions<int, std::greater<int>>);
}

TEST(SwapQuickSort1Recursion, RandomIntegers) {
    CheckRandomIntegers(SwapQuickSort1Recursion<int, std::less<int>>);
}
TEST(SwapQuickSort1Recursion, EqualValues) {
    CheckEqualValues(SwapQuickSort1Recursion<int, std::less<int>>);
}
TEST(SwapQuickSort1Recursion, SmallAndOrderedArrays) {
    CheckSmallAndOrderedArrays(SwapQuickSort1Recursion<int, std::less<int>>);
}
TEST(SwapQuickSort1Recursion, Strings) {
    CheckStrings(SwapQuickSort1Recursion<std::string, std::less<std::string>>);
}
TEST(SwapQuickSort1Recursion, BigValues) {
    CheckBigValues(SwapQuickSort1Recursion<long long, std::less<long long>>);
}
TEST(SwapQuickSort1Recursion, DescendingOrder) {
    CheckDescendingOrder(SwapQuickSort1Recursion<int, std::greater<int>>);
}

TEST(GapQuickSort1Recursion, RandomIntegers) {
    CheckRandomIntegers(GapQuickSort1Recursion<int, std::less<int>>);
}
TEST(GapQuickSort1Recursion, EqualValues) {
    CheckEqualValues(GapQuickSort1Recursion<int, std::less<int>>);
}
TEST(GapQuickSort1Recursion, SmallAndOrderedArrays) {
    CheckSmallAndOrderedArrays(GapQuickSort1Recursion<int, std::less<int>>);
}
TEST(GapQuickSort1Recursion, Strings) {
    CheckStrings(GapQuickSort1Recursion<std::string, std::less<std::string>>);
}
TEST(GapQuickSort1Recursion, BigValues) {
    CheckBigValues(GapQuickSort1Recursion<long long, std::less<long long>>);
}
TEST(GapQuickSort1Recursion, DescendingOrder) {
    CheckDescendingOrder(GapQuickSort1Recursion<int, std::greater<int>>);
}

TEST(SwapQuickInsertionSort, RandomIntegers) {
    CheckRandomIntegers(SwapQuickInsertionSort<int, std::less<int>>);
}
TEST(SwapQuickInsertionSort, EqualValues) {
    CheckEqualValues(SwapQuickInsertionSort<int, std::less<int>>);
}
TEST(SwapQuickInsertionSort, SmallAndOrderedArrays) {
    CheckSmallAndOrderedArrays(SwapQuickInsertionSort<int, std::less<int>>);
}
TEST(SwapQuickInsertionSort, Strings) {
    CheckStrings(SwapQuickInsertionSort<std::string, std::less<std::string>>);
}
TEST(SwapQuickInsertionSort, BigValues) {
    CheckBigValues(SwapQuickInsertionSort<long long, std::less<long long>>);
}
TEST(SwapQuickInsertionSort, DescendingOrder) {
    CheckDescendingOrder(SwapQuickInsertionSort<int, std::greater<int>>);
}
TEST(SwapQuickInsertionSort, SmallThresholds) {
    CheckRandomIntegers(SwapQuickInsertionSort<int, std::less<int>, 1>);
    CheckRandomIntegers(SwapQuickInsertionSort<int, std::less<int>, 2>);
    CheckSmallAndOrderedArrays(SwapQuickInsertionSort<int, std::less<int>, 1>);
}

TEST(GapQuickInsertionSort, RandomIntegers) {
    CheckRandomIntegers(GapQuickInsertionSort<int, std::less<int>>);
}
TEST(GapQuickInsertionSort, EqualValues) {
    CheckEqualValues(GapQuickInsertionSort<int, std::less<int>>);
}
TEST(GapQuickInsertionSort, SmallAndOrderedArrays) {
    CheckSmallAndOrderedArrays(GapQuickInsertionSort<int, std::less<int>>);
}
TEST(GapQuickInsertionSort, Strings) {
    CheckStrings(GapQuickInsertionSort<std::string, std::less<std::string>>);
}
TEST(GapQuickInsertionSort, BigValues) {
    CheckBigValues(GapQuickInsertionSort<long long, std::less<long long>>);
}
TEST(GapQuickInsertionSort, DescendingOrder) {
    CheckDescendingOrder(GapQuickInsertionSort<int, std::greater<int>>);
}
TEST(GapQuickInsertionSort, SmallThresholds) {
    CheckRandomIntegers(GapQuickInsertionSort<int, std::less<int>, 1>);
    CheckRandomIntegers(GapQuickInsertionSort<int, std::less<int>, 2>);
    CheckSmallAndOrderedArrays(GapQuickInsertionSort<int, std::less<int>, 1>);
}

TEST(QuickInsertionSortOneInsertion, RandomIntegers) {
    CheckRandomIntegers(QuickInsertionSortOneInsertion<int, std::less<int>>);
}
TEST(QuickInsertionSortOneInsertion, EqualValues) {
    CheckEqualValues(QuickInsertionSortOneInsertion<int, std::less<int>>);
}
TEST(QuickInsertionSortOneInsertion, SmallAndOrderedArrays) {
    CheckSmallAndOrderedArrays(QuickInsertionSortOneInsertion<int, std::less<int>>);
}
TEST(QuickInsertionSortOneInsertion, Strings) {
    CheckStrings(QuickInsertionSortOneInsertion<std::string, std::less<std::string>>);
}
TEST(QuickInsertionSortOneInsertion, BigValues) {
    CheckBigValues(QuickInsertionSortOneInsertion<long long, std::less<long long>>);
}
TEST(QuickInsertionSortOneInsertion, DescendingOrder) {
    CheckDescendingOrder(QuickInsertionSortOneInsertion<int, std::greater<int>>);
}
TEST(QuickInsertionSortOneInsertion, SmallThresholds) {
    CheckRandomIntegers(QuickInsertionSortOneInsertion<int, std::less<int>, 1>);
    CheckRandomIntegers(QuickInsertionSortOneInsertion<int, std::less<int>, 2>);
    CheckSmallAndOrderedArrays(QuickInsertionSortOneInsertion<int, std::less<int>, 1>);
}
