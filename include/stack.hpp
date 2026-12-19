#pragma once

// Array-backed stack (last in, first out).
// pop, top, empty, size and clear are O(1); push is O(1) amortized because
// grow() doubles the array only when it is full.
#include <stdexcept>
#include <limits>
#include <utility>

template <typename T>
class Stack {
private:
    T* arr;        // Dynamic array storing stack items
    int capacity;  // Maximum capacity of current array
    int count;     // Number of items currently in the stack

    void grow();   // doubles the array, preserving item order (bottom to top)

public:
    explicit Stack(int initialCapacity = 10);
    Stack(const Stack& other);
    Stack& operator=(const Stack& other);
    // Added move operations so transferring a Stack avoids deep copies.
    Stack(Stack&& other) noexcept;
    Stack& operator=(Stack&& other) noexcept;
    ~Stack();

    void push(const T& val);
    void pop();
    T& top();
    const T& top() const;
    bool empty() const;
    int size() const;
    void clear();
};

#include "stack.tpp"   // function bodies
