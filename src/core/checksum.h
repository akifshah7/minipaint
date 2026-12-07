#pragma once

#include <cstddef>
#include <cstdint>

namespace minipaint {

// The two checksums a PNG file carries. Both can be worked out in pieces: pass
// the result so far back in to carry on with the next piece.

// CRC-32 as PNG uses it for every chunk.
std::uint32_t crc32(const std::uint8_t* data, std::size_t size, std::uint32_t so_far = 0);

// Adler-32, which closes the compressed pixel data.
std::uint32_t adler32(const std::uint8_t* data, std::size_t size, std::uint32_t so_far = 1);

}  // namespace minipaint
