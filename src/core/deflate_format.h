#pragma once

#include <cstddef>

// The numbers of the deflate format (RFC 1951), which the compressor and the
// decompressor share.

namespace minipaint::deflate_format {

inline constexpr std::size_t kWindow = 32768;  // how far back a match may reach
inline constexpr std::size_t kMinMatch = 3;
inline constexpr std::size_t kMaxMatch = 258;
inline constexpr int kLiteralCodes = 286;  // 256 bytes, end of block, 29 match lengths
inline constexpr int kDistanceCodes = 30;
inline constexpr int kLengthCodes = 19;  // the codes that spell out the other two trees
inline constexpr int kEndOfBlock = 256;
inline constexpr int kMaxCodeBits = 15;
inline constexpr int kMaxLengthCodeBits = 7;
inline constexpr std::size_t kMaxStored = 65535;

// Section 3.2.5: the first length or distance of each code and how many extra
// bits follow it.
inline constexpr int kLengthBase[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                        31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
inline constexpr int kLengthExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                         2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
inline constexpr int kDistanceBase[30] = {1,    2,    3,    4,    5,    7,    9,    13,    17,    25,
                                          33,   49,   65,   97,   129,  193,  257,  385,   513,   769,
                                          1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
inline constexpr int kDistanceExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                           6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

// Section 3.2.7: the order in which the lengths of the length codes are sent,
// and how many extra bits follow each length code. Only 16, 17 and 18 have
// any: they stand for a run, and the bits say how long it is.
inline constexpr int kLengthCodeOrder[kLengthCodes] = {16, 17, 18, 0, 8,  7, 9,  6, 10, 5,
                                                       11, 4,  12, 3, 13, 2, 14, 1, 15};
inline constexpr int kLengthCodeExtra[kLengthCodes] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 3, 7};

}  // namespace minipaint::deflate_format
