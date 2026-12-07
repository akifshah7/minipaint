#include "core/checksum.h"

#include <algorithm>
#include <array>

namespace minipaint {

namespace {

std::array<std::uint32_t, 256> make_crc_table() {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t n = 0; n < 256; ++n) {
        std::uint32_t c = n;
        for (int bit = 0; bit < 8; ++bit) {
            c = (c & 1) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        }
        table[n] = c;
    }
    return table;
}

}  // namespace

std::uint32_t crc32(const std::uint8_t* data, std::size_t size, std::uint32_t so_far) {
    static const std::array<std::uint32_t, 256> table = make_crc_table();
    std::uint32_t c = ~so_far;
    for (std::size_t i = 0; i < size; ++i) {
        c = table[(c ^ data[i]) & 0xFF] ^ (c >> 8);
    }
    return ~c;
}

std::uint32_t adler32(const std::uint8_t* data, std::size_t size, std::uint32_t so_far) {
    constexpr std::uint32_t kModulus = 65521;
    // The longest run of bytes whose sums still fit in 32 bits before a reduction.
    constexpr std::size_t kRun = 5552;
    std::uint32_t a = so_far & 0xFFFF;
    std::uint32_t b = so_far >> 16;
    while (size > 0) {
        const std::size_t run = std::min(size, kRun);
        for (std::size_t i = 0; i < run; ++i) {
            a += data[i];
            b += a;
        }
        a %= kModulus;
        b %= kModulus;
        data += run;
        size -= run;
    }
    return (b << 16) | a;
}

}  // namespace minipaint
