#pragma once

// Array-backed stack (last in, first out).
// pop, top, empty, size and clear are O(1); push is O(1) amortized because
// grow() doubles the array only when it is full.
#include <stdexcept>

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
