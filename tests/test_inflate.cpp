// The decompressor: streams made by hand from the format's specification,
// streams made by zlib, everything our own compressor writes, and streams
// that are damaged or cut off.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "check.h"
#include "core/deflate.h"
#include "core/inflate.h"

using minipaint::ByteSpan;
using minipaint::zlib_compress;
using minipaint::zlib_decompress;

using Bytes = std::vector<std::uint8_t>;

static const char kEndsEarly[] = "the compressed data ends early";
static const char kNotValid[] = "the compressed data is not valid";
static const char kWrongChecksum[] = "the checksum of the compressed data does not match";

static Bytes bytes_of(const char* text) {
    return Bytes(text, text + std::strlen(text));
}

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

// Puts a stream together bit by bit.
struct Bits {
    Bytes bytes;
    int used = 0;  // bits of the last byte that are taken

    Bits& bit(int value) {
        if (used == 0) {
            bytes.push_back(0);
        }
        bytes.back() = static_cast<std::uint8_t>(bytes.back() | value << used);
        used = (used + 1) % 8;
        return *this;
    }

    // A number of `count` bits, lowest bit first, as everything but a
    // Huffman code goes into the stream.
    Bits& number(std::uint32_t value, int count) {
        for (int i = 0; i < count; ++i) {
            bit(static_cast<int>(value >> i & 1));
        }
        return *this;
    }

    // A Huffman code as it is written down, "110": its first bit first.
    Bits& code(const char* text) {
        for (; *text != '\0'; ++text) {
            bit(*text == '1' ? 1 : 0);
        }
        return *this;
    }

    // Whole bytes, starting on a byte boundary.
    Bits& whole(std::initializer_list<int> values) {
        used = 0;
        for (const int value : values) {
            bytes.push_back(static_cast<std::uint8_t>(value));
        }
        return *this;
    }
};

// A stream begun with the usual zlib header.
static Bits stream() {
    Bits bits;
    bits.whole({0x78, 0x9C});
    return bits;
}

// The start of a block that brings its own codes, set up for the two tests
// below. Its code for sending lengths has three codes: "0" for symbol 18 (a
// long run of zeros), and "10" and "11" for the two symbols given, which must
// be in rising order and be among 0, 1 and 2.
static Bits block_with_own_codes(int literal_codes, int distance_codes, int first_symbol, int second_symbol) {
    Bits bits = stream();
    bits.number(1, 1).number(2, 2);  // final block, own codes
    bits.number(static_cast<std::uint32_t>(literal_codes - 257), 5);
    bits.number(static_cast<std::uint32_t>(distance_codes - 1), 5);
    bits.number(14, 4);  // 18 lengths follow for the code that sends lengths
    // They come in this order, three bits each.
    const int order[18] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1};
    for (const int symbol : order) {
        bits.number(symbol == 18 ? 1 : symbol == first_symbol || symbol == second_symbol ? 2 : 0, 3);
    }
    return bits;
}

static bool decompresses_to(const Bytes& stream, const Bytes& expected) {
    Bytes out = {9, 9, 9};
    std::string error;
    return zlib_decompress(stream.data(), stream.size(), out, error) && out == expected;
}

// Whether the stream is refused, with that reason.
static bool refused(const Bytes& stream, const char* reason) {
    Bytes out;
    std::string error;
    return !zlib_decompress(stream.data(), stream.size(), out, error) && error == reason;
}

static void streams_made_by_hand_decompress() {
    // An empty block with the fixed codes.
    CHECK(decompresses_to({0x78, 0x9C, 0x03, 0x00, 0x00, 0x00, 0x00, 0x01}, {}));

    // One literal.
    CHECK(decompresses_to({0x78, 0x9C, 0x4B, 0x04, 0x00, 0x00, 0x62, 0x00, 0x62}, bytes_of("a")));

    // A literal, then a copy of 9 bytes from 1 back: the copy runs into what
    // it has itself just written.
    CHECK(decompresses_to({0x78, 0x9C, 0x4B, 0x84, 0x03, 0x00, 0x14, 0xE1, 0x03, 0xCB}, bytes_of("aaaaaaaaaa")));

    // A stored block: 5 bytes, 5 with every bit flipped, the bytes.
    CHECK(decompresses_to({0x78, 0x01, 0x01, 0x05, 0x00, 0xFA, 0xFF, 'h', 'e', 'l', 'l', 'o', 0x06, 0x2C, 0x02, 0x15},
                          bytes_of("hello")));

    // Three blocks: stored "ab", then 'c' with the fixed codes, then an
    // empty stored block to finish. Stored blocks start on a whole byte.
    Bits three = stream();
    three.number(0, 1).number(0, 2).whole({0x02, 0x00, 0xFD, 0xFF, 'a', 'b'});
    three.number(0, 1).number(1, 2).code("10010011").code("0000000");
    three.number(1, 1).number(0, 2).whole({0x00, 0x00, 0xFF, 0xFF});
    three.whole({0x02, 0x4D, 0x01, 0x27});
    CHECK(decompresses_to(three.bytes, bytes_of("abc")));

    // The fixed codes at their edges: literal 143 is the last with 8 bits,
    // 144 the first with 9, 255 the last literal; 258 bytes is the longest
    // copy (symbol 285), from as near as there is.
    Bits edges = stream();
    edges.number(1, 1).number(1, 2);
    edges.code("10111111").code("110010000").code("111111111");
    edges.code("11000101").code("00000");
    edges.code("0000000");
    Bytes expected = {143, 144, 255};
    expected.insert(expected.end(), 258, 255);
    Bytes out;
    std::string error;
    edges.whole({0, 0, 0, 0});
    // The checksum is not what this is about: only the bytes before it.
    CHECK(!zlib_decompress(edges.bytes.data(), edges.bytes.size(), out, error));
    CHECK(error == kWrongChecksum);
    CHECK(out == expected);
}

static void blocks_with_their_own_codes_decompress() {
    // 257 literal codes, of which 'a' and the end of the block have one bit
    // each, and one distance code, of no bits, as a block with no copies has.
    Bits no_copies = block_with_own_codes(257, 1, 0, 1);
    no_copies.code("0").number(97 - 11, 7);   // 97 zeros: bytes 0 to 96 are not used
    no_copies.code("11");                     // 'a': 1 bit
    no_copies.code("0").number(138 - 11, 7);  // 158 zeros in two runs: 98 to 255
    no_copies.code("0").number(20 - 11, 7);
    no_copies.code("11");                     // end of block: 1 bit
    no_copies.code("10");                     // the distance code: 0 bits
    no_copies.code("0").code("0").code("0").code("1");  // a a a, end of block
    no_copies.whole({0x02, 0x49, 0x01, 0x24});
    CHECK(decompresses_to(no_copies.bytes, bytes_of("aaa")));

    // 258 literal codes: 'a' with one bit, the end of the block and a copy of
    // 3 bytes with two bits each. The one distance code has one bit, which
    // leaves the other value of that bit meaning nothing.
    const auto one_distance = [](const char* distance) {
        Bits bits = block_with_own_codes(258, 1, 1, 2);
        bits.code("0").number(97 - 11, 7);
        bits.code("10");  // 'a': 1 bit
        bits.code("0").number(138 - 11, 7);
        bits.code("0").number(20 - 11, 7);
        bits.code("11").code("11");  // end of block and the copy: 2 bits each
        bits.code("10");             // the distance code: 1 bit
        bits.code("0").code("11").code(distance).code("10");  // a, copy 3 from 1 back, end of block
        bits.whole({0x03, 0xCE, 0x01, 0x85});
        return bits.bytes;
    };
    CHECK(decompresses_to(one_distance("0"), bytes_of("aaaa")));
    CHECK(refused(one_distance("1"), kNotValid));
}

static void streams_made_by_zlib_decompress() {
    // zlib at its highest setting: one block with its own codes.
    const Bytes pi = {
        0x78, 0xDA, 0x15, 0x8F, 0xC9, 0x11, 0x00, 0x31, 0x08, 0xC3, 0x3A, 0xDA, 0xC1, 0x07, 0x57, 0xFF,
        0x8D, 0x2D, 0x79, 0x65, 0x12, 0x2C, 0xA3, 0xE8, 0x83, 0x91, 0xCB, 0x4A, 0xE5, 0x6C, 0xAF, 0xA8,
        0x71, 0xB1, 0x2C, 0x8D, 0xD8, 0x9B, 0xC1, 0x19, 0x63, 0x1B, 0xB5, 0xDA, 0x55, 0x27, 0x22, 0x87,
        0xB1, 0xED, 0xB5, 0x0F, 0x54, 0xF4, 0xA0, 0x1C, 0xC5, 0x29, 0xC6, 0xEC, 0xDE, 0x31, 0x21, 0x0F,
        0x53, 0x26, 0xD0, 0x51, 0xBD, 0x43, 0x78, 0x62, 0x2A, 0x21, 0xCE, 0x21, 0x55, 0xEE, 0xD8, 0xDB,
        0xE4, 0x8A, 0xCD, 0x7C, 0x8D, 0x14, 0xFA, 0x90, 0x5C, 0xC7, 0x80, 0xE3, 0xC1, 0xB1, 0x7E, 0xEB,
        0x8D, 0x60, 0x07, 0x2E, 0x9E, 0xD7, 0x17, 0x99, 0xB9, 0x75, 0x20, 0xB9, 0x9E, 0x4D, 0xAF, 0x42,
        0x83, 0xF7, 0x74, 0xA6, 0x38, 0xB1, 0xAC, 0xCA, 0x95, 0x2E, 0xF2, 0x7A, 0xEE, 0x7A, 0x2E, 0x52,
        0x4F, 0xF5, 0x08, 0x95, 0x6C, 0xF0, 0xDA, 0x62, 0xE1, 0x37, 0xBA, 0xF4, 0x7D, 0xE2, 0x3C, 0x4E,
        0xB9, 0x10, 0x4E, 0x8B, 0xF5, 0x10, 0x48, 0xAB, 0x8A, 0x66, 0x05, 0x7D, 0x61, 0xB0, 0xF5, 0x03,
        0xAC, 0xFE, 0x3D, 0xDB,
    };
    CHECK(decompresses_to(
        pi, bytes_of("3.14159265358979323846264338327950288419716939937510582097494459230781640628620899862803482534"
                     "21170679821480865132823066470938446095505822317253594081284811174502841027019385211055596446"
                     "22948954930381964428810975665933446128475648233786783165271201909145648566923460348610454326"
                     "64821339360726024914127"
                     "3")));

    // zlib's own way of writing five zero bytes, and "hello" from zlib set not to compress.
    CHECK(decompresses_to({0x78, 0x9C, 0x63, 0x60, 0x00, 0x02, 0x00, 0x00, 0x05, 0x00, 0x01}, Bytes(5, 0)));
    const Bytes hello = {0x78, 0x01, 0x01, 0x05, 0x00, 0xFA, 0xFF, 0x68,
                         0x65, 0x6C, 0x6C, 0x6F, 0x06, 0x2C, 0x02, 0x15};
    CHECK(decompresses_to(hello, bytes_of("hello")));
}

static void what_the_compressor_writes_comes_back() {
    // Every length from nothing up, of three kinds of bytes.
    for (std::size_t size = 0; size <= 600; ++size) {
        const std::uint32_t seed = static_cast<std::uint32_t>(size + 1);
        const Bytes flat(size, static_cast<std::uint8_t>(size));
        const Bytes inputs[] = {noise(size, seed), picture_like(size, 7, seed), flat};
        for (const Bytes& data : inputs) {
            CHECK(decompresses_to(zlib_compress(data.data(), data.size()), data));
        }
    }

    // Lengths around the sizes the compressor works in: its window, the
    // largest stored block, its buffer.
    for (const int around : {32768, 65536, 131072, 524288}) {
        for (int size = around - 2; size <= around + 2; ++size) {
            const Bytes random = noise(static_cast<std::size_t>(size), 3);
            CHECK(decompresses_to(zlib_compress(random.data(), random.size()), random));
            const Bytes picture = picture_like(static_cast<std::size_t>(size), 1281, 4);
            CHECK(decompresses_to(zlib_compress(picture.data(), picture.size()), picture));
        }
    }

    // Long inputs of every kind the compressor treats differently.
    Bytes far_copies = noise(32768, 5);  // noise that comes round again from as far back as a copy can reach
    far_copies.insert(far_copies.end(), far_copies.begin(), far_copies.end());
    far_copies.insert(far_copies.end(), far_copies.begin(), far_copies.begin() + 40000);
    Bytes four_values = noise(300000, 6);  // short codes, few copies
    for (std::uint8_t& byte : four_values) {
        byte &= 3;
    }
    Bytes mixed = picture_like(400000, 2561, 7);  // stretches of everything, one after another
    const Bytes random = noise(250000, 8);
    mixed.insert(mixed.end(), random.begin(), random.end());
    mixed.insert(mixed.end(), 300000, 0);
    mixed.insert(mixed.end(), four_values.begin(), four_values.end());
    const Bytes inputs[] = {
        noise(700000, 9), picture_like(900000, 3201, 10), picture_like(500000, 5, 11), Bytes(1000000, 0xFF),
        far_copies,       four_values,                    mixed,
    };
    for (const Bytes& data : inputs) {
        CHECK(decompresses_to(zlib_compress(data.data(), data.size()), data));
    }

    // Stretches of one byte, which the compressor goes through without
    // looking at each place: of every length around its longest copy, 258
    // bytes, and multiples of that, each followed by a few other bytes; then
    // very long ones. Written both as bytes and as "this byte, so many times".
    Bytes stretches;
    Bytes as_repeats;
    {
        minipaint::Deflater deflater(as_repeats);
        const Bytes between = noise(4096, 12);
        std::size_t used = 0;
        const auto stretch = [&](std::size_t size, std::uint8_t value) {
            stretches.insert(stretches.end(), size, value);
            deflater.write_repeated(value, size);
            const std::size_t others = between[used] % 4;
            stretches.insert(stretches.end(), between.begin() + static_cast<std::ptrdiff_t>(used),
                             between.begin() + static_cast<std::ptrdiff_t>(used + others));
            deflater.write(between.data() + used, others);
            used += 4;
        };
        for (std::size_t copies = 1; copies <= 5; ++copies) {
            for (std::size_t size = 258 * copies - 5; size <= 258 * copies + 7; ++size) {
                stretch(size, static_cast<std::uint8_t>(size % 3 == 0 ? 0 : size % 3 == 1 ? 0xFF : size));
            }
        }
        for (const std::size_t size : {1u, 2u, 3u, 4u, 40000u, 524288u, 1500000u, 77u, 600000u}) {
            stretch(size, static_cast<std::uint8_t>(size % 2 == 0 ? 0 : 0xFF));
        }
        deflater.finish();
    }
    CHECK(decompresses_to(zlib_compress(stretches.data(), stretches.size()), stretches));
    CHECK(decompresses_to(as_repeats, stretches));
}

static void stream_can_come_in_pieces() {
    const Bytes data = picture_like(3000, 41, 21);
    const Bytes whole = zlib_compress(data.data(), data.size());
    const auto collect = [](Bytes& out) {
        return [&out](const std::uint8_t* bytes, std::size_t count) { out.insert(out.end(), bytes, bytes + count); };
    };

    // Cut in two at every place there is, with an empty piece in between.
    for (std::size_t cut = 0; cut <= whole.size(); ++cut) {
        const std::vector<ByteSpan> pieces = {
            ByteSpan{whole.data(), cut}, ByteSpan{nullptr, 0}, ByteSpan{whole.data() + cut, whole.size() - cut}};
        Bytes out;
        std::string error;
        CHECK(zlib_decompress(pieces, collect(out), error));
        CHECK(out == data);
    }

    // A piece for every byte.
    std::vector<ByteSpan> single_bytes;
    for (const std::uint8_t& byte : whole) {
        single_bytes.push_back(ByteSpan{&byte, 1});
    }
    Bytes out;
    std::string error;
    CHECK(zlib_decompress(single_bytes, collect(out), error));
    CHECK(out == data);

    // No pieces at all is a stream that ends before it starts.
    out.clear();
    CHECK(!zlib_decompress(std::vector<ByteSpan>(), collect(out), error));
    CHECK(error == kEndsEarly);
}

static void output_arrives_in_order_and_replaces_what_was_there() {
    // Much more than the decompressor keeps to itself at one time.
    const Bytes data = picture_like(1000000, 4801, 31);
    const Bytes compressed = zlib_compress(data.data(), data.size());
    const std::vector<ByteSpan> pieces = {ByteSpan{compressed.data(), compressed.size()}};
    Bytes received;
    std::size_t largest = 0;
    std::string error;
    CHECK(zlib_decompress(
        pieces,
        [&](const std::uint8_t* bytes, std::size_t count) {
            received.insert(received.end(), bytes, bytes + count);
            largest = std::max(largest, count);
        },
        error));
    CHECK(received == data);
    CHECK(largest < 200000);

    Bytes out(5000, 1);
    CHECK(zlib_decompress(compressed.data(), compressed.size(), out, error));
    CHECK(out == data);
}

static void what_follows_the_stream_is_ignored() {
    const Bytes data = bytes_of("hello hello hello");
    Bytes compressed = zlib_compress(data.data(), data.size());
    compressed.insert(compressed.end(), {1, 2, 3, 4, 5});
    CHECK(decompresses_to(compressed, data));
}

// A stream of each block type, short enough to try every way of damaging it.
static std::vector<Bytes> short_streams(std::vector<Bytes>& originals) {
    originals = {noise(200, 41), bytes_of("abcabcabcabc abcabc"), picture_like(2000, 23, 42)};
    std::vector<Bytes> streams;
    for (const Bytes& data : originals) {
        streams.push_back(zlib_compress(data.data(), data.size()));
    }
    // Stored, fixed codes, own codes: the block type is in bits 1 and 2 of the third byte.
    CHECK((streams[0][2] >> 1 & 3) == 0);
    CHECK((streams[1][2] >> 1 & 3) == 1);
    CHECK((streams[2][2] >> 1 & 3) == 2);
    return streams;
}

static void stream_that_is_cut_off_is_refused() {
    std::vector<Bytes> originals;
    for (const Bytes& stream : short_streams(originals)) {
        for (std::size_t size = 0; size < stream.size(); ++size) {
            CHECK(refused(Bytes(stream.begin(), stream.begin() + static_cast<std::ptrdiff_t>(size)), kEndsEarly));
        }
    }
}

static void damaged_stream_never_gives_wrong_bytes() {
    std::vector<Bytes> originals;
    const std::vector<Bytes> streams = short_streams(originals);
    int refusals = 0;
    int tried = 0;
    for (std::size_t which = 0; which < streams.size(); ++which) {
        for (std::size_t at = 0; at < streams[which].size(); ++at) {
            for (int bit = 0; bit < 8; ++bit) {
                Bytes damaged = streams[which];
                damaged[at] = static_cast<std::uint8_t>(damaged[at] ^ 1 << bit);
                Bytes out;
                std::string error;
                // A changed bit that makes no difference to the bytes, such as
                // one of those that fill up the last byte of a block, may pass.
                if (zlib_decompress(damaged.data(), damaged.size(), out, error)) {
                    CHECK(out == originals[which]);
                } else {
                    CHECK(error == kNotValid || error == kEndsEarly || error == kWrongChecksum);
                    ++refusals;
                }
                ++tried;
            }
        }
    }
    CHECK(refusals > tried * 9 / 10);
}

static void streams_that_break_the_format_are_refused() {
    // The two bytes at the start.
    CHECK(refused({0x79, 0x9C, 0x03, 0x00, 0x00, 0x00, 0x00, 0x01}, kNotValid));  // not deflate
    CHECK(refused({0x88, 0x1C, 0x03, 0x00, 0x00, 0x00, 0x00, 0x01}, kNotValid));  // a window of 64K
    CHECK(refused({0x78, 0x9D, 0x03, 0x00, 0x00, 0x00, 0x00, 0x01}, kNotValid));  // not a multiple of 31
    CHECK(refused({0x78, 0xBB, 0x03, 0x00, 0x00, 0x00, 0x00, 0x01}, kNotValid));  // wants a preset dictionary
    // A smaller window than ours is fine.
    CHECK(decompresses_to({0x08, 0x1D, 0x03, 0x00, 0x00, 0x00, 0x00, 0x01}, {}));

    // There is no block type 3.
    CHECK(refused({0x78, 0x9C, 0x07, 0x00, 0x00, 0x00, 0x00, 0x01}, kNotValid));

    // A stored block whose two copies of its size disagree.
    const Bytes sizes_differ = {0x78, 0x01, 0x01, 0x05, 0x00, 0xFA, 0xFE, 'h',
                                'e',  'l',  'l',  'o',  0x06, 0x2C, 0x02, 0x15};
    CHECK(refused(sizes_differ, kNotValid));

    // A copy from before the first byte: 'a', then 3 bytes from 2 back.
    Bits too_far = stream();
    too_far.number(1, 1).number(1, 2).code("10010001").code("0000001").code("00001").code("0000000");
    too_far.whole({0, 0, 0, 0});
    CHECK(refused(too_far.bytes, kNotValid));
    // From 1 back it is fine.
    Bits near_enough = stream();
    near_enough.number(1, 1).number(1, 2).code("10010001").code("0000001").code("00000").code("0000000");
    near_enough.whole({0x03, 0xCE, 0x01, 0x85});
    CHECK(decompresses_to(near_enough.bytes, bytes_of("aaaa")));

    // With the fixed codes: the two literal symbols and the two distances
    // that have codes but no meaning.
    Bits no_such_length = stream();
    no_such_length.number(1, 1).number(1, 2).code("10010001").code("11000110").code("00000").code("0000000");
    no_such_length.whole({0, 0, 0, 0});
    CHECK(refused(no_such_length.bytes, kNotValid));
    Bits no_such_distance = stream();
    no_such_distance.number(1, 1).number(1, 2).code("10010001").code("0000001").code("11110").code("0000000");
    no_such_distance.whole({0, 0, 0, 0});
    CHECK(refused(no_such_distance.bytes, kNotValid));

    // Own codes, with a code for sending lengths that cannot be: three codes
    // of one bit, and one code alone.
    for (const int lengths : {0x49, 0x01}) {
        Bits bits = stream();
        bits.number(1, 1).number(2, 2).number(0, 5).number(0, 5).number(0, 4);
        bits.number(static_cast<std::uint32_t>(lengths), 12);
        bits.whole({0, 0, 0, 0, 0, 0, 0, 0});
        CHECK(refused(bits.bytes, kNotValid));
    }

    // Own codes for more symbols than there are, in blocks with nothing else
    // wrong with them: "aaa" as above, with 288 literal codes instead of the
    // 286 at most, and with 32 distance codes instead of 30.
    Bits many_literals = block_with_own_codes(288, 1, 0, 1);
    many_literals.code("0").number(97 - 11, 7).code("11");
    many_literals.code("0").number(138 - 11, 7).code("0").number(20 - 11, 7).code("11");
    many_literals.code("0").number(31 - 11, 7);  // symbols 257 to 287: not used
    many_literals.code("10");
    many_literals.code("0").code("0").code("0").code("1").whole({0x02, 0x49, 0x01, 0x24});
    CHECK(refused(many_literals.bytes, kNotValid));
    Bits many_distances = block_with_own_codes(257, 32, 0, 1);
    many_distances.code("0").number(97 - 11, 7).code("11");
    many_distances.code("0").number(138 - 11, 7).code("0").number(20 - 11, 7).code("11");
    many_distances.code("0").number(32 - 11, 7);  // the distance codes: not used
    many_distances.code("0").code("0").code("0").code("1").whole({0x02, 0x49, 0x01, 0x24});
    CHECK(refused(many_distances.bytes, kNotValid));

    // Own codes that leave bit patterns meaning nothing, in blocks with
    // nothing else wrong with them. Literals: 'a' with one bit and the end of
    // the block with two, so that "11" is no code.
    Bits gap_in_literals = block_with_own_codes(257, 1, 1, 2);
    gap_in_literals.code("0").number(97 - 11, 7).code("10");
    gap_in_literals.code("0").number(138 - 11, 7).code("0").number(20 - 11, 7).code("11");
    gap_in_literals.code("10");
    gap_in_literals.code("0").code("0").code("0").code("10").whole({0x02, 0x49, 0x01, 0x24});
    CHECK(refused(gap_in_literals.bytes, kNotValid));
    // Distances: "aaaa" as above, but with two distance codes, of one bit and of two.
    Bits gap_in_distances = block_with_own_codes(258, 2, 1, 2);
    gap_in_distances.code("0").number(97 - 11, 7).code("10");
    gap_in_distances.code("0").number(138 - 11, 7).code("0").number(20 - 11, 7).code("11").code("11");
    gap_in_distances.code("10").code("11");
    gap_in_distances.code("0").code("11").code("0").code("10").whole({0x03, 0xCE, 0x01, 0x85});
    CHECK(refused(gap_in_distances.bytes, kNotValid));

    // Own codes that leave out the end of the block: 'a' and 'b' have a bit each.
    Bits no_end = block_with_own_codes(257, 1, 0, 1);
    no_end.code("0").number(97 - 11, 7).code("11").code("11");
    no_end.code("0").number(138 - 11, 7).code("0").number(20 - 11, 7);
    no_end.code("10");
    no_end.code("0").code("1").whole({0, 0, 0, 0});
    CHECK(refused(no_end.bytes, kNotValid));

    // A run of lengths that goes on past the last code.
    Bits too_many = block_with_own_codes(257, 1, 0, 1);
    too_many.code("0").number(138 - 11, 7).code("0").number(138 - 11, 7).whole({0, 0, 0, 0});
    CHECK(refused(too_many.bytes, kNotValid));

    // A checksum that is not that of the bytes.
    CHECK(refused({0x78, 0x9C, 0x4B, 0x04, 0x00, 0x00, 0x62, 0x00, 0x63}, kWrongChecksum));
}

static void garbage_is_refused_without_harm() {
    // Nothing to check but that each call comes back, with an answer.
    int accepted = 0;
    for (std::uint32_t seed = 1; seed <= 30000; ++seed) {
        Bytes garbage = noise(seed % 400, seed);
        if (seed % 2 == 0 && garbage.size() >= 2) {
            garbage[0] = 0x78;
            garbage[1] = 0x9C;
        }
        if (seed % 4 == 0 && garbage.size() >= 3) {
            garbage[2] = static_cast<std::uint8_t>((garbage[2] & 0xF8) | 5);  // a final block with its own codes
        }
        Bytes out;
        std::string error;
        if (zlib_decompress(garbage.data(), garbage.size(), out, error)) {
            ++accepted;
        } else {
            CHECK(!error.empty());
        }
    }
    // The checksum alone lets through one stream in four thousand million.
    CHECK(accepted == 0);
}

int main() {
    streams_made_by_hand_decompress();
    blocks_with_their_own_codes_decompress();
    streams_made_by_zlib_decompress();
    what_the_compressor_writes_comes_back();
    stream_can_come_in_pieces();
    output_arrives_in_order_and_replaces_what_was_there();
    what_follows_the_stream_is_ignored();
    stream_that_is_cut_off_is_refused();
    damaged_stream_never_gives_wrong_bytes();
    streams_that_break_the_format_are_refused();
    garbage_is_refused_without_harm();
    return check_result();
}
