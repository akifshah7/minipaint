#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace minipaint {

// Compresses bytes into a zlib stream, the form in which a PNG file holds its
// pixels: a two-byte header, deflate blocks, then the Adler-32 of the
// uncompressed bytes.
//
// The bytes can be handed over in pieces of any size. How they are cut up
// makes no difference to the result, and the memory used does not grow with
// the amount written.
class Deflater {
public:
    // The stream is appended to `out`, which must outlive the Deflater.
    explicit Deflater(std::vector<std::uint8_t>& out);
    ~Deflater();

    Deflater(const Deflater&) = delete;
    Deflater& operator=(const Deflater&) = delete;

    void write(const std::uint8_t* data, std::size_t size);

    // Writes `count` bytes that all have the value `byte`. The stream comes
    // out as it would from write with that many such bytes; this way they
    // need not exist anywhere, and their checksum takes no time.
    void write_repeated(std::uint8_t byte, std::size_t count);

    // Ends the stream. `out` is not a complete stream until this has been
    // called, once, after the last write.
    void finish();

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// The whole of `data` as one zlib stream.
std::vector<std::uint8_t> zlib_compress(const std::uint8_t* data, std::size_t size);

}  // namespace minipaint
