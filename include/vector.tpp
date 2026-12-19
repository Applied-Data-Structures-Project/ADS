// vector.tpp: the bodies of the functions declared in vector.hpp.
// Templates must be visible wherever they are used, so vector.hpp includes
// this file at its end instead of compiling it as a separate .cpp.
// Do not include this file directly; include "vector.hpp".

template <class T>
Vector<T>::Vector() : arr(nullptr), s(0), c(0) {}

template <class T>
Vector<T>::Vector(int size) : arr(nullptr), s(size), c(size)
{
    // Reject negative sizes to prevent nullptr + negative pointer UB and underflow writes.
    if (size < 0)
        throw std::invalid_argument("Vector size cannot be negative");
    arr = (c > 0) ? new T[c] : nullptr;
    for (int i = 0; i < s; ++i)
        arr[i] = T();
}

template <class T>
Vector<T>::Vector(int size, const T &val) : arr(nullptr), s(size), c(size)
{
    // Reject negative sizes to prevent nullptr + negative pointer UB and underflow writes.
    if (size < 0)
        throw std::invalid_argument("Vector size cannot be negative");
    arr = (c > 0) ? new T[c] : nullptr;
    for (int i = 0; i < s; ++i)
        arr[i] = val;
}

template <class T>
Vector<T>::Vector(const Vector &other) : s(other.s), c(other.s)
{
    arr = (c > 0) ? new T[c] : nullptr;
    for (int i = 0; i < s; ++i)
        arr[i] = other.arr[i];
}

// Move constructor steals the buffer in O(1) so nested Vector reallocations do not deep copy.
template <class T>
Vector<T>::Vector(Vector &&other) noexcept : arr(other.arr), s(other.s), c(other.c)
{
    other.arr = nullptr;
    other.s = 0;
    other.c = 0;
}

template <class T>
Vector<T>::~Vector() { delete[] arr; }

template <class T>
T *Vector<T>::begin() { return arr; }

template <class T>
T *Vector<T>::end() { return arr + s; }

template <class T>
const T *Vector<T>::begin() const { return arr; }

template <class T>
const T *Vector<T>::end() const { return arr + s; }

template <class T>
Vector<T> &Vector<T>::operator=(const Vector &other)
{
    if (this != &other)
    {
        // Allocate and copy before deleting old arr so a failed allocation cannot leave a dangling pointer.
        T *new_arr = (other.s > 0) ? new T[other.s] : nullptr;
        for (int i = 0; i < other.s; ++i)
            new_arr[i] = other.arr[i];
        delete[] arr;
        arr = new_arr;
        s = other.s;
        c = other.s;
    }
    return *this;
}

// Move assignment transfers ownership in O(1) without deep copying.
template <class T>
Vector<T> &Vector<T>::operator=(Vector &&other) noexcept
{
    if (this != &other)
    {
        delete[] arr;
        arr = other.arr;
        s = other.s;
        c = other.c;
        other.arr = nullptr;
        other.s = 0;
        other.c = 0;
    }
    return *this;
}
template <class T>
T &Vector<T>::operator[](const int &idx)
{
    return arr[idx];
}

template <class T>
const T &Vector<T>::operator[](const int &idx) const
{
    return arr[idx];
}

template <class T>
T &Vector<T>::at(const int &idx)
{
    if (idx < s && idx >= 0)
        return arr[idx];
    throw std::out_of_range("Index is out of bounds");
}

template <class T>
int Vector<T>::size() const
{
    return s;
}

template <class T>
int Vector<T>::capacity() const
{
    return c;
}

template <class T>
void Vector<T>::erase()
{
    for (int i = 0; i < s; ++i)
        arr[i] = T();
    s = 0;
}

template <class T>
void Vector<T>::reserve(const int &new_cap)
{
    if (new_cap <= c)
        return;

    T *new_arr = new T[new_cap];
    for (int i = 0; i < s; ++i)
    {
        new_arr[i] = std::move(arr[i]); // Single pass copy
    }
    delete[] arr;
    arr = new_arr;
    c = new_cap;
}

template <class T>
void Vector<T>::resize(const int &size)
{
    // Reject negative sizes so s never becomes negative.
    if (size < 0)
        throw std::invalid_argument("Vector size cannot be negative");
    if (size > c)
    {
        reserve(size);
    }
    for (int i = s; i < size; ++i)
    {
        arr[i] = T();
    }
    s = size;
}

template <class T>
void Vector<T>::push_back(const T &item)
{
    if (s == c)
    {
        // Guard against signed int overflow before doubling capacity.
        if (c > std::numeric_limits<int>::max() / 2)
            throw std::length_error("Vector capacity overflow");
        // Copy item before reserve() frees arr so v.push_back(v[0]) is safe.
        T copy = item;
        reserve(c == 0 ? 1 : c * 2);
        arr[s++] = std::move(copy);
        return;
    }
    arr[s++] = item;
}

// Move overload avoids copying rvalue elements into the Vector.
template <class T>
void Vector<T>::push_back(T &&item)
{
    if (s == c)
    {
        if (c > std::numeric_limits<int>::max() / 2)
            throw std::length_error("Vector capacity overflow");
        // Move item to a local temporary before reserve() frees arr (safe for aliasing).
        T copy = std::move(item);
        reserve(c == 0 ? 1 : c * 2);
        arr[s++] = std::move(copy);
        return;
    }
    arr[s++] = std::move(item);
}

template <class T>
void Vector<T>::assign(const int &size, const T &val)
{
    // Reject negative sizes so s and c never become negative.
    if (size < 0)
        throw std::invalid_argument("Vector size cannot be negative");
    if (size > c)
    {
        // Allocate and fill before deleting old arr so exceptions or aliased val cannot corrupt state.
        T *new_arr = new T[size];
        for (int i = 0; i < size; ++i)
        {
            new_arr[i] = val;
        }
        delete[] arr;
        arr = new_arr;
        c = size;
        s = size;
        return;
    }
    s = size;
    for (int i = 0; i < s; ++i)
    {
        arr[i] = val;
    }
}
