#include "core/deflate.h"

#include <algorithm>
#include <array>
#include <cstring>

#include "core/checksum.h"
#include "core/deflate_format.h"

namespace minipaint {

using namespace deflate_format;

namespace {

// How hard to look for matches. More effort makes saving slower for files
// that are only slightly smaller.
constexpr int kMaxChain = 128;           // earlier places tried for each position
constexpr std::size_t kGoodLength = 32;  // with a match this long in hand, try a quarter as many
constexpr std::size_t kTooFar = 4096;    // a three-byte match from further back costs more than it saves

// Each position is looked at only once this much input follows it, so the
// matches found do not depend on how the input was cut up.
constexpr std::size_t kMinLookahead = kMaxMatch + kMinMatch + 1;

// A block ends after this many literals and matches.
constexpr std::size_t kBlockSymbols = 32768;

// The buffer always keeps the last two windows of input: one for matches to
// reach back into, and enough for the largest stored block to be written
// from, which a block of nothing but literals becomes. It is several times
// that size, so that what is kept is seldom moved to make room.
constexpr std::size_t kBufferSize = 16 * kWindow;
constexpr std::size_t kKeptHistory = 2 * kWindow;
static_assert(kKeptHistory >= kMaxStored && kMaxStored >= kBlockSymbols);

constexpr int kHashBits = 15;
constexpr std::size_t kHashSize = std::size_t{1} << kHashBits;

// Which code a match length or distance falls under.
struct CodeLookup {
    std::uint8_t length[kMaxMatch + 1] = {};  // by length; add 257 for the literal/length symbol
    std::uint8_t short_distance[256] = {};              // by distance - 1, for distances up to 256
    std::uint8_t long_distance[256] = {};               // by (distance - 1) >> 7, for the rest

    CodeLookup() {
        for (int code = 0; code < 29; ++code) {
            const int last = code == 28 ? 258 : kLengthBase[code + 1] - 1;
            for (int length = kLengthBase[code]; length <= last; ++length) {
                this->length[length] = static_cast<std::uint8_t>(code);
            }
        }
        // Length 258 has a code of its own; 227 + 31 would also reach it.
        this->length[258] = 28;
        for (int code = 0; code < kDistanceCodes; ++code) {
            const int last = code == kDistanceCodes - 1 ? 32768 : kDistanceBase[code + 1] - 1;
            for (int distance = kDistanceBase[code]; distance <= last; ++distance) {
                if (distance <= 256) {
                    short_distance[distance - 1] = static_cast<std::uint8_t>(code);
                } else {
                    long_distance[(distance - 1) >> 7] = static_cast<std::uint8_t>(code);
                }
            }
        }
    }

    int distance(std::size_t d) const { return d <= 256 ? short_distance[d - 1] : long_distance[(d - 1) >> 7]; }
};

const CodeLookup& code_lookup() {
    static const CodeLookup lookup;
    return lookup;
}

// Works out a code length for each of `count` symbols from how often each is
// used: common symbols get short codes, none is longer than max_bits, and the
// lengths describe a complete prefix code. Unused symbols get length 0, except
// that there are always at least two codes, which every decoder accepts.
void build_code_lengths(const std::uint32_t* used, int count, int max_bits, std::uint8_t* lengths) {
    struct Leaf {
        std::uint32_t weight;
        int symbol;
    };
    Leaf leaves[kLiteralCodes + 2];
    int n = 0;
    for (int symbol = 0; symbol < count; ++symbol) {
        lengths[symbol] = 0;
        if (used[symbol] != 0) {
            leaves[n++] = {used[symbol], symbol};
        }
    }
    for (int symbol = 0; n < 2; ++symbol) {
        if (used[symbol] == 0) {
            leaves[n++] = {1, symbol};
        }
    }
    std::sort(leaves, leaves + n, [](const Leaf& a, const Leaf& b) {
        return a.weight != b.weight ? a.weight < b.weight : a.symbol < b.symbol;
    });

    // Huffman's algorithm. Nodes 0..n-1 are the leaves, rarest first; the rest
    // are made by joining the two lightest nodes left. Joined nodes come out in
    // order of weight, so the lightest is always at the front of one of two queues.
    std::uint64_t weight[2 * kLiteralCodes];
    int parent[2 * kLiteralCodes];
    for (int i = 0; i < n; ++i) {
        weight[i] = leaves[i].weight;
    }
    int next_leaf = 0;
    int next_joined = n;
    for (int made = n; made < 2 * n - 1; ++made) {
        std::uint64_t sum = 0;
        for (int pick = 0; pick < 2; ++pick) {
            const bool take_leaf = next_leaf < n && (next_joined >= made || weight[next_leaf] <= weight[next_joined]);
            const int node = take_leaf ? next_leaf++ : next_joined++;
            sum += weight[node];
            parent[node] = made;
        }
        weight[made] = sum;
    }

    // How many codes there are of each length, with those that came out too
    // long cut to max_bits.
    int depth[2 * kLiteralCodes];
    int codes_of[kMaxCodeBits + 1] = {};
    depth[2 * n - 2] = 0;
    for (int node = 2 * n - 3; node >= 0; --node) {
        depth[node] = depth[parent[node]] + 1;
        if (node < n) {
            ++codes_of[std::min(depth[node], max_bits)];
        }
    }

    // Cutting codes short leaves more codes than max_bits bits can tell
    // apart. Each round frees one slot: a code of the longest length moves up
    // beside a shorter code, which is made one bit longer to take it in.
    std::uint32_t slots = 0;
    for (int bits = 1; bits <= max_bits; ++bits) {
        slots += static_cast<std::uint32_t>(codes_of[bits]) << (max_bits - bits);
    }
    while (slots > (std::uint32_t{1} << max_bits)) {
        --codes_of[max_bits];
        for (int bits = max_bits - 1; bits >= 1; --bits) {
            if (codes_of[bits] != 0) {
                --codes_of[bits];
                codes_of[bits + 1] += 2;
                break;
            }
        }
        --slots;
    }

    // The rarest symbols get the longest codes.
    int leaf = 0;
    for (int bits = max_bits; bits >= 1; --bits) {
        for (int i = 0; i < codes_of[bits]; ++i) {
            lengths[leaves[leaf++].symbol] = static_cast<std::uint8_t>(bits);
        }
    }
}

// Gives each symbol its code, following section 3.2.2: codes of one length
// count upwards in symbol order. They are stored with their bits reversed,
// because the stream takes Huffman codes from the top bit down and everything
// else from the bottom bit up.
void assign_codes(const std::uint8_t* lengths, int count, std::uint16_t* codes) {
    int codes_of[kMaxCodeBits + 1] = {};
    for (int symbol = 0; symbol < count; ++symbol) {
        ++codes_of[lengths[symbol]];
    }
    codes_of[0] = 0;
    std::uint32_t next[kMaxCodeBits + 1] = {};
    std::uint32_t code = 0;
    for (int bits = 1; bits <= kMaxCodeBits; ++bits) {
        code = (code + static_cast<std::uint32_t>(codes_of[bits - 1])) << 1;
        next[bits] = code;
    }
    for (int symbol = 0; symbol < count; ++symbol) {
        const int bits = lengths[symbol];
        std::uint32_t forward = bits != 0 ? next[bits]++ : 0;
        std::uint32_t reversed = 0;
        for (int i = 0; i < bits; ++i) {
            reversed = (reversed << 1) | (forward & 1);
            forward >>= 1;
        }
        codes[symbol] = static_cast<std::uint16_t>(reversed);
    }
}

// A pair of Huffman codes: one for literals and match lengths, one for distances.
struct Codes {
    std::uint8_t literal_bits[kLiteralCodes + 2] = {};
    std::uint16_t literal_code[kLiteralCodes + 2] = {};
    std::uint8_t distance_bits[kDistanceCodes] = {};
    std::uint16_t distance_code[kDistanceCodes] = {};

    void assign() {
        assign_codes(literal_bits, kLiteralCodes + 2, literal_code);
        assign_codes(distance_bits, kDistanceCodes, distance_code);
    }
};

// The codes every decoder knows without being told (section 3.2.6).
const Codes& fixed_codes() {
    static const Codes codes = [] {
        Codes fixed;
        for (int symbol = 0; symbol < kLiteralCodes + 2; ++symbol) {
            fixed.literal_bits[symbol] = symbol < 144 ? 8 : symbol < 256 ? 9 : symbol < 280 ? 7 : 8;
        }
        std::fill(fixed.distance_bits, fixed.distance_bits + kDistanceCodes, std::uint8_t{5});
        // Distance codes 30 and 31 are never used but take up code space, so
        // the 30 that are used simply count up from zero.
        fixed.assign();
        return fixed;
    }();
    return codes;
}

}  // namespace

class Deflater::Impl {
public:
    explicit Impl(std::vector<std::uint8_t>& out)
        : out_(out), buffer_(kBufferSize), head_(kHashSize, 0), previous_(kWindow, 0) {
        symbols_.reserve(kBlockSymbols);
        // Method 8 (deflate) with a 32K window, default compression, and a
        // check value that makes the two bytes a multiple of 31.
        out_.push_back(0x78);
        out_.push_back(0x9C);
    }

    void write(const std::uint8_t* data, std::size_t size) {
        checksum_ = adler32(data, size, checksum_);
        while (size > 0) {
            if (end_ == kBufferSize) {
                slide();
            }
            const std::size_t taken = std::min(size, kBufferSize - end_);
            std::memcpy(buffer_.data() + end_, data, taken);
            end_ += taken;
            data += taken;
            size -= taken;
            find_matches(false);
        }
    }

    void write_repeated(std::uint8_t byte, std::size_t count) {
        checksum_ = adler32_repeated(byte, count, checksum_);
        while (count > 0) {
            if (end_ == kBufferSize) {
                slide();
            }
            const std::size_t taken = std::min(count, kBufferSize - end_);
            std::memset(buffer_.data() + end_, byte, taken);
            end_ += taken;
            count -= taken;
            find_matches(false);
        }
    }

    void finish() {
        find_matches(true);
        if (held_back_) {
            add_literal(buffer_[position_ - 1]);
            held_back_ = false;
        }
        end_block(true);
        if (bit_count_ > 0) {
            out_.push_back(static_cast<std::uint8_t>(bits_));
            bits_ = 0;
            bit_count_ = 0;
        }
        for (int shift = 24; shift >= 0; shift -= 8) {
            out_.push_back(static_cast<std::uint8_t>(checksum_ >> shift));
        }
    }

private:
    // Bits go into the stream from the lowest bit of each byte upwards.
    void put_bits(std::uint32_t value, int count) {
        bits_ |= static_cast<std::uint64_t>(value) << bit_count_;
        bit_count_ += count;
        while (bit_count_ >= 8) {
            out_.push_back(static_cast<std::uint8_t>(bits_));
            bits_ >>= 8;
            bit_count_ -= 8;
        }
    }

    // Makes room for more input by dropping the oldest, keeping kKeptHistory
    // bytes before the current position.
    void slide() {
        const std::size_t dropped = position_ - kKeptHistory;
        std::memmove(buffer_.data(), buffer_.data() + dropped, end_ - dropped);
        buffer_start_ += dropped;
        position_ -= dropped;
        end_ -= dropped;
    }

    // Where in the whole input a buffer position is. Places in head_ and
    // previous_ are kept as this plus one, so that zero can mean "none".
    std::uint64_t offset_of(std::size_t position) const { return buffer_start_ + position; }

    // Records that the three bytes at `position` start there, and returns the
    // most recent earlier place where three bytes with the same hash started.
    std::uint64_t remember(std::size_t position) {
        const std::uint8_t* at = buffer_.data() + position;
        const std::size_t hash = ((std::size_t{at[0]} << 10) ^ (std::size_t{at[1]} << 5) ^ at[2]) & (kHashSize - 1);
        const std::uint64_t offset = offset_of(position);
        const std::uint64_t earlier = head_[hash];
        previous_[offset & (kWindow - 1)] = earlier;
        head_[hash] = offset + 1;
        return earlier;
    }

    // Does what remember would for every position from `first` to `last`,
    // inside a match that reaches back one byte: there all the bytes are the
    // same, up to the two after `last`, so every three of them have one hash
    // and each position's earlier place is the position before it. Only the
    // first has to be looked up; the rest are written straight down. Returns
    // the position after `last`.
    std::size_t remember_run(std::size_t first, std::size_t last) {
        remember(first);
        const std::uint8_t byte = buffer_[first];
        const std::size_t hash = ((std::size_t{byte} << 10) ^ (std::size_t{byte} << 5) ^ byte) & (kHashSize - 1);
        const std::uint64_t end = offset_of(last) + 1;
        for (std::uint64_t offset = offset_of(first) + 1; offset < end; ++offset) {
            previous_[offset & (kWindow - 1)] = offset;
        }
        head_[hash] = end;
        return last + 1;
    }

    // A short cut through a long stretch of one byte, such as the zeros that
    // a flat part of a picture becomes. It does exactly what find_matches
    // would do there, position by position, and leaves everything as that
    // would, only without looking at each position.
    //
    // With the byte before the current position repeated for a long way
    // ahead, find_matches settles into a cycle: the earlier place it tries
    // first is the position just before, which gives the longest match there
    // is at once, one byte back; the next position cannot better it; so the
    // match goes out and the cycle starts again right after it. Every position
    // passed is remembered, and since every three bytes are the same, each
    // one's earlier place is the position before it.
    //
    // So the matches can go out one after another without any searching, and
    // the remembering can be done at the end. Of the earlier places, only the
    // last kMaxChain need writing down: a later search comes into the stretch
    // at its last position and tries at most that many places.
    //
    // Returns false, having done nothing, when the stretch is too short for
    // this. What is left of a stretch at its end goes the ordinary way.
    bool take_run() {
        // Enough input for the ordinary way to have gone through a whole
        // cycle here with full matches, whether or not more is to come.
        constexpr std::size_t kCycleInput = kMaxMatch + kMinLookahead;
        if (held_back_ || position_ == 0 || end_ - position_ < kCycleInput) {
            return false;
        }
        const std::uint8_t* const here = buffer_.data() + position_;
        const std::uint8_t byte = here[-1];
        if (here[0] != byte || here[1] != byte || here[2] != byte) {
            return false;
        }
        // How far the byte goes on. A piece of the stretch is all that byte
        // exactly when it equals the same piece taken one byte earlier, so
        // the stretch is measured in large pieces first, then small ones,
        // then single bytes.
        const std::size_t available = end_ - position_;
        std::size_t same = 3;
        for (const std::size_t piece : {std::size_t{1024}, std::size_t{8}}) {
            while (same + piece <= available && std::memcmp(here + same, here + same - 1, piece) == 0) {
                same += piece;
            }
        }
        while (same < available && here[same] == byte) {
            ++same;
        }
        // Whole matches only, each with the input after it that a cycle
        // needs, and with the two bytes after the last one the same as well,
        // so that every position passed has three of the byte after it.
        const std::size_t matches = std::min((same - 2) / kMaxMatch, (available - kMinLookahead) / kMaxMatch);
        if (same < kMaxMatch + 2 || matches == 0) {
            return false;
        }

        const std::size_t hash = ((std::size_t{byte} << 10) ^ (std::size_t{byte} << 5) ^ byte) & (kHashSize - 1);
        for (std::size_t i = 0; i < matches; ++i) {
            add_match(kMaxMatch, 1);
            position_ += kMaxMatch;
            if (symbols_.size() == kBlockSymbols) {
                end_block(false);
            }
        }
        // The last position passed is now the latest place the three bytes
        // were seen, and each of the last few has the one before it as its
        // earlier place.
        const std::uint64_t last = offset_of(position_ - 1);
        for (std::uint64_t offset = last + 1 - kMaxChain; offset <= last; ++offset) {
            previous_[offset & (kWindow - 1)] = offset;
        }
        head_[hash] = last + 1;
        return true;
    }

    // Looks back through the places `candidate` leads to for the longest run
    // of bytes equal to those at the current position. Only a run longer than
    // `length` counts; if one is found, `length` and `distance` are set to it.
    void longest_match(std::uint64_t candidate, std::size_t& length, std::size_t& distance) const {
        const std::size_t limit = std::min(kMaxMatch, end_ - position_);
        if (length >= limit) {
            return;
        }
        const std::uint8_t* here = buffer_.data() + position_;
        const std::uint64_t here_offset = offset_of(position_);
        int tries = length >= kGoodLength ? kMaxChain / 4 : kMaxChain;
        while (candidate != 0) {
            const std::uint64_t back = here_offset - (candidate - 1);
            if (back > kWindow) {
                break;
            }
            const std::uint8_t* there = here - back;
            if (there[length] == here[length] && there[0] == here[0]) {
                // Eight bytes at a time for as long as all eight are equal,
                // then one by one up to the first that differs.
                std::size_t same = 0;
                while (same + 8 <= limit && std::memcmp(there + same, here + same, 8) == 0) {
                    same += 8;
                }
                while (same < limit && there[same] == here[same]) {
                    ++same;
                }
                if (same > length) {
                    length = same;
                    distance = static_cast<std::size_t>(back);
                    if (same == limit) {
                        break;
                    }
                }
            }
            if (--tries == 0) {
                break;
            }
            // A link that does not lead further back belongs to a newer
            // position that has since taken this slot.
            const std::uint64_t next = previous_[(candidate - 1) & (kWindow - 1)];
            if (next >= candidate) {
                break;
            }
            candidate = next;
        }
    }

    // Turns the input that has not been looked at yet into literals and
    // matches. A match is not taken at once: if the next position has a longer
    // one, the first byte goes out as a literal instead. With `to_the_end`
    // false, stops while kMinLookahead bytes remain.
    void find_matches(bool to_the_end) {
        const std::size_t needed = to_the_end ? 1 : kMinLookahead;
        while (end_ - position_ >= needed) {
            if (take_run()) {
                continue;
            }
            std::size_t length = held_length_;
            std::size_t distance = 0;
            if (end_ - position_ >= kMinMatch) {
                longest_match(remember(position_), length, distance);
                if (length == kMinMatch && distance > kTooFar) {
                    length = held_length_;
                }
            }

            if (held_length_ >= kMinMatch && length == held_length_) {
                // Nothing longer starts here, so the match found one byte back is used.
                add_match(held_length_, held_distance_);
                const std::size_t match_end = position_ - 1 + held_length_;
                std::size_t inside = position_ + 1;
                if (held_distance_ == 1 && held_length_ > 2 * kMinMatch) {
                    inside = remember_run(inside, match_end - kMinMatch);
                }
                for (; inside < match_end; ++inside) {
                    if (end_ - inside >= kMinMatch) {
                        remember(inside);
                    }
                }
                position_ = match_end;
                held_back_ = false;
                held_length_ = kMinMatch - 1;
                if (symbols_.size() == kBlockSymbols) {
                    end_block(false);
                }
            } else {
                if (held_back_) {
                    add_literal(buffer_[position_ - 1]);
                    if (symbols_.size() == kBlockSymbols) {
                        end_block(false);
                    }
                }
                held_back_ = true;
                held_length_ = length > held_length_ ? length : kMinMatch - 1;
                held_distance_ = distance;
                ++position_;
            }
        }
    }

    void add_literal(std::uint8_t byte) {
        symbols_.push_back(byte);
        ++literal_used_[byte];
    }

    void add_match(std::size_t length, std::size_t distance) {
        symbols_.push_back(static_cast<std::uint32_t>(distance << 9 | length));
        ++literal_used_[257 + code_lookup().length[length]];
        ++distance_used_[code_lookup().distance(distance)];
    }

    // How many bits the block's symbols take with the given codes.
    std::uint64_t symbol_bits(const Codes& codes) const {
        std::uint64_t bits = 0;
        for (int symbol = 0; symbol < kLiteralCodes; ++symbol) {
            const int each = codes.literal_bits[symbol] + (symbol > kEndOfBlock ? kLengthExtra[symbol - 257] : 0);
            bits += std::uint64_t{literal_used_[symbol]} * static_cast<unsigned>(each);
        }
        for (int code = 0; code < kDistanceCodes; ++code) {
            const int each = codes.distance_bits[code] + kDistanceExtra[code];
            bits += std::uint64_t{distance_used_[code]} * static_cast<unsigned>(each);
        }
        return bits;
    }

    void put_symbols(const Codes& codes) {
        const CodeLookup& lookup = code_lookup();
        for (const std::uint32_t symbol : symbols_) {
            const std::size_t distance = symbol >> 9;
            if (distance == 0) {
                put_bits(codes.literal_code[symbol], codes.literal_bits[symbol]);
                continue;
            }
            const int length = static_cast<int>(symbol & 0x1FF);
            const int length_code = lookup.length[length];
            put_bits(codes.literal_code[257 + length_code], codes.literal_bits[257 + length_code]);
            put_bits(static_cast<std::uint32_t>(length - kLengthBase[length_code]), kLengthExtra[length_code]);
            const int distance_code = lookup.distance(distance);
            put_bits(codes.distance_code[distance_code], codes.distance_bits[distance_code]);
            put_bits(static_cast<std::uint32_t>(distance) - static_cast<std::uint32_t>(kDistanceBase[distance_code]),
                     kDistanceExtra[distance_code]);
        }
        put_bits(codes.literal_code[kEndOfBlock], codes.literal_bits[kEndOfBlock]);
    }

    // The `size` bytes of input before the current position as a stored
    // block: the block type, padding up to a whole byte, the size, the size
    // with every bit flipped, and the bytes themselves.
    void put_stored(std::size_t size, bool last) {
        put_bits(last ? 1 : 0, 3);
        if (bit_count_ > 0) {
            put_bits(0, 8 - bit_count_);
        }
        const std::uint8_t header[4] = {
            static_cast<std::uint8_t>(size),
            static_cast<std::uint8_t>(size >> 8),
            static_cast<std::uint8_t>(~size),
            static_cast<std::uint8_t>(~size >> 8),
        };
        out_.insert(out_.end(), header, header + 4);
        const std::uint8_t* data = buffer_.data() + position_ - size;
        out_.insert(out_.end(), data, data + size);
    }

    // Writes out the symbols gathered since the last block in whichever of
    // the three block types is smallest: codes made for this block, the fixed
    // codes, or the bytes as they are.
    void end_block(bool last) {
        literal_used_[kEndOfBlock] = 1;

        Codes made;
        build_code_lengths(literal_used_, kLiteralCodes, kMaxCodeBits, made.literal_bits);
        build_code_lengths(distance_used_, kDistanceCodes, kMaxCodeBits, made.distance_bits);
        made.assign();

        // The made codes are sent as their lengths, literals then distances,
        // with trailing unused ones left off. The list is itself shortened
        // (16: repeat the last length, 17 and 18: a run of zeros) and coded.
        int literal_count = kLiteralCodes;
        while (literal_count > 257 && made.literal_bits[literal_count - 1] == 0) {
            --literal_count;
        }
        int distance_count = kDistanceCodes;
        while (distance_count > 1 && made.distance_bits[distance_count - 1] == 0) {
            --distance_count;
        }
        std::uint8_t listed[kLiteralCodes + kDistanceCodes];
        std::copy(made.literal_bits, made.literal_bits + literal_count, listed);
        std::copy(made.distance_bits, made.distance_bits + distance_count, listed + literal_count);
        const int listed_count = literal_count + distance_count;

        struct Item {
            std::uint8_t code;
            std::uint8_t extra;
        };
        Item items[kLiteralCodes + kDistanceCodes];
        int item_count = 0;
        std::uint32_t item_used[kLengthCodes] = {};
        const auto add_item = [&](int code, int extra) {
            items[item_count++] = {static_cast<std::uint8_t>(code), static_cast<std::uint8_t>(extra)};
            ++item_used[code];
        };
        for (int i = 0; i < listed_count;) {
            const int value = listed[i];
            int run = 1;
            while (i + run < listed_count && listed[i + run] == value) {
                ++run;
            }
            i += run;
            if (value == 0) {
                while (run >= 11) {
                    const int taken = std::min(run, 138);
                    add_item(18, taken - 11);
                    run -= taken;
                }
                if (run >= 3) {
                    add_item(17, run - 3);
                    run = 0;
                }
            } else {
                add_item(value, 0);
                --run;
                while (run >= 3) {
                    const int taken = std::min(run, 6);
                    add_item(16, taken - 3);
                    run -= taken;
                }
            }
            for (; run > 0; --run) {
                add_item(value, 0);
            }
        }
        std::uint8_t item_bits[kLengthCodes];
        std::uint16_t item_code[kLengthCodes];
        build_code_lengths(item_used, kLengthCodes, kMaxLengthCodeBits, item_bits);
        assign_codes(item_bits, kLengthCodes, item_code);
        int sent_count = kLengthCodes;
        while (sent_count > 4 && item_bits[kLengthCodeOrder[sent_count - 1]] == 0) {
            --sent_count;
        }

        std::uint64_t made_bits = 3 + 5 + 5 + 4 + 3 * static_cast<std::uint64_t>(sent_count) + symbol_bits(made);
        for (int code = 0; code < kLengthCodes; ++code) {
            const int each = item_bits[code] + kLengthCodeExtra[code];
            made_bits += std::uint64_t{item_used[code]} * static_cast<unsigned>(each);
        }
        const std::uint64_t fixed_bits = 3 + symbol_bits(fixed_codes());

        // A stored block holds at most kMaxStored bytes, which the buffer
        // always still has. After its three-bit type come padding up to a
        // whole byte and four bytes of size.
        const std::uint64_t size = offset_of(position_) - block_start_;
        const std::uint64_t stored_bits = static_cast<std::uint64_t>((8 - (bit_count_ + 3) % 8) % 8) + 35 + size * 8;
        const bool can_store = size <= kMaxStored;

        if (can_store && stored_bits < fixed_bits && stored_bits < made_bits) {
            put_stored(static_cast<std::size_t>(size), last);
        } else if (fixed_bits <= made_bits) {
            put_bits((last ? 1u : 0u) | 1u << 1, 3);
            put_symbols(fixed_codes());
        } else {
            put_bits((last ? 1u : 0u) | 2u << 1, 3);
            put_bits(static_cast<std::uint32_t>(literal_count - 257), 5);
            put_bits(static_cast<std::uint32_t>(distance_count - 1), 5);
            put_bits(static_cast<std::uint32_t>(sent_count - 4), 4);
            for (int i = 0; i < sent_count; ++i) {
                put_bits(item_bits[kLengthCodeOrder[i]], 3);
            }
            for (int i = 0; i < item_count; ++i) {
                put_bits(item_code[items[i].code], item_bits[items[i].code]);
                put_bits(items[i].extra, kLengthCodeExtra[items[i].code]);
            }
            put_symbols(made);
        }

        symbols_.clear();
        std::fill(std::begin(literal_used_), std::end(literal_used_), 0u);
        std::fill(std::begin(distance_used_), std::end(distance_used_), 0u);
        block_start_ = offset_of(position_);
    }

    std::vector<std::uint8_t>& out_;
    std::uint64_t bits_ = 0;  // bits not yet making up a whole byte
    int bit_count_ = 0;
    std::uint32_t checksum_ = 1;

    // The most recent input: buffer_[0..end_) holds the input from
    // buffer_start_ on, and everything before position_ has been turned into symbols,
    // except for one byte while held_back_ is set.
    std::vector<std::uint8_t> buffer_;
    std::uint64_t buffer_start_ = 0;
    std::size_t position_ = 0;
    std::size_t end_ = 0;

    // For finding earlier copies: the last place each hash of three bytes was
    // seen, and for each place in the window the one before it with the same hash.
    std::vector<std::uint64_t> head_;
    std::vector<std::uint64_t> previous_;

    // The byte before position_ has not gone out yet: it starts a match of
    // held_length_ bytes (when that is at least kMinMatch), or is a literal.
    bool held_back_ = false;
    std::size_t held_length_ = kMinMatch - 1;
    std::size_t held_distance_ = 0;

    // The block being gathered. A symbol is a literal byte, or a match as
    // distance << 9 | length.
    std::vector<std::uint32_t> symbols_;
    std::uint32_t literal_used_[kLiteralCodes + 2] = {};
    std::uint32_t distance_used_[kDistanceCodes] = {};
    std::uint64_t block_start_ = 0;
};

Deflater::Deflater(std::vector<std::uint8_t>& out) : impl_(std::make_unique<Impl>(out)) {}

Deflater::~Deflater() = default;

void Deflater::write(const std::uint8_t* data, std::size_t size) {
    impl_->write(data, size);
}

void Deflater::write_repeated(std::uint8_t byte, std::size_t count) {
    impl_->write_repeated(byte, count);
}

void Deflater::finish() {
    impl_->finish();
}

std::vector<std::uint8_t> zlib_compress(const std::uint8_t* data, std::size_t size) {
    std::vector<std::uint8_t> out;
    Deflater deflater(out);
    deflater.write(data, size);
    deflater.finish();
    return out;
}

}  // namespace minipaint
