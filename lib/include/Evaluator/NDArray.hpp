#pragma once

#include <cstddef>
#include <array>

namespace poker::types {

template <typename T, std::size_t... D>
struct NDArrayImpl;

// recursion case, peel off first dimension D0
template<typename T, std::size_t D0, std::size_t... D>
struct NDArrayImpl<T, D0, D...> {
	using type = std::array<typename NDArrayImpl<T, D...>::type, D0>;
};

// base case
template <typename T, std::size_t D> struct NDArrayImpl<T, D> {
  using type = std::array<T, D>;
};

template <typename T, std::size_t... D> using NDArray = NDArrayImpl<T, D...>::type;

} // namespace poker::types