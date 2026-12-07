// What can be said about the compressor's output without decompressing it.
// That it decompresses to the right bytes is checked by test_inflate, with
// our own decompressor, and by test_png_convert, which has ImageMagick read
// pictures written with it.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "check.h"
#include "core/checksum.h"
#include "core/deflate.h"

using minipaint::adler32;
using minipaint::Deflater;
using minipaint::zlib_compress;

using Bytes = std::vector<std::uint8_t>;

// Bytes that look random but are the same on every run.
static Bytes noise(std::size_t size, std::uint32_t seed) {
    Bytes data(size);
    for (std::uint8_t& byte : data) {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        byte = static_cast<std::uint8_t>(seed >> 11);
    }
    return data;
}

// Something like a picture: runs of a few values, many of them repeating
// what came `stride` bytes earlier, with a little noise mixed in.
static Bytes picture_like(std::size_t size, std::size_t stride, std::uint32_t seed) {
    const Bytes random = noise(size, seed);
    Bytes data(size);
    for (std::size_t i = 0; i < size; ++i) {
        const std::uint8_t r = random[i];
        if (r < 6) {
            data[i] = random[size - 1 - i];
        } else if (r < 40 || i < stride) {
            data[i] = static_cast<std::uint8_t>(r % 5 * 50);
        } else {
            data[i] = data[i - stride];
        }
    }
    return data;
}

static Bytes compress_in_pieces(const Bytes& data, std::size_t piece) {
    Bytes out;
    Deflater deflater(out);
    for (std::size_t at = 0; at < data.size(); at += piece) {
        deflater.write(data.data() + at, std::min(piece, data.size() - at));
    }
    deflater.finish();
    return out;
}

static std::uint32_t last_four_bytes(const Bytes& stream) {
    const std::size_t n = stream.size();
    return static_cast<std::uint32_t>(stream[n - 4]) << 24 | static_cast<std::uint32_t>(stream[n - 3]) << 16 |
           static_cast<std::uint32_t>(stream[n - 2]) << 8 | static_cast<std::uint32_t>(stream[n - 1]);
}

static void empty_input_is_one_empty_block() {
    // Header, a final fixed-codes block holding only the end-of-block code, Adler-32 of nothing.
    const Bytes expected = {0x78, 0x9C, 0x03, 0x00, 0x00, 0x00, 0x00, 0x01};
    CHECK(zlib_compress(nullptr, 0) == expected);

    Bytes out;
    Deflater deflater(out);
    deflater.finish();
    CHECK(out == expected);
}

static void short_inputs_give_the_bits_the_format_calls_for() {
    // Worked out by hand from RFC 1951 with the fixed codes. Bits fill each
    // byte from the bottom; Huffman codes go in top bit first.
    //   1, 01          final block, fixed codes
    //   10010001       literal 'a' (0x30 + 97)
    //   0000000        end of block
    const Bytes one_letter = {0x78, 0x9C, 0x4B, 0x04, 0x00, 0x00, 0x62, 0x00, 0x62};
    CHECK(zlib_compress(reinterpret_cast<const std::uint8_t*>("a"), 1) == one_letter);

    //   1, 01          final block, fixed codes
    //   10010001       literal 'a'
    //   0000111        length 9 (symbol 263)
    //   00000          distance 1
    //   0000000        end of block
    const Bytes ten_letters = {0x78, 0x9C, 0x4B, 0x84, 0x03, 0x00, 0x14, 0xE1, 0x03, 0xCB};
    CHECK(zlib_compress(reinterpret_cast<const std::uint8_t*>("aaaaaaaaaa"), 10) == ten_letters);

    //   1, 01          final block, fixed codes
    //   00110000       literal 0
    //   0000010        length 4 (symbol 258)
    //   00000          distance 1
    //   0000000        end of block
    const Bytes five_zeros = {0x78, 0x9C, 0x63, 0x00, 0x01, 0x00, 0x00, 0x05, 0x00, 0x01};
    const std::uint8_t zeros[5] = {};
    CHECK(zlib_compress(zeros, 5) == five_zeros);
}

static void stream_starts_with_the_zlib_header_and_ends_with_the_checksum() {
    const Bytes inputs[] = {noise(1, 1), noise(1000, 2), picture_like(50000, 401, 3), Bytes(300000, 7),
                            noise(200000, 4)};
    for (const Bytes& data : inputs) {
        const Bytes stream = zlib_compress(data.data(), data.size());
        CHECK(stream.size() >= 8);
        CHECK(stream[0] == 0x78);  // deflate, 32K window
        CHECK((stream[0] * 256 + stream[1]) % 31 == 0);
        CHECK((stream[1] & 0x20) == 0);  // no preset dictionary
        CHECK(last_four_bytes(stream) == adler32(data.data(), data.size()));
    }
}

static void bytes_that_do_not_compress_are_stored_as_they_are() {
    // One stored block: a byte with the final-block bit, the length, the
    // length with every bit flipped, then the bytes themselves.
    const Bytes data = noise(1000, 77);
    const Bytes stream = zlib_compress(data.data(), data.size());
    CHECK(stream.size() == 2 + 5 + 1000 + 4);
    if (stream.size() == 2 + 5 + 1000 + 4) {
        CHECK(stream[2] == 0x01);
        CHECK(stream[3] == 0xE8 && stream[4] == 0x03);
        CHECK(stream[5] == 0x17 && stream[6] == 0xFC);
        CHECK(std::equal(data.begin(), data.end(), stream.begin() + 7));
    }

    // However long the input, it never grows by more than a few bytes for
    // every 32K: a zlib stream costs 6 bytes and each stored block 5.
    for (const int size : {1, 2, 3, 100, 32768, 65535, 65536, 70000, 500000}) {
        const Bytes big = noise(static_cast<std::size_t>(size), 5);
        const std::size_t compressed = zlib_compress(big.data(), big.size()).size();
        CHECK(compressed <= big.size() + 6 + 5 * (big.size() / 32768 + 1));
    }
}

static void repetitive_bytes_shrink() {
    // A run of one value is the best case: every copy takes in 258 bytes and
    // costs two bits, so a megabyte comes to about a kilobyte.
    const Bytes flat(1 << 20, 0xFF);
    const std::size_t flat_size = zlib_compress(flat.data(), flat.size()).size();
    CHECK(flat_size < 1100);

    // A short pattern repeated.
    Bytes pattern;
    for (int i = 0; i < 50000; ++i) {
        const std::uint8_t pixel[4] = {static_cast<std::uint8_t>(i % 2 * 255), 0x80, 0x40, 0xFF};
        pattern.insert(pattern.end(), pixel, pixel + 4);
    }
    CHECK(zlib_compress(pattern.data(), pattern.size()).size() < 400);

    // A block of noise that comes back 30000 bytes later is a copy, not new noise.
    const Bytes block = noise(30000, 9);
    Bytes repeated = block;
    repeated.insert(repeated.end(), block.begin(), block.end());
    repeated.insert(repeated.end(), block.begin(), block.end());
    const std::size_t repeated_size = zlib_compress(repeated.data(), repeated.size()).size();
    CHECK(repeated_size > 30000);
    CHECK(repeated_size < 30000 + 1000);

    // Few different values and no long repeats to copy, so that short codes
    // must do most of the work. Bytes that are each one of four values need
    // little more than two bits, not eight.
    Bytes four_values = noise(100000, 11);
    for (std::uint8_t& byte : four_values) {
        byte &= 3;
    }
    CHECK(zlib_compress(four_values.data(), four_values.size()).size() < 100000 / 3);

    const Bytes picture = picture_like(400000, 1601, 13);
    CHECK(zlib_compress(picture.data(), picture.size()).size() < picture.size() / 3);
}

static void cutting_the_input_up_changes_nothing() {
    // Long enough to fill the compressor's buffer several times over.
    const Bytes inputs[] = {
        picture_like(700000, 2561, 21),
        noise(300000, 22),
        Bytes(600000, 0),
        picture_like(131072, 7, 23),
        picture_like(262, 5, 24),
        noise(3, 25),
    };
    const std::size_t pieces[] = {1, 2, 3, 7, 261, 262, 263, 4096, 32768, 65536, 131071, 131072, 131073, 250000};
    for (const Bytes& data : inputs) {
        const Bytes whole = zlib_compress(data.data(), data.size());
        for (const std::size_t piece : pieces) {
            CHECK(compress_in_pieces(data, piece) == whole);
        }

        // Pieces of uneven sizes, some of them empty.
        Bytes out;
        Deflater deflater(out);
        std::size_t at = 0;
        std::uint32_t step = 1;
        while (at < data.size()) {
            step = step * 1103515245u + 12345u;
            const std::size_t wanted = (step >> 16) % 5 == 0 ? 0 : (step >> 8) % 40000;
            const std::size_t piece = std::min(wanted, data.size() - at);
            deflater.write(data.data() + at, piece);
            at += piece;
        }
        deflater.finish();
        CHECK(out == whole);
    }
}

static void output_is_appended_to_what_is_there() {
    const Bytes data = picture_like(5000, 33, 31);
    Bytes out = {1, 2, 3};
    Deflater deflater(out);
    deflater.write(data.data(), data.size());
    deflater.finish();
    const Bytes stream = zlib_compress(data.data(), data.size());
    CHECK(out.size() == 3 + stream.size());
    CHECK(out[0] == 1 && out[1] == 2 && out[2] == 3);
    CHECK(std::equal(stream.begin(), stream.end(), out.begin() + 3));
}

int main() {
    empty_input_is_one_empty_block();
    short_inputs_give_the_bits_the_format_calls_for();
    stream_starts_with_the_zlib_header_and_ends_with_the_checksum();
    bytes_that_do_not_compress_are_stored_as_they_are();
    repetitive_bytes_shrink();
    cutting_the_input_up_changes_nothing();
    output_is_appended_to_what_is_there();
    return check_result();
}
