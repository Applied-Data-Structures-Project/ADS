template <typename T>
void Stack<T>::grow() {
    int newCapacity = capacity * 2;
    T* newArr = new T[newCapacity];

    for (int i = 0; i < count; i++) {
        newArr[i] = arr[i];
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
        delete[] arr;
        capacity = other.capacity;
        count = other.count;
        arr = new T[capacity];
        for (int i = 0; i < count; i++) {
            arr[i] = other.arr[i];
        }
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
        grow();
    }
    arr[count] = val;
    count++;
}

template <typename T>
void Stack<T>::pop() {
    if (count == 0) return;
    count--;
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
