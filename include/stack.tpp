template <typename T>
void Stack<T>::grow() {
    // Guard against signed int overflow before doubling capacity.
    if (capacity > std::numeric_limits<int>::max() / 2) {
        throw std::length_error("Stack capacity overflow");
    }
    int newCapacity = capacity * 2;
    T* newArr = new T[newCapacity];

    for (int i = 0; i < count; i++) {
        newArr[i] = std::move(arr[i]);
    }

    delete[] arr;
    arr = newArr;
    capacity = newCapacity;
}

template <typename T>
Stack<T>::Stack(int initialCapacity) : capacity(initialCapacity), count(0) {
    if (capacity < 1) capacity = 10;
    arr = new T[capacity];
}

template <typename T>
Stack<T>::Stack(const Stack& other) : capacity(other.capacity), count(other.count) {
    arr = new T[capacity];
    for (int i = 0; i < count; i++) {
        arr[i] = other.arr[i];
    }
}

template <typename T>
Stack<T>& Stack<T>::operator=(const Stack& other) {
    if (this != &other) {
        // Allocate and copy before deleting old arr so a failed allocation leaves this stack intact.
        T* newArr = new T[other.capacity];
        for (int i = 0; i < other.count; i++) {
            newArr[i] = other.arr[i];
        }
        delete[] arr;
        arr = newArr;
        capacity = other.capacity;
        count = other.count;
    }
    return *this;
}

// Move constructor steals the buffer in O(1) and leaves other safe to destroy.
template <typename T>
Stack<T>::Stack(Stack&& other) noexcept
    : arr(other.arr), capacity(other.capacity), count(other.count) {
    other.arr = nullptr;
    other.capacity = 0;
    other.count = 0;
}

// Move assignment swaps ownership in O(1) without deep copying.
template <typename T>
Stack<T>& Stack<T>::operator=(Stack&& other) noexcept {
    if (this != &other) {
        delete[] arr;
        arr = other.arr;
        capacity = other.capacity;
        count = other.count;
        other.arr = nullptr;
        other.capacity = 0;
        other.count = 0;
    }
    return *this;
}

template <typename T>
Stack<T>::~Stack() {
    delete[] arr;
}

template <typename T>
void Stack<T>::push(const T& val) {
    if (count == capacity) {
        // Copy val first so s.push(s.top()) does not read freed memory after grow().
        T copy = val;
        grow();
        arr[count] = std::move(copy);
    } else {
        arr[count] = val;
    }
    count++;
}

template <typename T>
void Stack<T>::pop() {
    if (count == 0) return;
    count--;
    // Reset popped slot so heavy objects (e.g. course plans/strings) are released immediately.
    arr[count] = T();
}

template <typename T>
T& Stack<T>::top() {
    if (count == 0) {
        throw std::out_of_range("Stack is empty");
    }
    return arr[count - 1];
}

template <typename T>
const T& Stack<T>::top() const {
    if (count == 0) {
        throw std::out_of_range("Stack is empty");
    }
    return arr[count - 1];
}

template <typename T>
bool Stack<T>::empty() const {
    return count == 0;
}

template <typename T>
int Stack<T>::size() const {
    return count;
}

template <typename T>
void Stack<T>::clear() {
    count = 0;
}
