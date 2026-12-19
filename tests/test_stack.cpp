// test_stack.cpp
// Unit tests for generic array-backed Stack<T> (include/stack.{hpp,tpp}).

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

#include "stack.hpp"

using namespace std;

static void check(bool condition, const string& label) {
    if (!condition) {
        cerr << "FAILED: " << label << "\n";
        exit(1);
    }
}

int main() {
    // 1. Empty behavior & safe pop
    Stack<int> empty(0); // clamps initial capacity to 10
    check(empty.empty(), "new stack is empty");
    check(empty.size() == 0, "new stack size is 0");
    empty.pop();
    check(empty.empty(), "pop on empty is safe no-op");

    bool threwOnTop = false;
    try {
        (void)empty.top();
    } catch (const out_of_range&) {
        threwOnTop = true;
    }
    check(threwOnTop, "top on empty throws out_of_range");

    const Stack<int>& constEmpty = empty;
    bool threwOnConstTop = false;
    try {
        (void)constEmpty.top();
    } catch (const out_of_range&) {
        threwOnConstTop = true;
    }
    check(threwOnConstTop, "const top on empty throws out_of_range");

    // 2. LIFO ordering & dynamic growth (50 items starting from cap 2)
    Stack<int> nums(2);
    for (int i = 1; i <= 50; i++) {
        nums.push(i);
        check(nums.top() == i, "top tracks pushed item");
        check(nums.size() == i, "size tracks pushed count");
    }

    // 3. Copy constructor & assignment independence
    Stack<int> copied(nums);
    Stack<int> assigned(1);
    assigned = nums;
    nums.pop();
    check(nums.size() == 49 && nums.top() == 49, "original popped to 49");
    check(copied.size() == 50 && copied.top() == 50, "copy constructor is independent");
    check(assigned.size() == 50 && assigned.top() == 50, "copy assignment is independent");

    for (int i = 50; i >= 1; i--) {
        check(copied.top() == i, "LIFO pop matches reverse order");
        copied.pop();
    }
    check(copied.empty(), "stack empty after popping all items");

    // 4. Non-trivial std::string items & clear()
    Stack<string> words(2);
    words.push("CSCE 3201");
    words.push("ECON 2011");
    words.push("MACT 1121");
    check(words.top() == "MACT 1121", "string top matches");
    words.clear();
    check(words.empty() && words.size() == 0, "clear resets stack");

    words.push("POLS 2003");
    check(words.size() == 1 && words.top() == "POLS 2003", "stack reusable after clear");

    cout << "All stack tests passed.\n";
    return 0;
}
