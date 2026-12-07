#pragma once

#include <cstdint>

namespace minipaint {

struct Colour {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 0;
};

constexpr bool operator==(Colour x, Colour y) {
    return x.r == y.r && x.g == y.g && x.b == y.b && x.a == y.a;
}

constexpr bool operator!=(Colour x, Colour y) {
    return !(x == y);
}

constexpr Colour kBlack{0, 0, 0, 255};
constexpr Colour kWhite{255, 255, 255, 255};
constexpr Colour kTransparent{0, 0, 0, 0};

}  // namespace minipaint
