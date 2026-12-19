// heap.tpp: the bodies of the functions declared in heap.hpp.
// Templates must be visible wherever they are used, so heap.hpp includes
// this file at its end instead of compiling it as a separate .cpp.
// Do not include this file directly; include "heap.hpp".

template <typename T, typename Compare>
void Heap<T, Compare>::grow() {
    // Guard against signed int overflow before doubling capacity.
    if (capacity > std::numeric_limits<int>::max() / 2) {
        throw std::length_error("Heap capacity overflow");
    }
    // make a bigger array, copy everything, delete the old one
    int newCapacity = capacity * 2;
    T* newItems = new T[newCapacity];
    for (int index = 0; index < count; index++) {
        newItems[index] = std::move(items[index]);
    }
    delete[] items;
    items = newItems;
    capacity = newCapacity;
}

template <typename T, typename Compare>
void Heap<T, Compare>::siftUp(int index) {
    // keep swapping with the parent while we have higher priority
    while (index > 0) {
        int parentIndex = (index - 1) / 2;
        if (higherPriority(items[index], items[parentIndex])) {
            T temporary = items[index];
            items[index] = items[parentIndex];
            items[parentIndex] = temporary;
            index = parentIndex;
        } else {
            break;
        }
    }
}

template <typename T, typename Compare>
void Heap<T, Compare>::siftDown(int index) {
    // keep swapping with the stronger child while a child has higher priority
    while (true) {
        // Use long long math so 2 * index + 1/+2 cannot overflow int on huge heaps.
        long long leftLL = 2LL * index + 1LL;
        long long rightLL = leftLL + 1LL;
        int bestIndex = index;

        // check the left child (only if it exists)
        if (leftLL < count && higherPriority(items[leftLL], items[bestIndex])) {
            bestIndex = static_cast<int>(leftLL);
        }
        // check the right child (only if it exists)
        if (rightLL < count && higherPriority(items[rightLL], items[bestIndex])) {
            bestIndex = static_cast<int>(rightLL);
        }
        // no child is better so the item is in the right place
        if (bestIndex == index) {
            break;
        }

        T temporary = items[index];
        items[index] = items[bestIndex];
        items[bestIndex] = temporary;
        index = bestIndex;
    }
}

template <typename T, typename Compare>
Heap<T, Compare>::Heap(int initialCapacity) {
    // the array must hold at least one item
    if (initialCapacity < 1) {
        initialCapacity = 1;
    }
    capacity = initialCapacity;
    count = 0;
    items = new T[capacity];
}

template <typename T, typename Compare>
Heap<T, Compare>::Heap(const Heap& other) {
    // copy constructor: make our own array so two heaps never share memory
    capacity = other.capacity;
    count = other.count;
    higherPriority = other.higherPriority;
    items = new T[capacity];
    for (int index = 0; index < count; index++) {
        items[index] = other.items[index];
    }
}

template <typename T, typename Compare>
Heap<T, Compare>& Heap<T, Compare>::operator=(const Heap& other) {
    // assignment: skip if it is the same heap otherwise copy like above
    if (this != &other) {
        // Allocate and copy before deleting old items so a failed allocation leaves this heap valid.
        T* newItems = new T[other.capacity];
        for (int index = 0; index < other.count; index++) {
            newItems[index] = other.items[index];
        }
        delete[] items;
        items = newItems;
        capacity = other.capacity;
        count = other.count;
        higherPriority = other.higherPriority;
    }
    return *this;
}

// Move constructor steals the buffer in O(1) and leaves other safe to destroy.
template <typename T, typename Compare>
Heap<T, Compare>::Heap(Heap&& other) noexcept
    : items(other.items), count(other.count), capacity(other.capacity),
      higherPriority(std::move(other.higherPriority)) {
    other.items = nullptr;
    other.count = 0;
    other.capacity = 0;
}

// Move assignment transfers ownership in O(1) without deep copying.
template <typename T, typename Compare>
Heap<T, Compare>& Heap<T, Compare>::operator=(Heap&& other) noexcept {
    if (this != &other) {
        delete[] items;
        items = other.items;
        count = other.count;
        capacity = other.capacity;
        higherPriority = std::move(other.higherPriority);
        other.items = nullptr;
        other.count = 0;
        other.capacity = 0;
    }
    return *this;
}

template <typename T, typename Compare>
Heap<T, Compare>::~Heap() {
    delete[] items;
}

template <typename T, typename Compare>
int Heap<T, Compare>::size() const {
    return count;
}

template <typename T, typename Compare>
bool Heap<T, Compare>::isEmpty() const {
    return count == 0;
}

template <typename T, typename Compare>
void Heap<T, Compare>::push(const T& item) {
    // make room if the array is full
    if (count == capacity) {
        // Copy item first so pushing a reference into this heap cannot read freed memory after grow().
        T copy = item;
        grow();
        items[count] = std::move(copy);
    } else {
        // put the item at the end then move it up to its place
        items[count] = item;
    }
    siftUp(count);
    count++;
}

template <typename T, typename Compare>
bool Heap<T, Compare>::peek(T& result) const {
    // nothing to look at in an empty heap
    if (count == 0) {
        return false;
    }
    // the top item is always at index 0
    result = items[0];
    return true;
}

template <typename T, typename Compare>
bool Heap<T, Compare>::pop(T& result) {
    // nothing to remove from an empty heap
    if (count == 0) {
        return false;
    }
    // save the top item to give back
    result = items[0];
    // move the last item to the top then move it down to its place
    count--;
    // Avoid self-assignment when popping the final element and clear the vacated slot.
    if (count > 0) {
        items[0] = std::move(items[count]);
        items[count] = T();
        siftDown(0);
    } else {
        items[0] = T();
    }
    return true;
}

template <typename T, typename Compare>
bool Heap<T, Compare>::getAt(int index, T& result) const {
    // reads the item at an array position (used to search the heap)
    if (index < 0 || index >= count) {
        return false;
    }
    result = items[index];
    return true;
}

template <typename T, typename Compare>
bool Heap<T, Compare>::updateAt(int index, const T& newValue) {
    if (index < 0 || index >= count) {
        return false;
    }
    // overwrite the item then fix the heap in both directions
    // (only one of the two will actually move something)
    items[index] = newValue;
    siftUp(index);
    siftDown(index);
    return true;
}

template <typename T, typename Compare>
bool Heap<T, Compare>::removeAt(int index) {
    if (index < 0 || index >= count) {
        return false;
    }
    count--;
    // if we removed the last item there is nothing to fix
    if (index == count) {
        return true;
    }
    // fill the empty spot with the last item then fix the heap
    items[index] = items[count];
    siftUp(index);
    siftDown(index);
    return true;
}

template <typename T, typename Compare>
void Heap<T, Compare>::buildFromArray(const T* array, int length) {
    // Reject negative lengths or a null array when length > 0 to avoid corruption/crash.
    if (length < 0) {
        throw std::invalid_argument("Heap buildFromArray length cannot be negative");
    }
    if (length > 0 && array == nullptr) {
        throw std::invalid_argument("Heap buildFromArray array cannot be null");
    }
    // Allocate and copy BEFORE deleting old items (safe against exceptions and aliasing).
    int newCapacity = (length < 1) ? 1 : length;
    T* newItems = new T[newCapacity];
    for (int index = 0; index < length; index++) {
        newItems[index] = array[index];
    }
    delete[] items;
    items = newItems;
    capacity = newCapacity;
    count = length;
    // fix the heap from the last parent up to the root
    for (int index = count / 2 - 1; index >= 0; index--) {
        siftDown(index);
    }
}

template <typename T, typename Compare>
void Heap<T, Compare>::clear() {
    // just forget the items the array stays allocated
    count = 0;
}
