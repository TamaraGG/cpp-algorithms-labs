#include <gtest/gtest.h>
#include <cstdlib>
#include <cstring>
#include <utility>

#include "Array.h"

namespace {

class String {
    char* data_;

public:
    inline static int allocations = 0;

    String(const char* value = "") {
        data_ = static_cast<char*>(std::malloc(std::strlen(value) + 1));
        std::strcpy(data_, value);
        ++allocations;
    }

    String(const String& other) : String(other.c_str()) {}

    String(String&& other) noexcept : data_(other.data_) {
        other.data_ = nullptr;
    }

    ~String() {
        if (data_) {
            std::free(data_);
            --allocations;
        }
    }

    const char* c_str() const {
        return data_ ? data_ : "";
    }
};

} // namespace

TEST(Array, CreatesEmptyArray) {
    Array<int> a;
    Array<int> reserved(10);

    EXPECT_EQ(a.size(), 0);
    EXPECT_EQ(reserved.size(), 0);
    EXPECT_EQ(a.begin(), a.end());
    EXPECT_EQ(a.rbegin(), a.rend());
    EXPECT_FALSE(a.iterator().hasNext());
    EXPECT_FALSE(a.reverseIterator().hasNext());
}

TEST(Array, InitializerListPreservesOrder) {
    Array<int> a{10, 20, 30};

    ASSERT_EQ(a.size(), 3);
    EXPECT_EQ(a[0], 10);
    EXPECT_EQ(a[1], 20);
    EXPECT_EQ(a[2], 30);
}

TEST(Insert, AppendsAndReturnsIndex) {
    Array<int> a;

    EXPECT_EQ(a.Insert(10), 0);
    EXPECT_EQ(a.Insert(20), 1);

    ASSERT_EQ(a.size(), 2);
    EXPECT_EQ(a[0], 10);
    EXPECT_EQ(a[1], 20);
}

TEST(Insert, AllocatesMemoryAndPreservesValuesDuringGrowth) {
    Array<int> a(0);

    for (int i = 0; i < 100; ++i) {
        EXPECT_EQ(a.Insert(i), i);
    }

    ASSERT_EQ(a.size(), 100);
    for (int i = 0; i < a.size(); ++i) {
        EXPECT_EQ(a[i], i);
    }
}

TEST(Insert, InsertsStringsAtBeginningMiddleAndEnd) {
    for (int capacity : {2, 8}) {
        Array<String> a(capacity);
        a.Insert(String("one"));
        a.Insert(String("three"));

        EXPECT_EQ(a.Insert(1, String("two")), 1);
        EXPECT_EQ(a.Insert(0, String("zero")), 0);
        EXPECT_EQ(a.Insert(a.size(), String("four")), 4);

        ASSERT_EQ(a.size(), 5);
        EXPECT_STREQ(a[0].c_str(), "zero");
        EXPECT_STREQ(a[1].c_str(), "one");
        EXPECT_STREQ(a[2].c_str(), "two");
        EXPECT_STREQ(a[3].c_str(), "three");
        EXPECT_STREQ(a[4].c_str(), "four");
    }
}

TEST(Remove, RemovesFirstMiddleAndLastStrings) {
    Array<String> a{"one", "two", "three", "four"};

    a.Remove(1);
    ASSERT_EQ(a.size(), 3);
    EXPECT_STREQ(a[0].c_str(), "one");
    EXPECT_STREQ(a[1].c_str(), "three");
    EXPECT_STREQ(a[2].c_str(), "four");

    a.Remove(0);
    ASSERT_EQ(a.size(), 2);
    EXPECT_STREQ(a[0].c_str(), "three");
    EXPECT_STREQ(a[1].c_str(), "four");

    a.Remove(1);
    ASSERT_EQ(a.size(), 1);
    EXPECT_STREQ(a[0].c_str(), "three");

    a.Remove(0);
    EXPECT_EQ(a.size(), 0);
    a.Insert(String("new"));
    ASSERT_EQ(a.size(), 1);
    EXPECT_STREQ(a[0].c_str(), "new");
}

TEST(SubscriptOperator, AllowsModificationAndConstReading) {
    Array<int> a{10, 20};
    a[1] = 42;

    const Array<int>& values = a;
    EXPECT_EQ(values[0], 10);
    EXPECT_EQ(values[1], 42);
}

TEST(CopyConstructor, CreatesIndependentStrings) {
    Array<String> original{"one", "two"};
    Array<String> copy(original);

    original.Remove(0);

    ASSERT_EQ(copy.size(), 2);
    EXPECT_STREQ(copy[0].c_str(), "one");
    EXPECT_STREQ(copy[1].c_str(), "two");
    ASSERT_EQ(original.size(), 1);
    EXPECT_STREQ(original[0].c_str(), "two");
}

TEST(CopyAssignment, ReplacesContentsWithIndependentStrings) {
    Array<String> original{"one", "two"};
    Array<String> copy{"old"};

    copy = original;
    original.Remove(1);

    ASSERT_EQ(copy.size(), 2);
    EXPECT_STREQ(copy[0].c_str(), "one");
    EXPECT_STREQ(copy[1].c_str(), "two");
    ASSERT_EQ(original.size(), 1);
    EXPECT_STREQ(original[0].c_str(), "one");
}

TEST(MoveConstructor, TransfersStringsAndAllowsSourceReuse) {
    Array<String> original{"one", "two"};
    Array<String> moved(std::move(original));

    EXPECT_EQ(original.size(), 0);
    ASSERT_EQ(moved.size(), 2);
    EXPECT_STREQ(moved[0].c_str(), "one");
    EXPECT_STREQ(moved[1].c_str(), "two");

    original.Insert(String("new"));
    ASSERT_EQ(original.size(), 1);
    EXPECT_STREQ(original[0].c_str(), "new");
    EXPECT_STREQ(moved[0].c_str(), "one");
}

TEST(MoveAssignment, ReplacesContentsWithMovedStrings) {
    Array<String> original{"one", "two"};
    Array<String> moved{"old"};

    moved = std::move(original);

    EXPECT_EQ(original.size(), 0);
    ASSERT_EQ(moved.size(), 2);
    EXPECT_STREQ(moved[0].c_str(), "one");
    EXPECT_STREQ(moved[1].c_str(), "two");
}

TEST(Swap, ExchangesContentsAndSizes) {
    Array<int> first{10, 20};
    Array<int> second{30};

    first.Swap(second);

    ASSERT_EQ(first.size(), 1);
    EXPECT_EQ(first[0], 30);
    ASSERT_EQ(second.size(), 2);
    EXPECT_EQ(second[0], 10);
    EXPECT_EQ(second[1], 20);
}

TEST(iterator, VisitsAndChangesEveryElement) {
    Array<int> a{10, 20, 30};
    auto it = a.iterator();

    for (int expected : {10, 20, 30}) {
        ASSERT_TRUE(it.hasNext());
        EXPECT_EQ(it.get(), expected);
        it.set(expected + 1);
        it.next();
    }

    EXPECT_FALSE(it.hasNext());
    EXPECT_EQ(a[0], 11);
    EXPECT_EQ(a[1], 21);
    EXPECT_EQ(a[2], 31);
}

TEST(reverseIterator, VisitsConstElementsInReverseOrder) {
    const Array<int> a{10, 20, 30};
    auto it = a.reverseIterator();

    for (int expected : {30, 20, 10}) {
        ASSERT_TRUE(it.hasNext());
        EXPECT_EQ(it.get(), expected);
        it.next();
    }

    EXPECT_FALSE(it.hasNext());
}

TEST(begin, SupportsMutableAndConstRangeIteration) {
    Array<int> a{1, 2, 3};
    for (int& value : a) {
        value *= 2;
    }

    const Array<int>& values = a;
    int index = 0;
    for (int value : values) {
        ASSERT_LT(index, 3);
        EXPECT_EQ(value, (index + 1) * 2);
        ++index;
    }
    EXPECT_EQ(index, 3);
}

TEST(Destructor, ReleasesAllocatedStringMemory) {
    const int before = String::allocations;
    {
        String value("hello");
        EXPECT_EQ(String::allocations, before + 1);
        {
            Array<String> a(1);
            EXPECT_EQ(String::allocations, before + 1);

            for (int i = 0; i < 10; ++i) {
                a.Insert(value);
            }
            EXPECT_EQ(String::allocations, before + 11);

            a.Remove(0);
            EXPECT_EQ(String::allocations, before + 10);
        }
        EXPECT_EQ(String::allocations, before + 1);
        EXPECT_STREQ(value.c_str(), "hello");
    }
    EXPECT_EQ(String::allocations, before);
}
