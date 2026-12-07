#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace minipaint {

// Some bytes that are kept elsewhere.
struct ByteSpan {
    const std::uint8_t* data;
    std::size_t size;
};

// Decompresses a zlib stream, the reverse of Deflater, whichever compressor
// made it. The stream is `pieces` joined end to end, which is how a PNG file
// holds it. The decompressed bytes are handed to `sink` in order, some at a
// time, so the memory used does not grow with their number.
//
// Returns false, with the reason in `error`, if the stream is damaged or ends
// early. The sink may have been given bytes by then; they are not to be
// trusted. Whatever follows the end of the stream is ignored.
bool zlib_decompress(const std::vector<ByteSpan>& pieces,
                     const std::function<void(const std::uint8_t*, std::size_t)>& sink, std::string& error);

// The same for a stream in one piece, with the decompressed bytes put in
// `out` in place of what was there.
bool zlib_decompress(const std::uint8_t* data, std::size_t size, std::vector<std::uint8_t>& out, std::string& error);

}  // namespace minipaint
