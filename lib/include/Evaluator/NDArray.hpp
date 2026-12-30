#pragma once

#include <array>
#include <cstddef>

namespace poker::types {

template <typename ElementType, std::size_t... Dimensions> struct NDArrayImpl;

template <typename ElementType, std::size_t FirstDimension, std::size_t... Dimensions>
struct NDArrayImpl<ElementType, FirstDimension, Dimensions...> {
  using type = std::array<typename NDArrayImpl<ElementType, Dimensions...>::type, FirstDimension>;
};

template <typename ElementType, std::size_t Dimension> struct NDArrayImpl<ElementType, Dimension> {
  using type = std::array<ElementType, Dimension>;
};

template <typename ElementType, std::size_t... Dimensions> using NDArray = NDArrayImpl<ElementType, Dimensions...>::type;

}
