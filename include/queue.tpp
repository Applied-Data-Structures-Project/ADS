// queue.tpp: the bodies of the functions declared in queue.hpp.
// Templates must be visible wherever they are used, so queue.hpp includes
// this file at its end instead of compiling it as a separate .cpp.
// Do not include this file directly; include "queue.hpp".

template <typename T>
void Queue<T>::grow() {
    // Guard against signed int overflow before doubling capacity.
    if (capacity > std::numeric_limits<int>::max() / 2) {
        throw std::length_error("Queue capacity overflow");
    }
    int newCapacity = capacity * 2;
    T* newArr = new T[newCapacity];

    // Copy elements in logical order from head to tail
    for (int i = 0; i < count; i++) {
        newArr[i] = arr[(head + i) % capacity];
    }

    delete[] arr;
    arr = newArr;
    capacity = newCapacity;
    head = 0;
    tail = count;
}

template <typename T>
Queue<T>::Queue(int initialCapacity) : capacity(initialCapacity), head(0), tail(0), count(0) {
    if (capacity < 1) capacity = 10;
    arr = new T[capacity];
}

template <typename T>
// Wrap tail with % capacity so copying a full queue does not set tail == capacity (heap overflow on pop+push).
Queue<T>::Queue(const Queue& other) : capacity(other.capacity), head(0), tail(other.count % other.capacity), count(other.count) {
    arr = new T[capacity];
    for (int i = 0; i < count; i++) {
        arr[i] = other.arr[(other.head + i) % other.capacity];
    }
}

template <typename T>
Queue<T>& Queue<T>::operator=(const Queue& other) {
    if (this != &other) {
        // Allocate and copy before deleting old arr so a failed allocation leaves this queue valid.
        T* newArr = new T[other.capacity];
        for (int i = 0; i < other.count; i++) {
            newArr[i] = other.arr[(other.head + i) % other.capacity];
        }
        delete[] arr;
        arr = newArr;
        capacity = other.capacity;
        count = other.count;
        head = 0;
        // Wrap tail with % capacity so assigning a full queue cannot write out of bounds later.
        tail = count % capacity;
    }
    return *this;
}

// Move constructor steals the buffer in O(1) and leaves other safe to destroy.
template <typename T>
Queue<T>::Queue(Queue&& other) noexcept
    : arr(other.arr), capacity(other.capacity), head(other.head), tail(other.tail), count(other.count) {
    other.arr = nullptr;
    other.capacity = 0;
    other.head = 0;
    other.tail = 0;
    other.count = 0;
}

// Move assignment swaps resources safely in O(1) without deep copying.
template <typename T>
Queue<T>& Queue<T>::operator=(Queue&& other) noexcept {
    if (this != &other) {
        delete[] arr;
        arr = other.arr;
        capacity = other.capacity;
        head = other.head;
        tail = other.tail;
        count = other.count;
        other.arr = nullptr;
        other.capacity = 0;
        other.head = 0;
        other.tail = 0;
        other.count = 0;
    }
    return *this;
}

template <typename T>
Queue<T>::~Queue() {
    delete[] arr;
}

template <typename T>
void Queue<T>::push(const T& val) {
    if (count == capacity) {
        // Copy val first so q.push(q.front()) does not read freed memory after grow().
        T copy = val;
        grow();
        arr[tail] = std::move(copy);
    } else {
        arr[tail] = val;
    }
    tail = (tail + 1) % capacity;
    count++;
}

template <typename T>
void Queue<T>::pop() {
    if (count == 0) return;
    // Clear the popped slot so large objects (e.g. strings) are released immediately.
    arr[head] = T();
    head = (head + 1) % capacity;
    count--;
}

template <typename T>
T& Queue<T>::front() {
    // Reject empty queue access instead of returning stale memory.
    if (count == 0) {
        throw std::out_of_range("Queue is empty");
    }
    return arr[head];
}

template <typename T>
const T& Queue<T>::front() const {
    // Reject empty queue access instead of returning stale memory.
    if (count == 0) {
        throw std::out_of_range("Queue is empty");
    }
    return arr[head];
}

template <typename T>
bool Queue<T>::empty() const {
    return count == 0;
}

template <typename T>
int Queue<T>::size() const {
    return count;
}

template <typename T>
void Queue<T>::clear() {
    head = 0;
    tail = 0;
    count = 0;
}
