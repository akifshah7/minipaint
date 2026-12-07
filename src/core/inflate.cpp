#include "core/inflate.h"

#include <algorithm>
#include <cstring>

#include "core/checksum.h"
#include "core/deflate_format.h"

namespace minipaint {

using namespace deflate_format;

namespace {

const char kEndsEarly[] = "the compressed data ends early";
const char kNotValid[] = "the compressed data is not valid";
const char kWrongChecksum[] = "the checksum of the compressed data does not match";

// Takes the stream apart bit by bit, from the lowest bit of each byte
// upwards. Past the end of the stream the bits read as zero and ran_out()
// turns true, so the caller can read first and check afterwards.
class BitReader {
public:
    explicit BitReader(const std::vector<ByteSpan>& pieces) : pieces_(pieces) {}

    // The next `count` bits, at most 16, without taking them.
    std::uint32_t peek(int count) {
        if (count_ < count) {
            fill();
        }
        return static_cast<std::uint32_t>(bits_) & ((std::uint32_t{1} << count) - 1);
    }

    void drop(int count) {
        if (count > count_) {
            ran_out_ = true;
            bits_ = 0;
            count_ = 0;
            return;
        }
        bits_ >>= count;
        count_ -= count;
    }

    std::uint32_t take(int count) {
        const std::uint32_t value = peek(count);
        drop(count);
        return value;
    }

    // Drops what is left of a byte that has been started.
    void skip_to_byte() { drop(count_ % 8); }

    bool ran_out() const { return ran_out_; }

private:
    void fill() {
        while (count_ <= 56) {
            while (at_ == end_) {
                if (next_piece_ == pieces_.size()) {
                    return;
                }
                at_ = pieces_[next_piece_].data;
                end_ = at_ + pieces_[next_piece_].size;
                ++next_piece_;
            }
            bits_ |= static_cast<std::uint64_t>(*at_++) << count_;
            count_ += 8;
        }
    }

    const std::vector<ByteSpan>& pieces_;
    std::size_t next_piece_ = 0;
    const std::uint8_t* at_ = nullptr;
    const std::uint8_t* end_ = nullptr;
    std::uint64_t bits_ = 0;  // bits read from the stream and not yet taken, lowest first
    int count_ = 0;
    bool ran_out_ = false;
};

// A Huffman code, set up for reading: given the bits to come, which symbol
// they spell and how many of them it uses.
class Code {
public:
    // Sets the code up from the length of each symbol's code, 0 for a symbol
    // that has none (RFC 1951, section 3.2.2). Returns false if no code has
    // those lengths: there are more codes than their bits can tell apart, or
    // fewer, which would leave bit patterns that mean nothing. The second is
    // let through with `may_be_lone` when there is one code of one bit or
    // none at all, which zlib accepts and some compressors write for a block
    // with a single distance or with no matches.
    bool build(const std::uint8_t* lengths, int symbols, bool may_be_lone) {
        std::fill(std::begin(count_), std::end(count_), std::uint16_t{0});
        for (int symbol = 0; symbol < symbols; ++symbol) {
            ++count_[lengths[symbol]];
        }
        const int coded = symbols - count_[0];
        count_[0] = 0;

        int unused = 1;  // bit patterns of the current length not yet spoken for
        for (int bits = 1; bits <= kMaxCodeBits; ++bits) {
            unused = unused * 2 - count_[bits];
            if (unused < 0) {
                return false;
            }
        }
        if (unused > 0 && !(may_be_lone && (coded == 0 || (coded == 1 && count_[1] == 1)))) {
            return false;
        }

        // Codes of one length count upwards in symbol order, and each length
        // starts where the one before left off, with a zero bit added.
        std::uint16_t first_index[kMaxCodeBits + 2] = {};
        std::uint32_t next_code[kMaxCodeBits + 2] = {};
        for (int bits = 1; bits <= kMaxCodeBits; ++bits) {
            first_index[bits + 1] = static_cast<std::uint16_t>(first_index[bits] + count_[bits]);
            next_code[bits + 1] = (next_code[bits] + count_[bits]) << 1;
        }
        std::fill(std::begin(fast_), std::end(fast_), std::uint16_t{0});
        for (int symbol = 0; symbol < symbols; ++symbol) {
            const int bits = lengths[symbol];
            if (bits == 0) {
                continue;
            }
            symbol_[first_index[bits]++] = static_cast<std::uint16_t>(symbol);
            std::uint32_t code = next_code[bits]++;
            if (bits > kFastBits) {
                continue;
            }
            // The stream has a code's top bit first, so in the bits to come
            // the code is back to front, followed by anything at all.
            std::uint32_t reversed = 0;
            for (int i = 0; i < bits; ++i) {
                reversed = (reversed << 1) | (code & 1);
                code >>= 1;
            }
            const std::uint16_t entry = static_cast<std::uint16_t>(symbol << 4 | bits);
            for (std::uint32_t at = reversed; at < kFastSize; at += std::uint32_t{1} << bits) {
                fast_[at] = entry;
            }
        }
        return true;
    }

    // Takes one code from the stream and returns its symbol, or -1 if the
    // bits there are no code.
    int read(BitReader& in) const {
        const std::uint16_t entry = fast_[in.peek(kFastBits)];
        if (entry != 0) {
            in.drop(entry & 15);
            return entry >> 4;
        }
        // A code too long for the table. Bit by bit: within each length the
        // codes are a run of consecutive numbers starting at `first`.
        int code = 0;
        int first = 0;
        int index = 0;
        for (int bits = 1; bits <= kMaxCodeBits; ++bits) {
            code |= static_cast<int>(in.take(1));
            const int count = count_[bits];
            if (code - first < count) {
                return symbol_[index + (code - first)];
            }
            index += count;
            first = (first + count) << 1;
            code <<= 1;
        }
        return -1;
    }

private:
    // Codes of up to kFastBits bits are looked up in one step.
    static constexpr int kFastBits = 10;
    static constexpr std::uint32_t kFastSize = std::uint32_t{1} << kFastBits;

    std::uint16_t fast_[kFastSize];  // by the next kFastBits bits: symbol << 4 | length, or 0
    std::uint16_t count_[kMaxCodeBits + 1];  // how many codes there are of each length
    std::uint16_t symbol_[kLiteralCodes + 2];  // the symbols in order of code
};

// The codes of a block that does not bring its own (section 3.2.6). Their
// tables have two literal symbols and two distances more than may be used.
struct FixedCodes {
    Code literals;
    Code distances;

    FixedCodes() {
        std::uint8_t lengths[kLiteralCodes + 2];
        for (int symbol = 0; symbol < kLiteralCodes + 2; ++symbol) {
            lengths[symbol] = symbol < 144 ? 8 : symbol < 256 ? 9 : symbol < 280 ? 7 : 8;
        }
        literals.build(lengths, kLiteralCodes + 2, false);
        std::fill(lengths, lengths + kDistanceCodes + 2, std::uint8_t{5});
        distances.build(lengths, kDistanceCodes + 2, false);
    }
};

// Where the decompressed bytes go. The last kWindow of them are always kept
// here, for copies to reach back into; the rest are passed on in batches.
class Output {
public:
    explicit Output(const std::function<void(const std::uint8_t*, std::size_t)>& sink)
        : sink_(sink), buffer_(kWindow + kBatch) {}

    void put(std::uint8_t byte) {
        if (filled_ == buffer_.size()) {
            pass_on();
        }
        buffer_[filled_++] = byte;
    }

    // Repeats `length` bytes starting `distance` back from the end. Returns
    // false if that is before the first byte.
    bool copy(std::size_t length, std::size_t distance) {
        if (buffer_.size() - filled_ < length) {
            pass_on();
        }
        if (distance > filled_) {
            return false;
        }
        // One byte at a time: with a distance shorter than the length, the
        // copy runs into bytes it has only just written.
        std::uint8_t* to = buffer_.data() + filled_;
        const std::uint8_t* from = to - distance;
        for (std::size_t i = 0; i < length; ++i) {
            to[i] = from[i];
        }
        filled_ += length;
        return true;
    }

    // Passes on everything that has not been yet.
    void finish() {
        sink_(buffer_.data() + passed_, filled_ - passed_);
        checksum_ = adler32(buffer_.data() + passed_, filled_ - passed_, checksum_);
        passed_ = filled_;
    }

    // The Adler-32 of everything passed on.
    std::uint32_t checksum() const { return checksum_; }

private:
    static constexpr std::size_t kBatch = 2 * kWindow;

    void pass_on() {
        finish();
        const std::size_t kept = std::min(filled_, kWindow);
        std::memmove(buffer_.data(), buffer_.data() + filled_ - kept, kept);
        filled_ = kept;
        passed_ = kept;
    }

    const std::function<void(const std::uint8_t*, std::size_t)>& sink_;
    std::vector<std::uint8_t> buffer_;
    std::size_t filled_ = 0;  // bytes in the buffer
    std::size_t passed_ = 0;  // how many of them the sink has had
    std::uint32_t checksum_ = 1;
};

// A block whose bytes are in the stream as they are (section 3.2.4).
bool stored_block(BitReader& in, Output& out) {
    in.skip_to_byte();
    const std::uint32_t size = in.take(16);
    const std::uint32_t flipped = in.take(16);
    if (in.ran_out() || (size ^ 0xFFFF) != flipped) {
        return false;
    }
    for (std::uint32_t i = 0; i < size; ++i) {
        out.put(static_cast<std::uint8_t>(in.take(8)));
    }
    return !in.ran_out();
}

// The literals and matches of a block, up to its end-of-block code (section 3.2.5).
bool coded_block(BitReader& in, Output& out, const Code& literals, const Code& distances) {
    for (;;) {
        const int symbol = literals.read(in);
        if (symbol < 0 || in.ran_out()) {
            return false;
        }
        if (symbol < kEndOfBlock) {
            out.put(static_cast<std::uint8_t>(symbol));
            continue;
        }
        if (symbol == kEndOfBlock) {
            return true;
        }
        const int length_code = symbol - 257;
        if (length_code >= 29) {
            return false;
        }
        const std::size_t length =
            static_cast<std::size_t>(kLengthBase[length_code]) + in.take(kLengthExtra[length_code]);
        const int distance_code = distances.read(in);
        if (distance_code < 0 || distance_code >= kDistanceCodes) {
            return false;
        }
        const std::size_t distance =
            static_cast<std::size_t>(kDistanceBase[distance_code]) + in.take(kDistanceExtra[distance_code]);
        if (in.ran_out() || !out.copy(length, distance)) {
            return false;
        }
    }
}

// A block that starts with the lengths of its own two codes, themselves
// shortened and coded (section 3.2.7).
bool dynamic_block(BitReader& in, Output& out) {
    const int literal_count = static_cast<int>(in.take(5)) + 257;
    const int distance_count = static_cast<int>(in.take(5)) + 1;
    const int sent_count = static_cast<int>(in.take(4)) + 4;
    if (literal_count > kLiteralCodes || distance_count > kDistanceCodes) {
        return false;
    }

    std::uint8_t item_bits[kLengthCodes] = {};
    for (int i = 0; i < sent_count; ++i) {
        item_bits[kLengthCodeOrder[i]] = static_cast<std::uint8_t>(in.take(3));
    }
    Code items;
    if (in.ran_out() || !items.build(item_bits, kLengthCodes, false)) {
        return false;
    }

    // The lengths of both codes come as one list, and a run may cross from
    // the first code into the second.
    std::uint8_t listed[kLiteralCodes + kDistanceCodes];
    const int listed_count = literal_count + distance_count;
    for (int at = 0; at < listed_count;) {
        const int item = items.read(in);
        if (item < 0 || in.ran_out()) {
            return false;
        }
        if (item < 16) {
            listed[at++] = static_cast<std::uint8_t>(item);
            continue;
        }
        // 16 repeats the length before, 17 and 18 are runs of zeros.
        std::uint8_t value = 0;
        if (item == 16) {
            if (at == 0) {
                return false;
            }
            value = listed[at - 1];
        }
        const int run = (item == 18 ? 11 : 3) + static_cast<int>(in.take(kLengthCodeExtra[item]));
        if (run > listed_count - at) {
            return false;
        }
        std::fill(listed + at, listed + at + run, value);
        at += run;
    }
    // Without a code for the end of the block, the block could not end.
    if (in.ran_out() || listed[kEndOfBlock] == 0) {
        return false;
    }

    Code literals;
    Code distances;
    if (!literals.build(listed, literal_count, true) ||
        !distances.build(listed + literal_count, distance_count, true)) {
        return false;
    }
    return coded_block(in, out, literals, distances);
}

}  // namespace

bool zlib_decompress(const std::vector<ByteSpan>& pieces,
                     const std::function<void(const std::uint8_t*, std::size_t)>& sink, std::string& error) {
    static const FixedCodes fixed;
    BitReader in(pieces);
    Output out(sink);
    const auto fail = [&] {
        error = in.ran_out() ? kEndsEarly : kNotValid;
        return false;
    };

    // Two bytes that make a multiple of 31: the method, which must be 8 for
    // deflate with a window of up to 32K, and flags, of which the one for a
    // preset dictionary must be clear. PNG has no such dictionaries.
    const std::uint32_t method = in.take(8);
    const std::uint32_t flags = in.take(8);
    if (in.ran_out() || (method & 15) != 8 || (method >> 4) > 7 || (method * 256 + flags) % 31 != 0 ||
        (flags & 0x20) != 0) {
        return fail();
    }

    bool last = false;
    while (!last) {
        last = in.take(1) != 0;
        const std::uint32_t type = in.take(2);
        bool ok = false;
        switch (type) {
            case 0: ok = stored_block(in, out); break;
            case 1: ok = coded_block(in, out, fixed.literals, fixed.distances); break;
            case 2: ok = dynamic_block(in, out); break;
            default: break;
        }
        if (!ok || in.ran_out()) {
            return fail();
        }
    }
    out.finish();

    // The stream closes with the Adler-32 of the decompressed bytes, highest
    // byte first, starting on a whole byte.
    in.skip_to_byte();
    std::uint32_t checksum = 0;
    for (int i = 0; i < 4; ++i) {
        checksum = checksum << 8 | in.take(8);
    }
    if (in.ran_out()) {
        return fail();
    }
    if (checksum != out.checksum()) {
        error = kWrongChecksum;
        return false;
    }
    return true;
}

bool zlib_decompress(const std::uint8_t* data, std::size_t size, std::vector<std::uint8_t>& out, std::string& error) {
    out.clear();
    const std::vector<ByteSpan> pieces = {ByteSpan{data, size}};
    return zlib_decompress(
        pieces, [&](const std::uint8_t* bytes, std::size_t count) { out.insert(out.end(), bytes, bytes + count); },
        error);
}

}  // namespace minipaint
