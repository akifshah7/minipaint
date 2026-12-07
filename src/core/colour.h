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

// What is seen where `top` lies over `below`: `top` itself where it is opaque
// or has nothing under it, `below` where `top` is fully see-through, and
// otherwise the two blended by top's alpha, to the nearest whole number.
constexpr Colour over(Colour below, Colour top) {
    if (top.a == 0) {
        return below;
    }
    if (top.a == 255 || below.a == 0) {
        return top;
    }
    // Each colour's share, and the alpha that comes out, all times 255.
    const std::uint32_t top_share = top.a * 255u;
    const std::uint32_t below_share = below.a * (255u - top.a);
    const std::uint32_t alpha = top_share + below_share;
    const auto channel = [&](std::uint32_t above, std::uint32_t under) {
        return static_cast<std::uint8_t>((above * top_share + under * below_share + alpha / 2) / alpha);
    };
    return Colour{channel(top.r, below.r), channel(top.g, below.g), channel(top.b, below.b),
                  static_cast<std::uint8_t>((alpha + 127) / 255)};
}

}  // namespace minipaint
