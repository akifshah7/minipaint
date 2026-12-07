#include "core/png.h"

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

#include "core/checksum.h"
#include "core/deflate.h"
#include "core/inflate.h"

namespace minipaint {

namespace {

constexpr std::uint8_t kSignature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
constexpr std::size_t kBytesPerPixel = 4;
constexpr int kFilters = 5;

void put_u32(std::uint8_t* at, std::uint32_t value) {
    at[0] = static_cast<std::uint8_t>(value >> 24);
    at[1] = static_cast<std::uint8_t>(value >> 16);
    at[2] = static_cast<std::uint8_t>(value >> 8);
    at[3] = static_cast<std::uint8_t>(value);
}

std::uint32_t get_u32(const std::uint8_t* at) {
    return static_cast<std::uint32_t>(at[0]) << 24 | static_cast<std::uint32_t>(at[1]) << 16 |
           static_cast<std::uint32_t>(at[2]) << 8 | static_cast<std::uint32_t>(at[3]);
}

// Starts a chunk: a length to be filled in by end_chunk, then the four-letter
// type. The chunk's data is whatever is appended to `file` between the two.
std::size_t begin_chunk(std::vector<std::uint8_t>& file, const char* type) {
    const std::size_t start = file.size();
    file.insert(file.end(), 4, 0);
    file.insert(file.end(), type, type + 4);
    return start;
}

// Fills in the chunk's length and closes it with the CRC of its type and data.
void end_chunk(std::vector<std::uint8_t>& file, std::size_t start) {
    const std::size_t size = file.size() - start - 8;
    put_u32(file.data() + start, static_cast<std::uint32_t>(size));
    const std::uint32_t crc = crc32(file.data() + start + 4, size + 4);
    file.insert(file.end(), 4, 0);
    put_u32(file.data() + file.size() - 4, crc);
}

// The PNG predictor for filter 4: whichever of left, above and above-left is
// nearest to left + above - above-left.
int paeth(int left, int above, int above_left) {
    const int estimate = left + above - above_left;
    const int from_left = std::abs(estimate - left);
    const int from_above = std::abs(estimate - above);
    const int from_above_left = std::abs(estimate - above_left);
    if (from_left <= from_above && from_left <= from_above_left) {
        return left;
    }
    return from_above <= from_above_left ? above : above_left;
}

// Applies one of the five PNG row filters: each byte is replaced by its
// difference from a prediction made from the bytes already seen (0: none,
// 1: the pixel to the left, 2: the row above, 3: the mean of those two,
// 4: paeth). Pixels off the left or top edge count as zero. Returns the sum
// of the results read as signed numbers, which is small when the filter fits.
//
// Each filter has a loop of its own with nothing to decide inside it, so the
// compiler can work on many bytes at a time. The first pixel has no pixel to
// its left and is done apart.
std::uint64_t filter_row(int filter, const std::uint8_t* row, const std::uint8_t* above, std::size_t size,
                         std::uint8_t* out) {
    const std::size_t first = std::min(size, kBytesPerPixel);
    switch (filter) {
    case 1:
        for (std::size_t i = 0; i < first; ++i) {
            out[i] = row[i];
        }
        for (std::size_t i = first; i < size; ++i) {
            out[i] = static_cast<std::uint8_t>(row[i] - row[i - kBytesPerPixel]);
        }
        break;
    case 2:
        for (std::size_t i = 0; i < size; ++i) {
            out[i] = static_cast<std::uint8_t>(row[i] - above[i]);
        }
        break;
    case 3:
        for (std::size_t i = 0; i < first; ++i) {
            out[i] = static_cast<std::uint8_t>(row[i] - above[i] / 2);
        }
        for (std::size_t i = first; i < size; ++i) {
            out[i] = static_cast<std::uint8_t>(row[i] - (row[i - kBytesPerPixel] + above[i]) / 2);
        }
        break;
    case 4:
        for (std::size_t i = 0; i < first; ++i) {
            out[i] = static_cast<std::uint8_t>(row[i] - paeth(0, above[i], 0));
        }
        // paeth() spelled out in 16-bit numbers, which are wide enough for it
        // and let twice as many bytes be worked on at a time as ints would.
        for (std::size_t i = first; i < size; ++i) {
            const std::int16_t left = row[i - kBytesPerPixel];
            const std::int16_t up = above[i];
            const std::int16_t up_left = above[i - kBytesPerPixel];
            const std::int16_t from_left = static_cast<std::int16_t>(std::abs(up - up_left));
            const std::int16_t from_up = static_cast<std::int16_t>(std::abs(left - up_left));
            const std::int16_t from_up_left = static_cast<std::int16_t>(std::abs(left + up - 2 * up_left));
            const std::int16_t predicted =
                from_left <= from_up && from_left <= from_up_left ? left : from_up <= from_up_left ? up : up_left;
            out[i] = static_cast<std::uint8_t>(row[i] - predicted);
        }
        break;
    default:
        std::memcpy(out, row, size);
        break;
    }
    // The sum, added up in blocks small enough for a 16-bit total: each byte
    // counts for 128 at most.
    constexpr std::size_t kBlock = 256;
    std::uint64_t sum = 0;
    std::size_t i = 0;
    for (; i + kBlock <= size; i += kBlock) {
        std::uint16_t block = 0;
        for (std::size_t j = 0; j < kBlock; ++j) {
            const std::uint8_t value = out[i + j];
            block = static_cast<std::uint16_t>(block + (value < 128 ? value : static_cast<std::uint8_t>(-value)));
        }
        sum += block;
    }
    for (; i < size; ++i) {
        sum += out[i] < 128 ? out[i] : 256u - out[i];
    }
    return sum;
}

// Undoes a row filter in place: each byte gets back the prediction that
// filter_row took away, made from bytes that have been put right already.
// "Left" is the same channel of the pixel before, pixel_size bytes back.
// Returns false for a filter number that does not exist.
bool unfilter_row(int filter, std::uint8_t* row, const std::uint8_t* above, std::size_t size, std::size_t pixel_size) {
    if (filter < 0 || filter >= kFilters) {
        return false;
    }
    for (std::size_t i = 0; filter != 0 && i < size; ++i) {
        const int left = i >= pixel_size ? row[i - pixel_size] : 0;
        const int up = above[i];
        const int up_left = i >= pixel_size ? above[i - pixel_size] : 0;
        int predicted = 0;
        switch (filter) {
            case 1: predicted = left; break;
            case 2: predicted = up; break;
            case 3: predicted = (left + up) / 2; break;
            default: predicted = paeth(left, up, up_left); break;
        }
        row[i] = static_cast<std::uint8_t>(row[i] + predicted);
    }
    return true;
}

// What a PNG header says the picture is, in words. The depth and colour type
// must be a pair the format allows.
std::string describe_format(int depth, int colour_type, bool interlaced) {
    const char* kind = colour_type == 0   ? "greyscale"
                       : colour_type == 2 ? "RGB"
                       : colour_type == 3 ? "palette"
                       : colour_type == 4 ? "greyscale with alpha"
                                          : "RGBA";
    return std::to_string(depth) + "-bit " + kind + (interlaced ? ", interlaced" : "");
}

const char kCutOff[] = "the file is cut off";

std::string damaged(const std::string& how) {
    return "the file is damaged: " + how;
}

}  // namespace

std::vector<std::uint8_t> encode_png(const Canvas& canvas) {
    std::vector<std::uint8_t> file(kSignature, kSignature + 8);

    const std::size_t header = begin_chunk(file, "IHDR");
    file.insert(file.end(), 13, 0);
    put_u32(file.data() + header + 8, static_cast<std::uint32_t>(canvas.width()));
    put_u32(file.data() + header + 12, static_cast<std::uint32_t>(canvas.height()));
    file[header + 16] = 8;  // bits per channel
    file[header + 17] = 6;  // colour type: red, green, blue, alpha
    // Compression method, filter method and interlacing stay 0: the only
    // methods there are, and not interlaced.
    end_chunk(file, header);

    // The pixels go into one IDAT chunk. A chunk can hold 2^31 - 1 bytes, and
    // the largest canvas is under 2^29 even if nothing compresses.
    const std::size_t pixels = begin_chunk(file, "IDAT");
    {
        // A canvas row is already what the file wants: four bytes a pixel,
        // red, green, blue, alpha.
        static_assert(sizeof(Colour) == kBytesPerPixel, "a colour is four bytes, in the file's order");
        const auto bytes_of_row = [&](int y) { return reinterpret_cast<const std::uint8_t*>(canvas.row(y)); };
        const std::size_t row_size = static_cast<std::size_t>(canvas.width()) * kBytesPerPixel;
        // The row above the first one counts as all zeros.
        const std::vector<std::uint8_t> zeros(row_size, 0);
        // A filtered row is its filter number followed by the filtered bytes.
        std::vector<std::uint8_t> best(row_size + 1);
        std::vector<std::uint8_t> trial(row_size + 1);
        Deflater deflater(file);
        for (int y = 0; y < canvas.height(); ++y) {
            const std::uint8_t* const row = bytes_of_row(y);
            const std::uint8_t* const above = y > 0 ? bytes_of_row(y - 1) : zeros.data();
            // Each row gets the filter that leaves the smallest numbers,
            // which is usually the one that compresses best. A filter that
            // leaves nothing but zeros cannot be bettered.
            //
            // A row that is the same as the one above needs no trying out:
            // filter 2 leaves nothing but zeros, and of the two tried before
            // it, filter 0 does so only for a row of zeros and filter 1 never
            // does without filter 0.
            if (std::memcmp(row, above, row_size) == 0) {
                const std::uint8_t filter = std::memcmp(row, zeros.data(), row_size) == 0 ? 0 : 2;
                deflater.write(&filter, 1);
                deflater.write_repeated(0, row_size);
                continue;
            }
            std::uint64_t best_sum = 0;
            for (int filter = 0; filter < kFilters && (filter == 0 || best_sum != 0); ++filter) {
                const std::uint64_t sum = filter_row(filter, row, above, row_size, trial.data() + 1);
                if (filter == 0 || sum < best_sum) {
                    trial[0] = static_cast<std::uint8_t>(filter);
                    best.swap(trial);
                    best_sum = sum;
                }
            }
            deflater.write(best.data(), best.size());
        }
        deflater.finish();
    }
    end_chunk(file, pixels);

    end_chunk(file, begin_chunk(file, "IEND"));
    return file;
}

bool save_png(const Canvas& canvas, const std::string& path, std::string& error) {
    const std::vector<std::uint8_t> file = encode_png(canvas);

    std::FILE* out = std::fopen(path.c_str(), "wb");
    if (out == nullptr) {
        error = "cannot write " + path + ": " + std::strerror(errno);
        return false;
    }
    const bool written = std::fwrite(file.data(), 1, file.size(), out) == file.size();
    const int write_errno = errno;
    const bool closed = std::fclose(out) == 0;
    if (!written || !closed) {
        error = "cannot write " + path + ": " + std::strerror(written ? errno : write_errno);
        return false;
    }
    return true;
}

bool decode_png(const std::uint8_t* data, std::size_t size, Canvas& canvas, std::string& error) {
    if (size < 8 || !std::equal(kSignature, kSignature + 8, data)) {
        error = "not a PNG file";
        return false;
    }

    // The file is a row of chunks: a length, a four-letter type, that many
    // bytes of data, and the CRC of type and data. The header comes first and
    // IEND last, and the pixels are in one or more IDAT chunks side by side,
    // which together hold one zlib stream.
    int width = 0;
    int height = 0;
    int depth = 0;
    int colour_type = 0;
    bool have_header = false;
    // In a palette picture a pixel is a number, and stands for the colour
    // with that number in the list the PLTE chunk gives.
    std::vector<Colour> palette;
    bool have_transparency = false;
    bool pixels_over = false;
    std::vector<ByteSpan> pixel_data;
    std::size_t at = 8;
    for (bool ended = false; !ended;) {
        if (size - at < 12) {
            error = kCutOff;
            return false;
        }
        const std::uint32_t length = get_u32(data + at);
        if (length > size - at - 12) {
            error = kCutOff;
            return false;
        }
        const std::uint8_t* type = data + at + 4;
        const std::uint8_t* body = type + 4;
        at += 12 + length;
        if (crc32(type, length + 4) != get_u32(body + length)) {
            error = damaged("a checksum does not match");
            return false;
        }
        const auto is = [&](const char* name) { return std::equal(type, type + 4, name); };
        const auto letter = [](std::uint8_t c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); };
        if (!std::all_of(type, type + 4, letter)) {
            error = damaged("a chunk has a type that is not four letters");
            return false;
        }

        if (!have_header) {
            if (!is("IHDR") || length != 13) {
                error = damaged("it does not start with a header");
                return false;
            }
            const std::uint32_t wide = get_u32(body);
            const std::uint32_t high = get_u32(body + 4);
            depth = body[8];
            colour_type = body[9];
            // Each colour type allows only some depths: greyscale 1 to 16,
            // RGB 8 and 16, palette 1 to 8, the two with alpha 8 and 16.
            const bool power_of_two = depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16;
            const bool pair_allowed = colour_type == 0   ? power_of_two
                                      : colour_type == 3 ? power_of_two && depth <= 8
                                                         : (colour_type == 2 || colour_type == 4 || colour_type == 6) &&
                                                               (depth == 8 || depth == 16);
            // After them come the compression and filter methods, of which
            // PNG has one each, numbered 0, and whether the rows are interlaced.
            if (wide == 0 || high == 0 || wide > 0x7FFFFFFF || high > 0x7FFFFFFF || !pair_allowed || body[10] != 0 ||
                body[11] != 0 || body[12] > 1) {
                error = damaged("its header is not valid");
                return false;
            }
            if (depth > 8 || body[12] != 0) {
                error = "the picture is " + describe_format(depth, colour_type, body[12] != 0) +
                        ", and so far only pictures of 8 bits or fewer that are not interlaced can be opened";
                return false;
            }
            const std::uint32_t largest = Canvas::kMaxSize;
            if (wide > largest || high > largest) {
                const std::string limit = std::to_string(largest);
                error = "the picture is " + std::to_string(wide) + " x " + std::to_string(high) +
                        " pixels, and the largest canvas is " + limit + " x " + limit;
                return false;
            }
            width = static_cast<int>(wide);
            height = static_cast<int>(high);
            have_header = true;
        } else if (is("IDAT")) {
            if (pixels_over) {
                error = damaged("its pixel data is in more than one place");
                return false;
            }
            if (colour_type == 3 && palette.empty()) {
                error = damaged("it has no palette");
                return false;
            }
            pixel_data.push_back(ByteSpan{body, length});
        } else {
            pixels_over = !pixel_data.empty();
            if (is("IEND")) {
                ended = true;
            } else if (is("IHDR")) {
                error = damaged("it has two headers");
                return false;
            } else if (is("PLTE") && colour_type == 3) {
                // Three bytes for each colour, at most 256 colours, once,
                // before the pixels. A second palette after the pixels gets
                // here too: without a first one the pixels were refused.
                if (!palette.empty()) {
                    error = damaged("it has two palettes");
                    return false;
                }
                if (length == 0 || length % 3 != 0 || length > 3 * 256) {
                    error = damaged("its palette is not valid");
                    return false;
                }
                for (std::uint32_t i = 0; i < length; i += 3) {
                    palette.push_back(Colour{body[i], body[i + 1], body[i + 2], 255});
                }
            } else if (is("tRNS") && colour_type == 3) {
                // The alphas of the palette's colours, in the same order,
                // between the palette and the pixels. The colours it stops
                // short of are opaque.
                if (palette.empty() || have_transparency || pixels_over || length > palette.size()) {
                    error = damaged("the transparency of its palette is not valid");
                    return false;
                }
                have_transparency = true;
                for (std::uint32_t i = 0; i < length; ++i) {
                    palette[i].a = body[i];
                    if (body[i] == 0) {
                        palette[i] = kTransparent;
                    }
                }
            } else if (is("tRNS") && (colour_type == 0 || colour_type == 2)) {
                // In an RGB or greyscale picture without alpha this chunk
                // names one colour that is to be seen through. Opened as it
                // stands, the picture would have lost that without a word.
                error = "the picture is " + describe_format(depth, colour_type, false) +
                        " with one colour marked as transparent, which cannot be opened yet";
                return false;
            } else if ((type[0] & 0x20) == 0 && !is("PLTE")) {
                // A capital first letter marks a chunk that a reader has to
                // understand. A palette is the only such chunk left; pictures
                // of the other kinds may carry one, and have no use for it.
                error = "it needs something this program does not know about: a chunk of type " +
                        std::string(type, type + 4);
                return false;
            }
        }
    }
    if (pixel_data.empty()) {
        error = damaged("it has no pixel data");
        return false;
    }

    // Decompressed, the pixels are rows of one filter number and then the
    // row's pixels. With red, green and blue a pixel is four bytes, or three
    // if the picture has no alpha. A greyscale pixel with alpha is two bytes.
    // In a palette picture and a greyscale one without alpha a pixel is one
    // number of as many bits as the header says, packed from the top bit of
    // each byte down, with the last byte of a row padded out. A row is put
    // right and stored as soon as it is whole; anything after the last row
    // is ignored.
    Canvas loaded(width, height);
    const bool numbered = colour_type == 0 || colour_type == 3;
    const std::size_t pixel_bits = numbered ? static_cast<std::size_t>(depth)
                                   : colour_type == 4 ? 16
                                   : colour_type == 2 ? 24
                                                      : 32;
    // The filters work on whole bytes, and take pixels smaller than a byte
    // a byte at a time.
    const std::size_t pixel_size = std::max<std::size_t>(pixel_bits / 8, 1);
    const std::size_t row_size = (static_cast<std::size_t>(width) * pixel_bits + 7) / 8;
    std::vector<std::uint8_t> row(row_size + 1);
    std::vector<std::uint8_t> above(row_size + 1, 0);
    std::size_t filled = 0;
    int y = 0;
    const char* fault = nullptr;
    const auto take_rows = [&](const std::uint8_t* bytes, std::size_t count) {
        while (count > 0 && y < height && fault == nullptr) {
            const std::size_t taken = std::min(count, row.size() - filled);
            std::copy(bytes, bytes + taken, row.begin() + static_cast<std::ptrdiff_t>(filled));
            filled += taken;
            bytes += taken;
            count -= taken;
            if (filled < row.size()) {
                break;
            }
            if (!unfilter_row(row[0], row.data() + 1, above.data() + 1, row_size, pixel_size)) {
                fault = "a row has a filter that does not exist";
                break;
            }
            const std::uint8_t* pixels = row.data() + 1;
            for (int x = 0; x < width && fault == nullptr; ++x) {
                if (numbered) {
                    const std::size_t highest = (1u << pixel_bits) - 1;
                    const std::size_t bit = static_cast<std::size_t>(x) * pixel_bits;
                    const std::size_t shift = 8 - pixel_bits - bit % 8;
                    const std::size_t number = (pixels[bit / 8] >> shift) & highest;
                    if (colour_type == 0) {
                        // The shades run evenly from black, 0, to white,
                        // the highest number.
                        const std::uint8_t shade = static_cast<std::uint8_t>(number * 255 / highest);
                        loaded.set(x, y, Colour{shade, shade, shade, 255});
                    } else if (number < palette.size()) {
                        loaded.set(x, y, palette[number]);
                    } else {
                        fault = "a pixel has a colour that is not in its palette";
                    }
                } else {
                    // The alpha, if the picture has it, is a pixel's last byte.
                    const std::uint8_t* pixel = pixels + static_cast<std::size_t>(x) * pixel_size;
                    const std::uint8_t alpha = colour_type == 2 ? 255 : pixel[pixel_size - 1];
                    const Colour colour = colour_type == 4 ? Colour{pixel[0], pixel[0], pixel[0], alpha}
                                                           : Colour{pixel[0], pixel[1], pixel[2], alpha};
                    loaded.set(x, y, alpha == 0 ? kTransparent : colour);
                }
            }
            row.swap(above);
            filled = 0;
            ++y;
        }
    };
    std::string reason;
    if (!zlib_decompress(pixel_data, take_rows, reason)) {
        error = damaged(reason);
        return false;
    }
    if (fault != nullptr) {
        error = damaged(fault);
        return false;
    }
    if (y < height) {
        error = damaged("its pixel data ends early");
        return false;
    }
    canvas = std::move(loaded);
    return true;
}

bool load_png(const std::string& path, Canvas& canvas, std::string& error) {
    std::FILE* in = std::fopen(path.c_str(), "rb");
    if (in == nullptr) {
        error = "cannot open " + path + ": " + std::strerror(errno);
        return false;
    }
    std::vector<std::uint8_t> file;
    std::uint8_t piece[65536];
    std::size_t count = 0;
    while ((count = std::fread(piece, 1, sizeof piece, in)) > 0) {
        file.insert(file.end(), piece, piece + count);
    }
    const bool read = std::ferror(in) == 0;
    const int read_errno = errno;
    std::fclose(in);
    if (!read) {
        error = "cannot open " + path + ": " + std::strerror(read_errno);
        return false;
    }

    std::string reason;
    if (!decode_png(file.data(), file.size(), canvas, reason)) {
        error = "cannot open " + path + ": " + reason;
        return false;
    }
    return true;
}

}  // namespace minipaint
