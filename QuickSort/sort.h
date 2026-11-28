#ifndef LABS_SORT_H
#define LABS_SORT_H
#include <algorithm>
#include <concepts>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

// Integer benchmark counters: only comparators carrying statistics enable them.
// Ordinary std::less<int> instantiations compile without instrumentation.
struct SortStatistics {
    std::uint64_t comparisons = 0;
    std::uint64_t swaps = 0;
    std::uint64_t moves = 0;
    std::uint64_t copies = 0;
    int max_depth = 0;
};

template <typename Comp>
void CountTransfers(const Comp& comparator, int moves, int copies = 0) {
    if constexpr (requires { comparator.statistics; }) {
        comparator.statistics->moves += moves;
        comparator.statistics->copies += copies;
    }
}

template <typename Comp>
void CountRecursion(Comp& comparator) {
    if constexpr (requires { comparator.depth; comparator.statistics; }) {
        ++comparator.depth;
        comparator.statistics->max_depth =
            std::max(comparator.statistics->max_depth, comparator.depth);
    }
}

template <typename F, typename T>
concept Comparator = std::invocable<F, const T&, const T&> &&
    std::convertible_to<std::invoke_result_t<F, const T&, const T&>, bool>;

template <typename T>
concept MoveSortable = std::is_move_constructible_v<T> && std::is_move_assignable_v<T>;

template <typename T>
concept CopySortable = std::is_copy_constructible_v<T> && std::is_copy_assignable_v<T>;

// достаточно ли таких условий? не лучше ли учесть, например, когда у типа
// есть move конструктор копирования и copy присваивание, а остальных методов нет?
template <typename T>
concept Sortable = MoveSortable<T> || CopySortable<T>;

template <typename T>
constexpr decltype(auto) MoveOrCopy(T& value) noexcept {
    if constexpr (MoveSortable<T>) {
        return std::move(value);
    } else {
        return static_cast<const T&>(value);
    }
}

template <Sortable T, Comparator<T> Comp>
T* InsertionSort(T* array, int size, Comp comparator) {
    if (array == nullptr || size <= 1) {
        return array;
    }

    for (T* p = array + 1; p < array + size; ++p) {
        T key_copy = MoveOrCopy(*p);
        CountTransfers(comparator, 2); // Key extraction and final placement.
        T* s = p;
        for (; s > array && comparator(key_copy, *(s - 1)); --s) {
            *s = MoveOrCopy(*(s - 1));
            CountTransfers(comparator, 1);
        }
        *s = MoveOrCopy(key_copy);
    }

    return array;
}

template <Sortable T, Comparator<T> Comp>
T* InsertionSortV2(T* array, int size, Comp comparator) {
    if (array == nullptr || size <= 1) {
        return array;
    }

    for (T* p = array + 1; p < array + size; ++p) {
        if  (!comparator(*p, *(p - 1))) {
            continue;
        }
        T key_copy = MoveOrCopy(*p);
        CountTransfers(comparator, 2);
        T* s = p;
        for (; s > array && comparator(key_copy, *(s - 1)); --s) {
            *s = MoveOrCopy(*(s - 1));
            CountTransfers(comparator, 1);
        }
        *s = MoveOrCopy(key_copy);
    }

    return array;
}

// -- QUICK SORT WITH HOARE PARTITION --

// достаточно ли такого? не критично ли такое сужение множества возможных типов,
// которые можно сортировать?
template <typename T>
concept SwapSortable = (std::swappable<T> || Sortable<T>) && std::is_copy_constructible_v<T>;

template <SwapSortable T, typename Comp = std::nullptr_t>
void Swap(T& a, T& b, Comp comparator = nullptr) {
    if constexpr (requires { comparator.statistics; }) {
        ++comparator.statistics->swaps;
        comparator.statistics->moves += 3;
    }
    if constexpr (std::swappable<T>) {
        std::ranges::swap(a, b);
    } else if constexpr (MoveSortable<T>) {
        T tmp(std::move(a));
        a = std::move(b);
        b = std::move(tmp);
    } else if constexpr (CopySortable<T>) {
        T tmp(a);
        a = b;
        b = tmp;
    }
}


template<SwapSortable T, Comparator<T> Comp>
T* HoarePartition(T* array, int size, Comp comparator) {
    assert(array != nullptr && size >= 3);
    assert(!comparator(*array, *array));

    T* mid = array + size / 2;
    if (comparator(*(array + size - 1), *array)) {
        Swap(*array, *(array + size - 1), comparator);
    }
    if (comparator(*mid, *array)) {
        Swap(*array, *mid, comparator);
    }
    if (comparator(*(array + size - 1), *mid)) {
        Swap(*mid, *(array + size - 1), comparator);
    }

    if (size == 3) {
        return mid;
    }

    const T pivot = *mid;
    CountTransfers(comparator, 0, 1);

    T* left = array;
    T* right = array + size - 1;
    while (true) {
        while (comparator(*(++left), pivot)) {}
        while (comparator(pivot, *(--right))) {}
        if (left < right) {
            Swap(*left, *right, comparator);
        } else {
            return left;
        }
    }
}


template <SwapSortable T, Comparator<T> Comp>
void SwapQuickSort2Recursions(T* array, int size, Comp comparator) {
    if (array == nullptr || size <= 1) { return; }
    assert(!comparator(*array, *array));
    CountRecursion(comparator);
    if (size == 2) {
        if (comparator(*(array + 1), *array)) {
            Swap(*array, *(array + 1), comparator);
        }
        return;
    }

    T* partition_boundary = HoarePartition(array, size, comparator);
    if (size == 3) {
        return;
    }

    int left_size = static_cast<int>(partition_boundary - array);
    SwapQuickSort2Recursions(array, left_size, comparator);
    SwapQuickSort2Recursions(partition_boundary, size - left_size, comparator);
}

template <SwapSortable T, Comparator<T> Comp>
void SwapQuickSort1Recursion(T* array, int size, Comp comparator) {
    if (array == nullptr || size <= 1) {return;}
    assert(!comparator(*array, *array));
    CountRecursion(comparator);

    while (size > 1) {
        if (size == 2) {
            if (comparator(*(array + 1), *array)) {
                Swap(*array, *(array + 1), comparator);
            }
            return;
        }

        T* partition_boundary = HoarePartition(array, size, comparator);
        if (size == 3) {
            return;
        }

        int left_size = static_cast<int>(partition_boundary - array);
        if (left_size < size - left_size) {
            SwapQuickSort1Recursion(array, left_size, comparator);
            array = partition_boundary;
            size = size - left_size;
        } else {
            SwapQuickSort1Recursion(partition_boundary, size - left_size, comparator);
            size = left_size;
        }
    }
}

// -- QUICK WITH GAP PARTITION --

template <typename T>
concept GapSortable = std::swappable<T> || Sortable<T>;

template <GapSortable T, Comparator<T> Comp>
T* GapPartition(T* array, int size, Comp comparator) {
    assert(array != nullptr && size >= 3);
    assert(!comparator(*array, *array));

    T* mid = array + size / 2;
    if (comparator(*(array + size - 1), *mid)) {
        Swap(*mid, *(array + size - 1), comparator);
    }
    if (comparator(*(array + size - 1), *array)) {
        Swap(*(array + size - 1), *array, comparator);
    }
    if (comparator(*array, *mid)) {
        Swap(*array, *mid, comparator);
    }

    const T pivot = *array;
    CountTransfers(comparator, 0, 1);

    T* left = array;
    T* right = array + size;
    while (true) {
        while (comparator(*(++left), pivot)) {}
        while (comparator(pivot, *(--right))) {}
        if (left < right) {
            Swap(*left, *right, comparator);
        } else {
            Swap(*array, *right, comparator);
            return right;
        }
    }
}


template <GapSortable T, Comparator<T> Comp>
void GapQuickSort1Recursion(T* array, int size, Comp comparator) {
    if (array == nullptr || size <= 1) {return;}
    assert(!comparator(*array, *array));
    CountRecursion(comparator);

    while (size > 1) {
        if (size == 2) {
            if (comparator(*(array + 1), *array)) {
                Swap(*array, *(array + 1), comparator);
            }
            return;
        }

        T* partition_boundary = GapPartition(array, size, comparator);

        int left_size = static_cast<int>(partition_boundary - array);
        int right_size = size - left_size - 1;
        if (left_size < right_size) {
            GapQuickSort1Recursion(array, left_size, comparator);
            array = partition_boundary + 1;
            size = right_size;
        } else {
            GapQuickSort1Recursion (partition_boundary + 1, right_size, comparator);
            size = left_size;
        }
    }
}

// -- INSERTION + QUICK --

template <SwapSortable T, Comparator<T> Comp, int ThresholdInsertionsSize = 30>
void SwapQuickInsertionSort(T* array, int size, Comp comparator) {
    assert(ThresholdInsertionsSize >= 1);

    if (array == nullptr || size <= 1) {return;}
    assert(!comparator(*array, *array));
    CountRecursion(comparator);

    while (size > 1) {
        if (size <= ThresholdInsertionsSize) {
            InsertionSort(array, size, comparator);
            return;
        }

        // нормально ли удалить это из этой сортировки? случай, когда threshold_insertions_size = 1 или 2
        // вряд ли частый.
        //
        // if (size == 2) {
        //     if (comparator(*(array + 1), *array)) {
        //         Swap(*array, *(array + 1));
        //     }
        //     return;
        // }

        if (size == 2) {
            if (comparator(*(array + 1), *array)) {
                Swap(*array, *(array + 1), comparator);
            }
            return;
        }

        T* partition_boundary = HoarePartition(array, size, comparator);
        // тут аналогично думаю, надо удалить
        // if (size == 3) {
        //     return;
        // }

        if (size == 3) {
            return;
        }

        int left_size = static_cast<int>(partition_boundary - array);
        if (left_size < size - left_size) {
            SwapQuickInsertionSort<T, Comp, ThresholdInsertionsSize>(array, left_size, comparator);
            array = partition_boundary;
            size = size - left_size;
        } else {
            SwapQuickInsertionSort<T, Comp, ThresholdInsertionsSize>(
                partition_boundary, size - left_size, comparator);
            size = left_size;
        }
    }
}

template <SwapSortable T, Comparator<T> Comp, int ThresholdInsertionsSize = 30>
void GapQuickInsertionSort(T* array, int size, Comp comparator) {
    assert(ThresholdInsertionsSize >= 1);

    if (array == nullptr || size <= 1) {return;}
    assert(!comparator(*array, *array));
    CountRecursion(comparator);

    while (size > 1) {
        if (size <= ThresholdInsertionsSize) {
            InsertionSort(array, size, comparator);
            return;
        }

        if (size == 2) {
            if (comparator(*(array + 1), *array)) {
                Swap(*array, *(array + 1), comparator);
            }
            return;
        }

        T* partition_boundary = GapPartition(array, size, comparator);

        int left_size = static_cast<int>(partition_boundary - array);
        int right_size = size - left_size - 1;
        if (left_size < right_size) {
            GapQuickInsertionSort<T, Comp, ThresholdInsertionsSize>(array, left_size, comparator);
            array = partition_boundary + 1;
            size = right_size;
        } else {
            GapQuickInsertionSort<T, Comp, ThresholdInsertionsSize>(
                partition_boundary + 1, right_size, comparator);
            size = left_size;
        }
    }
}

template <SwapSortable T, Comparator<T> Comp, int ThresholdInsertionsSize>
void PartitionForInsertionSort(T* array, int size, Comp comparator) {
    if (size <= 1) {return;}
    CountRecursion(comparator);

    while (size > ThresholdInsertionsSize) {

        if (size == 2) {
            if (comparator(*(array + 1), *array)) {
                Swap(*array, *(array + 1), comparator);
            }
            return;
        }

        T* partition_boundary = GapPartition(array, size, comparator);

        int left_size = static_cast<int>(partition_boundary - array);
        int right_size = size - left_size - 1;
        if (left_size < right_size) {
            PartitionForInsertionSort<T, Comp, ThresholdInsertionsSize>(array, left_size, comparator);
            array = partition_boundary + 1;
            size = right_size;
        } else {
            PartitionForInsertionSort<T, Comp, ThresholdInsertionsSize>(
                partition_boundary + 1, right_size, comparator);
            size = left_size;
        }
    }
}


template <SwapSortable T, Comparator<T> Comp, int ThresholdInsertionsSize = 30>
void QuickInsertionSortOneInsertion(T* array, int size, Comp comparator) {
    static_assert(ThresholdInsertionsSize >= 1);

    if (array == nullptr || size <= 1) {return;}
    assert(!comparator(*array, *array));

    PartitionForInsertionSort<T, Comp, ThresholdInsertionsSize>(array, size, comparator);
    InsertionSort(array, size, comparator);
}



#endif //LABS_SORT_H
