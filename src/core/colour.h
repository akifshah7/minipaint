#pragma once

#include <cstdint>
#include <cstring>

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

// How many of the `count` colours at `colours` are `colour`, from the first
// one up to the first that is not. For long stretches of one colour, which is
// what a flat area of a picture is: these are looked at sixteen at a time.
inline int count_leading(const Colour* colours, int count, Colour colour) {
    static_assert(sizeof(Colour) == 4, "a colour is four bytes, one for each channel");
    std::uint32_t wanted;
    std::memcpy(&wanted, &colour, sizeof wanted);
    // A stretch that ends within a few pixels is not worth a block.
    int same = 0;
    while (same < count && same < 4 && colours[same] == colour) {
        ++same;
    }
    if (same < 4) {
        return same;
    }
    // Nothing leaves the inner loop early, so the compiler can compare the
    // sixteen side by side.
    while (count - same >= 16) {
        std::uint32_t block[16];
        std::memcpy(block, colours + same, sizeof block);
        std::uint32_t differing = 0;
        for (const std::uint32_t one : block) {
            differing |= one ^ wanted;
        }
        if (differing != 0) {
            break;
        }
        same += 16;
    }
    while (same < count && colours[same] == colour) {
        ++same;
    }
    return same;
}

constexpr Colour kBlack{0, 0, 0, 255};
constexpr Colour kWhite{255, 255, 255, 255};
constexpr Colour kTransparent{0, 0, 0, 0};

}  // namespace minipaint
