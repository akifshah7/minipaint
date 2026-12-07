#include <cstddef>
#include <cstdint>
#include <vector>

#include "check.h"
#include "core/checksum.h"

using minipaint::adler32;
using minipaint::crc32;

static const std::uint8_t* bytes(const char* text) {
    return reinterpret_cast<const std::uint8_t*>(text);
}

// Bytes that look random but are the same on every run.
static std::vector<std::uint8_t> noise(std::size_t size, std::uint32_t seed) {
    std::vector<std::uint8_t> data(size);
    for (std::uint8_t& byte : data) {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        byte = static_cast<std::uint8_t>(seed >> 11);
    }
    return data;
}

// The CRC worked out one bit at a time, straight from its definition.
static std::uint32_t crc32_bit_by_bit(const std::vector<std::uint8_t>& data) {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (const std::uint8_t byte : data) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 1) != 0 ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
        }
    }
    return ~crc;
}

// Adler-32 with both sums reduced after every byte, straight from its definition.
static std::uint32_t adler32_byte_by_byte(const std::vector<std::uint8_t>& data) {
    std::uint32_t a = 1;
    std::uint32_t b = 0;
    for (const std::uint8_t byte : data) {
        a = (a + byte) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16) | a;
}

static void crc32_gives_the_published_values() {
    CHECK(crc32(nullptr, 0) == 0);
    CHECK(crc32(bytes("a"), 1) == 0xE8B7BE43u);
    CHECK(crc32(bytes("123456789"), 9) == 0xCBF43926u);
    CHECK(crc32(bytes("The quick brown fox jumps over the lazy dog"), 43) == 0x414FA339u);
    // The CRC every PNG file ends with: that of an IEND chunk, which has no data.
    CHECK(crc32(bytes("IEND"), 4) == 0xAE426082u);
}

static void crc32_matches_the_definition_on_long_input() {
    for (const int size : {1, 255, 256, 70000}) {
        const std::vector<std::uint8_t> data = noise(static_cast<std::size_t>(size), 12345);
        CHECK(crc32(data.data(), data.size()) == crc32_bit_by_bit(data));
    }
    const std::vector<std::uint8_t> ones(100000, 0xFF);
    CHECK(crc32(ones.data(), ones.size()) == crc32_bit_by_bit(ones));
    const std::vector<std::uint8_t> zeros(100000, 0);
    CHECK(crc32(zeros.data(), zeros.size()) == crc32_bit_by_bit(zeros));
}

static void crc32_can_be_worked_out_in_pieces() {
    const std::vector<std::uint8_t> data = noise(5000, 99);
    const std::uint32_t whole = crc32(data.data(), data.size());
    for (const int cut_at : {0, 1, 4, 2500, 4999, 5000}) {
        const std::size_t cut = static_cast<std::size_t>(cut_at);
        const std::uint32_t first = crc32(data.data(), cut);
        CHECK(crc32(data.data() + cut, data.size() - cut, first) == whole);
    }
    std::uint32_t byte_at_a_time = 0;
    for (const std::uint8_t& byte : data) {
        byte_at_a_time = crc32(&byte, 1, byte_at_a_time);
    }
    CHECK(byte_at_a_time == whole);
    // A piece with nothing in it changes nothing.
    CHECK(crc32(data.data(), 0, whole) == whole);
}

static void adler32_gives_the_published_values() {
    CHECK(adler32(nullptr, 0) == 1);
    CHECK(adler32(bytes("a"), 1) == 0x00620062u);
    CHECK(adler32(bytes("Wikipedia"), 9) == 0x11E60398u);
    CHECK(adler32(bytes("123456789"), 9) == 0x091E01DEu);
}

static void adler32_matches_the_definition_on_long_input() {
    // Bytes of 255 make the sums grow fastest, so these are the inputs that
    // would overflow if the sums were reduced too seldom.
    for (const int size : {5551, 5552, 5553, 11104, 1000000}) {
        const std::vector<std::uint8_t> ones(static_cast<std::size_t>(size), 0xFF);
        CHECK(adler32(ones.data(), ones.size()) == adler32_byte_by_byte(ones));
    }
    const std::vector<std::uint8_t> data = noise(300000, 4242);
    CHECK(adler32(data.data(), data.size()) == adler32_byte_by_byte(data));
}

static void adler32_can_be_worked_out_in_pieces() {
    const std::vector<std::uint8_t> data(20000, 0xFF);
    const std::uint32_t whole = adler32(data.data(), data.size());
    for (const int cut_at : {0, 1, 5552, 9999, 20000}) {
        const std::size_t cut = static_cast<std::size_t>(cut_at);
        const std::uint32_t first = adler32(data.data(), cut);
        CHECK(adler32(data.data() + cut, data.size() - cut, first) == whole);
    }
    std::uint32_t byte_at_a_time = 1;
    for (const std::uint8_t& byte : data) {
        byte_at_a_time = adler32(&byte, 1, byte_at_a_time);
    }
    CHECK(byte_at_a_time == whole);
    CHECK(adler32(data.data(), 0, whole) == whole);
}

int main() {
    crc32_gives_the_published_values();
    crc32_matches_the_definition_on_long_input();
    crc32_can_be_worked_out_in_pieces();
    adler32_gives_the_published_values();
    adler32_matches_the_definition_on_long_input();
    adler32_can_be_worked_out_in_pieces();
    return check_result();
}
