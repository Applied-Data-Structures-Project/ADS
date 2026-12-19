#pragma once

// Generic stable merge sort for our custom Vector<T>.
// O(n log n) worst-case time, O(n) auxiliary space, no STL containers.
//
// `comesBefore(a, b)` returns true when `a` must appear strictly before `b`.
// Stability: if neither comesBefore(a, b) nor comesBefore(b, a) is true (a tie),
// the element from the left half is placed first, preserving original order.

#include "vector.hpp"

namespace ads_detail {

template <typename T, typename Compare>
void mergeRange(Vector<T>& items, Vector<T>& scratch, int left, int mid, int right, Compare comesBefore);

template <typename T, typename Compare>
void mergeSortRange(Vector<T>& items, Vector<T>& scratch, int left, int right, Compare comesBefore);

} // namespace ads_detail

template <typename T, typename Compare>
void mergeSort(Vector<T>& items, Compare comesBefore);

#include "mergesort.tpp"   // function bodies
