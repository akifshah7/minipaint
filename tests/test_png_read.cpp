// The PNG reader: what our own writer makes, files put together by hand
// chunk by chunk, and files that must be refused. Files written by another
// program are read in test_png_convert.
//
//   test_png_read <work folder>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>
#include <vector>

#include "check.h"
#include "core/canvas.h"
#include "core/checksum.h"
#include "core/colour.h"
#include "core/deflate.h"
#include "core/draw.h"
#include "core/png.h"

using minipaint::Canvas;
using minipaint::Colour;
using minipaint::crc32;
using minipaint::decode_png;
using minipaint::encode_png;
using minipaint::kBlack;
using minipaint::kTransparent;
using minipaint::load_png;
using minipaint::save_png;
using minipaint::zlib_compress;

using Bytes = std::vector<std::uint8_t>;

static const char kNotPng[] = "not a PNG file";
static const char kCutOff[] = "the file is cut off";
static const char kBadChecksum[] = "the file is damaged: a checksum does not match";
static const char kBadHeader[] = "the file is damaged: its header is not valid";
static const char kOtherKind[] = ", and so far only pictures of 8 bits or fewer that are not interlaced can be opened";

// ---- putting files together ----

static void append(Bytes& to, const Bytes& more) {
    to.insert(to.end(), more.begin(), more.end());
}

static Bytes u32(std::uint32_t value) {
    return {static_cast<std::uint8_t>(value >> 24), static_cast<std::uint8_t>(value >> 16),
            static_cast<std::uint8_t>(value >> 8), static_cast<std::uint8_t>(value)};
}

// A chunk: the length of its data, its type, the data, the CRC of type and data.
static Bytes chunk(const char* type, const Bytes& data) {
    Bytes out = u32(static_cast<std::uint32_t>(data.size()));
    out.insert(out.end(), type, type + 4);
    append(out, data);
    append(out, u32(crc32(out.data() + 4, data.size() + 4)));
    return out;
}

static Bytes header(std::uint32_t width, std::uint32_t height, int depth = 8, int colour_type = 6, int interlace = 0,
                    int compression = 0, int filter = 0) {
    Bytes data = u32(width);
    append(data, u32(height));
    for (const int value : {depth, colour_type, compression, filter, interlace}) {
        data.push_back(static_cast<std::uint8_t>(value));
    }
    return chunk("IHDR", data);
}

// The pixel chunk for rows given as they are before compression: for each
// row a filter number, then the row's pixels.
static Bytes pixels(const Bytes& rows) {
    return chunk("IDAT", zlib_compress(rows.data(), rows.size()));
}

static Bytes end() {
    return chunk("IEND", {});
}

static Bytes file_of(std::initializer_list<Bytes> chunks) {
    Bytes file = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    for (const Bytes& each : chunks) {
        append(file, each);
    }
    return file;
}

// The canvas's rows with filter 0, which leaves the bytes as they are.
static Bytes plain_rows(const Canvas& canvas) {
    Bytes rows;
    for (int y = 0; y < canvas.height(); ++y) {
        rows.push_back(0);
        for (int x = 0; x < canvas.width(); ++x) {
            const Colour colour = canvas.get(x, y);
            append(rows, {colour.r, colour.g, colour.b, colour.a});
        }
    }
    return rows;
}

// The same for a file without alpha: three bytes for every pixel.
static Bytes plain_rows_without_alpha(const Canvas& canvas) {
    Bytes rows;
    for (int y = 0; y < canvas.height(); ++y) {
        rows.push_back(0);
        for (int x = 0; x < canvas.width(); ++x) {
            const Colour colour = canvas.get(x, y);
            append(rows, {colour.r, colour.g, colour.b});
        }
    }
    return rows;
}

// A file of 8-bit RGB without alpha (colour type 2) with the canvas's colours.
static Bytes file_without_alpha(const Canvas& canvas) {
    const std::uint32_t width = static_cast<std::uint32_t>(canvas.width());
    const std::uint32_t height = static_cast<std::uint32_t>(canvas.height());
    return file_of({header(width, height, 8, 2), pixels(plain_rows_without_alpha(canvas)), end()});
}

// The same for a greyscale file with alpha: a shade and an alpha for every
// pixel, the shade being the canvas's red.
static Bytes plain_rows_of_shades_with_alpha(const Canvas& canvas) {
    Bytes rows;
    for (int y = 0; y < canvas.height(); ++y) {
        rows.push_back(0);
        for (int x = 0; x < canvas.width(); ++x) {
            const Colour colour = canvas.get(x, y);
            append(rows, {colour.r, colour.a});
        }
    }
    return rows;
}

// The palette chunk: three bytes for each colour, the alphas left out.
static Bytes palette_chunk(const std::vector<Colour>& colours) {
    Bytes data;
    for (const Colour& colour : colours) {
        append(data, {colour.r, colour.g, colour.b});
    }
    return chunk("PLTE", data);
}

// The chunk that gives a palette its alphas: a byte for each colour.
static Bytes alphas_chunk(const std::vector<Colour>& colours) {
    Bytes data;
    for (const Colour& colour : colours) {
        data.push_back(colour.a);
    }
    return chunk("tRNS", data);
}

// Rows of a palette or greyscale picture with filter 0: `width` numbers to a
// row, each `depth` bits, packed from the top bit of each byte down. The bits left
// over in the last byte of a row are set to `padding`.
static Bytes packed_rows(const std::vector<int>& numbers, int width, int depth, int padding = 0) {
    Bytes rows;
    for (std::size_t start = 0; start < numbers.size(); start += static_cast<std::size_t>(width)) {
        rows.push_back(0);
        int byte = 0;
        int bits = 0;
        for (int x = 0; x < width; ++x) {
            byte = byte << depth | numbers[start + static_cast<std::size_t>(x)];
            bits += depth;
            if (bits == 8) {
                rows.push_back(static_cast<std::uint8_t>(byte));
                byte = 0;
                bits = 0;
            }
        }
        for (; bits != 0 && bits < 8; ++bits) {
            byte = byte << 1 | padding;
        }
        if (bits == 8) {
            rows.push_back(static_cast<std::uint8_t>(byte));
        }
    }
    return rows;
}

// ---- pictures ----

static bool same(const Canvas& a, const Canvas& b) {
    if (a.width() != b.width() || a.height() != b.height()) {
        return false;
    }
    for (int y = 0; y < a.height(); ++y) {
        for (int x = 0; x < a.width(); ++x) {
            if (a.get(x, y) != b.get(x, y)) {
                return false;
            }
        }
    }
    return true;
}

// A canvas with no two neighbouring pixels alike and no pixel fully transparent.
static Canvas speckled(int width, int height, std::uint32_t seed = 1) {
    Canvas canvas(width, height);
    seed += static_cast<std::uint32_t>(width * 131 + height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            canvas.set(x, y, Colour{static_cast<std::uint8_t>(seed), static_cast<std::uint8_t>(seed >> 8),
                                    static_cast<std::uint8_t>(seed >> 16), static_cast<std::uint8_t>(seed >> 24 | 1)});
        }
    }
    return canvas;
}

// As many colours as asked for, no two alike and none fully transparent.
static std::vector<Colour> some_colours(int count, std::uint32_t seed = 5) {
    std::vector<Colour> colours;
    for (int i = 0; i < count; ++i) {
        seed = seed * 1664525u + 1013904223u;
        colours.push_back(Colour{static_cast<std::uint8_t>(i), static_cast<std::uint8_t>(seed >> 8),
                                 static_cast<std::uint8_t>(seed >> 16), static_cast<std::uint8_t>(seed >> 24 | 1)});
    }
    return colours;
}

// The same, all opaque, which is how a palette's colours are without alphas.
static std::vector<Colour> opaque_colours(int count) {
    std::vector<Colour> colours = some_colours(count);
    for (Colour& colour : colours) {
        colour.a = 255;
    }
    return colours;
}

// Numbers below `limit` for a picture of that size, changing all the time.
static std::vector<int> some_numbers(int width, int height, int limit, std::uint32_t seed = 9) {
    std::vector<int> numbers;
    for (int i = 0; i < width * height; ++i) {
        seed = seed * 1664525u + 1013904223u;
        numbers.push_back(static_cast<int>((seed >> 16) % static_cast<std::uint32_t>(limit)));
    }
    return numbers;
}

// The picture those numbers make with those colours.
static Canvas coloured(const std::vector<int>& numbers, int width, const std::vector<Colour>& colours) {
    Canvas canvas(width, static_cast<int>(numbers.size()) / width);
    for (std::size_t i = 0; i < numbers.size(); ++i) {
        canvas.set(static_cast<int>(i) % width, static_cast<int>(i) / width,
                   colours[static_cast<std::size_t>(numbers[i])]);
    }
    return canvas;
}

// The picture those numbers make as shades of grey at that depth, where 0 is
// black and the highest number white: a step is 255 at one bit, 85 at two,
// 17 at four and 1 at eight.
static Canvas shaded(const std::vector<int>& numbers, int width, int depth) {
    const int step = depth == 1 ? 255 : depth == 2 ? 85 : depth == 4 ? 17 : 1;
    Canvas canvas(width, static_cast<int>(numbers.size()) / width);
    for (std::size_t i = 0; i < numbers.size(); ++i) {
        const std::uint8_t shade = static_cast<std::uint8_t>(numbers[i] * step);
        canvas.set(static_cast<int>(i) % width, static_cast<int>(i) / width, Colour{shade, shade, shade, 255});
    }
    return canvas;
}

// A canvas of greys with all sorts of alpha, none fully transparent.
static Canvas speckled_grey(int width, int height, std::uint32_t seed = 1) {
    Canvas canvas = speckled(width, height, seed);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const Colour colour = canvas.get(x, y);
            canvas.set(x, y, Colour{colour.r, colour.r, colour.r, colour.a});
        }
    }
    return canvas;
}

// The canvas with every pixel made opaque, its colour kept.
static Canvas opaque(const Canvas& canvas) {
    Canvas out = canvas;
    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            Colour colour = canvas.get(x, y);
            colour.a = 255;
            out.set(x, y, colour);
        }
    }
    return out;
}

// What the tools leave: shapes in a few colours on white, some transparent.
static Canvas drawing() {
    Canvas canvas;
    const auto filled_box = [&](int x0, int y0, int x1, int y1, Colour colour) {
        minipaint::walk_filled_rectangle(x0, y0, x1, y1, [&](int x, int y) { canvas.set(x, y, colour); });
    };
    filled_box(40, 30, 300, 200, Colour{255, 0, 0, 255});
    filled_box(500, 20, 620, 140, kTransparent);
    filled_box(20, 380, 180, 460, Colour{0, 128, 0, 128});
    minipaint::walk_filled_ellipse(200, 100, 600, 420, [&](int x, int y) { canvas.set(x, y, Colour{0, 0, 255, 255}); });
    minipaint::walk_ellipse(10, 10, 630, 470, [&](int x, int y) { canvas.set(x, y, kBlack); });
    for (int i = 0; i < 20; ++i) {
        minipaint::draw_line(canvas, i * 30, 0, 639 - i * 17, 479, i % 3 == 0 ? kTransparent : kBlack);
    }
    return canvas;
}

// A canvas to load into, which a refused file must leave as it is.
static Canvas marked() {
    Canvas canvas(5, 4);
    canvas.set(1, 2, Colour{1, 2, 3, 4});
    canvas.set(4, 3, kBlack);
    return canvas;
}

// Whether the file is read, giving that picture.
static bool reads_as(const Bytes& file, const Canvas& expected) {
    Canvas canvas = marked();
    std::string error;
    if (!decode_png(file.data(), file.size(), canvas, error)) {
        std::fprintf(stderr, "refused: %s\n", error.c_str());
        return false;
    }
    return same(canvas, expected);
}

// Whether the file is refused for that reason, with the canvas left alone.
static bool refused(const Bytes& file, const std::string& reason) {
    Canvas canvas = marked();
    std::string error;
    if (decode_png(file.data(), file.size(), canvas, error)) {
        std::fprintf(stderr, "was read\n");
        return false;
    }
    if (error != reason) {
        std::fprintf(stderr, "refused with: %s\n", error.c_str());
        return false;
    }
    return same(canvas, marked());
}

// ---- reading ----

static void what_we_write_reads_back() {
    const Canvas pictures[] = {
        Canvas(),          drawing(),           speckled(1, 1),              speckled(2, 1),  speckled(1, 2),
        speckled(3, 5),    speckled(300, 200),  Canvas(Canvas::kMaxSize, 1), Canvas(1, Canvas::kMaxSize),
        speckled(Canvas::kMaxSize, 2), speckled(2, Canvas::kMaxSize),
    };
    for (const Canvas& picture : pictures) {
        CHECK(reads_as(encode_png(picture), picture));
    }

    // Every size from 1 x 1 to 12 x 12.
    for (int height = 1; height <= 12; ++height) {
        for (int width = 1; width <= 12; ++width) {
            const Canvas picture = speckled(width, height, 7);
            CHECK(reads_as(encode_png(picture), picture));
        }
    }
}

static void canvas_takes_the_size_of_the_file() {
    Canvas canvas(5, 4);
    std::string error;
    const Bytes wide = encode_png(speckled(40, 3));
    CHECK(decode_png(wide.data(), wide.size(), canvas, error));
    CHECK(canvas.width() == 40 && canvas.height() == 3);

    const Bytes small = encode_png(speckled(2, 9));
    CHECK(decode_png(small.data(), small.size(), canvas, error));
    CHECK(canvas.width() == 2 && canvas.height() == 9);
    CHECK(same(canvas, speckled(2, 9)));
}

static void fully_transparent_pixels_all_become_the_same() {
    Canvas picture(4, 1);
    picture.set(0, 0, Colour{200, 100, 50, 0});
    picture.set(1, 0, Colour{255, 255, 255, 0});
    picture.set(2, 0, Colour{200, 100, 50, 1});
    picture.set(3, 0, Colour{9, 8, 7, 254});

    Canvas canvas;
    std::string error;
    const Bytes file = encode_png(picture);
    CHECK(decode_png(file.data(), file.size(), canvas, error));
    CHECK(canvas.get(0, 0) == kTransparent);
    CHECK(canvas.get(1, 0) == kTransparent);
    // The slightest alpha keeps its colour.
    CHECK(canvas.get(2, 0) == (Colour{200, 100, 50, 1}));
    CHECK(canvas.get(3, 0) == (Colour{9, 8, 7, 254}));
}

static void open_and_save_changes_nothing() {
    // Every alpha there is, over changing colours.
    Canvas picture(256, 16);
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 256; ++x) {
            picture.set(x, y, Colour{static_cast<std::uint8_t>(x * 3), static_cast<std::uint8_t>(y * 16),
                                     static_cast<std::uint8_t>(255 - x), static_cast<std::uint8_t>(x)});
        }
    }
    const Bytes file = file_of({header(256, 16), pixels(plain_rows(picture)), end()});

    Canvas opened;
    std::string error;
    CHECK(decode_png(file.data(), file.size(), opened, error));
    // Only the column with no alpha at all has lost its colours.
    for (int y = 0; y < 16; ++y) {
        CHECK(opened.get(0, y) == kTransparent);
        for (int x = 1; x < 256; ++x) {
            CHECK(opened.get(x, y) == picture.get(x, y));
        }
    }

    const Bytes saved = encode_png(opened);
    Canvas reopened;
    CHECK(decode_png(saved.data(), saved.size(), reopened, error));
    CHECK(same(reopened, opened));
    CHECK(encode_png(reopened) == saved);
}

static void every_row_filter_is_undone() {
    // Two rows of two pixels. Worked out by hand from the PNG specification:
    // each row as it is stored with each of the five filters, where a pixel
    // off the left or top edge counts as zero.
    //
    //   row 0:   10  15  10 255     12  20  20 255
    //   row 1:  100  10   5 200    130  40  60 128
    //
    // In the last pixel the four channels put the last filter's three ways
    // of predicting to use: red goes by the pixel to the left, green by the
    // one above-left, blue by the one above (which ties with above-left and
    // comes first), alpha by the left again.
    const Bytes row0[5] = {
        {10, 15, 10, 255, 12, 20, 20, 255},  // none
        {10, 15, 10, 255, 2, 5, 10, 0},      // minus the pixel to the left
        {10, 15, 10, 255, 12, 20, 20, 255},  // minus the pixel above
        {10, 15, 10, 255, 7, 13, 15, 128},   // minus the mean of the two, rounded down
        {10, 15, 10, 255, 2, 5, 10, 0},      // minus the nearest of left, above and above-left
    };
    const Bytes row1[5] = {
        {100, 10, 5, 200, 130, 40, 60, 128},
        {100, 10, 5, 200, 30, 30, 55, 184},
        {90, 251, 251, 201, 118, 20, 40, 129},
        {95, 3, 0, 73, 74, 25, 48, 157},
        {90, 251, 251, 201, 30, 25, 40, 184},
    };
    Canvas expected(2, 2);
    expected.set(0, 0, Colour{10, 15, 10, 255});
    expected.set(1, 0, Colour{12, 20, 20, 255});
    expected.set(0, 1, Colour{100, 10, 5, 200});
    expected.set(1, 1, Colour{130, 40, 60, 128});

    for (int first = 0; first < 5; ++first) {
        for (int second = 0; second < 5; ++second) {
            Bytes rows = {static_cast<std::uint8_t>(first)};
            append(rows, row0[first]);
            rows.push_back(static_cast<std::uint8_t>(second));
            append(rows, row1[second]);
            CHECK(reads_as(file_of({header(2, 2), pixels(rows), end()}), expected));
        }
    }

    // There is no sixth filter.
    Bytes rows = {0};
    append(rows, row0[0]);
    rows.push_back(5);
    append(rows, row1[0]);
    CHECK(refused(file_of({header(2, 2), pixels(rows), end()}),
                  "the file is damaged: a row has a filter that does not exist"));
}

static void picture_without_alpha_reads_as_opaque() {
    // Every size from 1 x 1 to 12 x 12, where rows are 3 to 36 bytes long.
    for (int height = 1; height <= 12; ++height) {
        for (int width = 1; width <= 12; ++width) {
            const Canvas picture = speckled(width, height, 3);
            CHECK(reads_as(file_without_alpha(picture), opaque(picture)));
        }
    }
    const Canvas pictures[] = {speckled(300, 200), drawing(), speckled(Canvas::kMaxSize, 1),
                               speckled(1, Canvas::kMaxSize)};
    for (const Canvas& picture : pictures) {
        CHECK(reads_as(file_without_alpha(picture), opaque(picture)));
    }

    // Black is opaque black, not the transparent black it would be with alpha.
    Canvas black(2, 1);
    black.set(0, 0, kBlack);
    black.set(1, 0, kBlack);
    Canvas canvas;
    std::string error;
    const Bytes file = file_without_alpha(black);
    CHECK(decode_png(file.data(), file.size(), canvas, error));
    CHECK(canvas.get(0, 0) == kBlack);
    CHECK(canvas.get(0, 0) != kTransparent);

    // Saved again, it is a file with alpha that reads as the same picture.
    const Canvas picture = speckled(31, 17);
    Canvas opened;
    const Bytes without = file_without_alpha(picture);
    CHECK(decode_png(without.data(), without.size(), opened, error));
    const Bytes saved = encode_png(opened);
    CHECK(reads_as(saved, opaque(picture)));

    // A row short.
    const Bytes short_rows = plain_rows_without_alpha(speckled(31, 16));
    CHECK(refused(file_of({header(31, 17, 8, 2), pixels(short_rows), end()}),
                  "the file is damaged: its pixel data ends early"));
}

static void every_row_filter_is_undone_without_alpha() {
    // The two rows of every_row_filter_is_undone without their alpha. The
    // pixel to the left is now three bytes back, not four.
    //
    //   row 0:   10  15  10     12  20  20
    //   row 1:  100  10   5    130  40  60
    const Bytes row0[5] = {
        {10, 15, 10, 12, 20, 20},  // none
        {10, 15, 10, 2, 5, 10},    // minus the pixel to the left
        {10, 15, 10, 12, 20, 20},  // minus the pixel above
        {10, 15, 10, 7, 13, 15},   // minus the mean of the two, rounded down
        {10, 15, 10, 2, 5, 10},    // minus the nearest of left, above and above-left
    };
    const Bytes row1[5] = {
        {100, 10, 5, 130, 40, 60},
        {100, 10, 5, 30, 30, 55},
        {90, 251, 251, 118, 20, 40},
        {95, 3, 0, 74, 25, 48},
        {90, 251, 251, 30, 25, 40},
    };
    Canvas expected(2, 2);
    expected.set(0, 0, Colour{10, 15, 10, 255});
    expected.set(1, 0, Colour{12, 20, 20, 255});
    expected.set(0, 1, Colour{100, 10, 5, 255});
    expected.set(1, 1, Colour{130, 40, 60, 255});

    for (int first = 0; first < 5; ++first) {
        for (int second = 0; second < 5; ++second) {
            Bytes rows = {static_cast<std::uint8_t>(first)};
            append(rows, row0[first]);
            rows.push_back(static_cast<std::uint8_t>(second));
            append(rows, row1[second]);
            CHECK(reads_as(file_of({header(2, 2, 8, 2), pixels(rows), end()}), expected));
        }
    }
}

static void colour_marked_as_transparent_is_refused() {
    // A picture without alpha may name one colour to be seen through, in a
    // tRNS chunk before the pixels: six bytes, two for each channel.
    const Canvas picture = speckled(6, 4);
    const Bytes data = pixels(plain_rows_without_alpha(picture));
    const Bytes marked_colour = chunk("tRNS", {0, 10, 0, 20, 0, 30});
    const char reason[] = "the picture is 8-bit RGB with one colour marked as transparent, which cannot be opened yet";
    CHECK(refused(file_of({header(6, 4, 8, 2), marked_colour, data, end()}), reason));
    CHECK(refused(file_of({header(6, 4, 8, 2), data, marked_colour, end()}), reason));
    CHECK(reads_as(file_of({header(6, 4, 8, 2), data, end()}), opaque(picture)));

    // With alpha the chunk has no meaning, and is skipped like any other.
    CHECK(reads_as(file_of({header(6, 4), marked_colour, pixels(plain_rows(picture)), end()}), picture));
}

static void palette_picture_reads_as_its_colours() {
    // Worked out by hand: a row of each depth, with the first pixel in the
    // top bits of the first byte.
    const std::vector<Colour> colours = opaque_colours(16);
    const auto row_reads_as = [&](int depth, int width, const Bytes& bytes, const std::vector<int>& numbers) {
        Bytes rows = {0};
        append(rows, bytes);
        // As many colours as the depth can number, of the sixteen.
        const std::vector<Colour> used(colours.begin(), colours.begin() + (depth == 8 ? 16 : 1 << depth));
        const Bytes file = file_of({header(static_cast<std::uint32_t>(width), 1, depth, 3), palette_chunk(used),
                                    pixels(rows), end()});
        return reads_as(file, coloured(numbers, width, colours));
    };
    CHECK(row_reads_as(1, 8, {0xB2}, {1, 0, 1, 1, 0, 0, 1, 0}));
    CHECK(row_reads_as(1, 11, {0xB2, 0x60}, {1, 0, 1, 1, 0, 0, 1, 0, 0, 1, 1}));
    CHECK(row_reads_as(2, 4, {0xE4}, {3, 2, 1, 0}));
    CHECK(row_reads_as(2, 5, {0x1B, 0x80}, {0, 1, 2, 3, 2}));
    CHECK(row_reads_as(4, 2, {0xA5}, {10, 5}));
    CHECK(row_reads_as(4, 3, {0x0F, 0x70}, {0, 15, 7}));
    CHECK(row_reads_as(8, 3, {0, 15, 9}, {0, 15, 9}));
    // The bits after the last pixel of a row are not looked at.
    CHECK(row_reads_as(1, 3, {0xBF}, {1, 0, 1}));
    CHECK(row_reads_as(2, 1, {0x7F}, {1}));
    CHECK(row_reads_as(4, 1, {0x3F}, {3}));

    // Every depth, at every width from 1 to 20 and three heights: rows that
    // end in the middle of a byte and rows that fill their last one.
    for (const int depth : {1, 2, 4, 8}) {
        const int count = 1 << depth;
        const std::vector<Colour> all = opaque_colours(count);
        for (int width = 1; width <= 20; ++width) {
            for (const int height : {1, 2, 5}) {
                const std::uint32_t wide = static_cast<std::uint32_t>(width);
                const std::uint32_t high = static_cast<std::uint32_t>(height);
                const std::vector<int> numbers = some_numbers(width, height, count, wide * 7 + high);
                for (const int padding : {0, 1}) {
                    const Bytes rows = packed_rows(numbers, width, depth, padding);
                    CHECK(reads_as(file_of({header(wide, high, depth, 3), palette_chunk(all), pixels(rows), end()}),
                                   coloured(numbers, width, all)));
                }
            }
        }
    }

    // All 256 colours, each used; one colour; and the longest sides.
    const std::vector<Colour> full = opaque_colours(256);
    std::vector<int> each;
    for (int i = 0; i < 256; ++i) {
        each.push_back(255 - i);
    }
    CHECK(reads_as(file_of({header(16, 16, 8, 3), palette_chunk(full), pixels(packed_rows(each, 16, 8)), end()}),
                   coloured(each, 16, full)));
    const std::vector<Colour> one = {Colour{9, 99, 199, 255}};
    for (const int depth : {1, 2, 4, 8}) {
        const std::vector<int> zeros(35, 0);
        CHECK(reads_as(file_of({header(7, 5, depth, 3), palette_chunk(one), pixels(packed_rows(zeros, 7, depth)), end()}),
                       coloured(zeros, 7, one)));
    }
    const std::uint32_t longest = static_cast<std::uint32_t>(Canvas::kMaxSize);
    for (const int depth : {1, 4, 8}) {
        const std::vector<Colour> all = opaque_colours(1 << depth);
        const std::vector<int> numbers = some_numbers(Canvas::kMaxSize, 1, 1 << depth);
        CHECK(reads_as(file_of({header(longest, 1, depth, 3), palette_chunk(all),
                                pixels(packed_rows(numbers, Canvas::kMaxSize, depth)), end()}),
                       coloured(numbers, Canvas::kMaxSize, all)));
        CHECK(reads_as(file_of({header(1, longest, depth, 3), palette_chunk(all),
                                pixels(packed_rows(numbers, 1, depth)), end()}),
                       coloured(numbers, 1, all)));
    }

    // A palette may have fewer colours than the depth can number, as long as
    // no pixel asks for one that is missing. More than it can number is
    // against the format, but the pixels cannot ask for those: it is read.
    const std::vector<Colour> three = opaque_colours(3);
    const std::vector<int> low = {0, 1, 2, 2, 1, 0};
    CHECK(reads_as(file_of({header(3, 2, 8, 3), palette_chunk(three), pixels(packed_rows(low, 3, 8)), end()}),
                   coloured(low, 3, three)));
    CHECK(reads_as(file_of({header(3, 2, 2, 3), palette_chunk(three), pixels(packed_rows(low, 3, 2)), end()}),
                   coloured(low, 3, three)));
    const std::vector<int> bits = {0, 1, 1, 1, 0, 0};
    CHECK(reads_as(file_of({header(3, 2, 1, 3), palette_chunk(colours), pixels(packed_rows(bits, 3, 1)), end()}),
                   coloured(bits, 3, colours)));

    // Other chunks may stand between the palette and the pixels, and before it.
    const Bytes text = chunk("tEXt", {'a', 0, 'b'});
    const Bytes background = chunk("bKGD", {1});
    const Bytes data = pixels(packed_rows(low, 3, 8));
    CHECK(reads_as(file_of({header(3, 2, 8, 3), text, palette_chunk(three), background, text, data, text, end()}),
                   coloured(low, 3, three)));

    // Saved again, it is a file with alpha that reads as the same picture.
    const std::vector<int> numbers = some_numbers(31, 17, 16);
    Canvas opened;
    std::string error;
    const Bytes file = file_of({header(31, 17, 4, 3), palette_chunk(colours), pixels(packed_rows(numbers, 31, 4)), end()});
    CHECK(decode_png(file.data(), file.size(), opened, error));
    CHECK(reads_as(encode_png(opened), coloured(numbers, 31, colours)));
}

// Two rows of two bytes, as they are stored with each of the five filters
// when the filters take the byte before as "the pixel to the left": so it is
// when a pixel is a byte, and when it is less, though a byte then holds
// several pixels. Worked out by hand from the PNG specification.
//
//   row 0:  0x12 0x34
//   row 1:  0x56 0x13
static const Bytes kTwoBytesRow0[5] = {
    {0x12, 0x34},  // none
    {0x12, 0x22},  // minus the byte to the left
    {0x12, 0x34},  // minus the byte above
    {0x12, 0x2B},  // minus the mean of the two, rounded down
    {0x12, 0x22},  // minus the nearest of left, above and above-left
};
static const Bytes kTwoBytesRow1[5] = {
    {0x56, 0x13},
    {0x56, 0xBD},
    {0x44, 0xDF},
    {0x4D, 0xCE},
    {0x44, 0xBD},
};

static void every_row_filter_is_undone_in_a_palette_picture() {
    // At four bits the two bytes of a row are four pixels: 1 2 3 4 over 5 6 1 3.
    const Bytes* row0 = kTwoBytesRow0;
    const Bytes* row1 = kTwoBytesRow1;
    const std::vector<Colour> colours = opaque_colours(16);
    const Canvas expected = coloured({1, 2, 3, 4, 5, 6, 1, 3}, 4, colours);
    for (int first = 0; first < 5; ++first) {
        for (int second = 0; second < 5; ++second) {
            Bytes rows = {static_cast<std::uint8_t>(first)};
            append(rows, row0[first]);
            rows.push_back(static_cast<std::uint8_t>(second));
            append(rows, row1[second]);
            CHECK(reads_as(file_of({header(4, 2, 4, 3), palette_chunk(colours), pixels(rows), end()}), expected));
        }
    }

    // The same at eight bits, where a byte is a pixel: 0x12 0x34 over 0x56 0x13.
    const std::vector<Colour> full = opaque_colours(256);
    const Canvas expected_bytes = coloured({0x12, 0x34, 0x56, 0x13}, 2, full);
    for (int first = 0; first < 5; ++first) {
        for (int second = 0; second < 5; ++second) {
            Bytes rows = {static_cast<std::uint8_t>(first)};
            append(rows, row0[first]);
            rows.push_back(static_cast<std::uint8_t>(second));
            append(rows, row1[second]);
            CHECK(reads_as(file_of({header(2, 2, 8, 3), palette_chunk(full), pixels(rows), end()}), expected_bytes));
        }
    }

    Bytes rows = {0, 0x12, 0x34, 5, 0x56, 0x13};
    CHECK(refused(file_of({header(4, 2, 4, 3), palette_chunk(colours), pixels(rows), end()}),
                  "the file is damaged: a row has a filter that does not exist"));
}

static void palette_takes_its_alphas_from_the_file() {
    // Four colours, of which the file gives alphas for the first three: one
    // fully transparent, one barely there, one nearly opaque.
    const std::vector<Colour> colours = {Colour{200, 100, 50, 0}, Colour{200, 100, 50, 1}, Colour{9, 8, 7, 254},
                                         Colour{60, 70, 80, 255}};
    const std::vector<Colour> given(colours.begin(), colours.begin() + 3);
    const std::vector<int> numbers = {0, 1, 2, 3, 3, 2, 1, 0};
    const Bytes data = pixels(packed_rows(numbers, 4, 2));

    Canvas canvas;
    std::string error;
    const Bytes file = file_of({header(4, 2, 2, 3), palette_chunk(colours), alphas_chunk(given), data, end()});
    CHECK(decode_png(file.data(), file.size(), canvas, error));
    // No alpha at all becomes the one transparent value, its colour dropped.
    CHECK(canvas.get(0, 0) == kTransparent);
    CHECK(canvas.get(3, 1) == kTransparent);
    CHECK(canvas.get(1, 0) == (Colour{200, 100, 50, 1}));
    CHECK(canvas.get(2, 0) == (Colour{9, 8, 7, 254}));
    // A colour past the end of the alphas is opaque.
    CHECK(canvas.get(3, 0) == (Colour{60, 70, 80, 255}));
    CHECK(canvas.get(0, 1) == (Colour{60, 70, 80, 255}));

    // Without the chunk every colour is opaque.
    std::vector<Colour> solid = colours;
    for (Colour& colour : solid) {
        colour.a = 255;
    }
    CHECK(reads_as(file_of({header(4, 2, 2, 3), palette_chunk(colours), data, end()}), coloured(numbers, 4, solid)));
    // So it is with a chunk that gives no alphas.
    CHECK(reads_as(file_of({header(4, 2, 2, 3), palette_chunk(colours), chunk("tRNS", {}), data, end()}),
                   coloured(numbers, 4, solid)));

    // An alpha for every one of 256 colours, every alpha there is.
    std::vector<Colour> full = some_colours(256);
    std::vector<int> each;
    for (int i = 0; i < 256; ++i) {
        full[static_cast<std::size_t>(i)].a = static_cast<std::uint8_t>(255 - i);
        each.push_back(i);
    }
    Canvas expected = coloured(each, 32, full);
    expected.set(31, 7, kTransparent);
    const Bytes all = file_of({header(32, 8, 8, 3), palette_chunk(full), alphas_chunk(full),
                               pixels(packed_rows(each, 32, 8)), end()});
    CHECK(reads_as(all, expected));

    // Open and save changes nothing.
    Canvas opened;
    CHECK(decode_png(all.data(), all.size(), opened, error));
    CHECK(reads_as(encode_png(opened), expected));
}

static void palette_that_is_wrong_is_refused() {
    const std::vector<Colour> colours = opaque_colours(4);
    const std::vector<int> numbers = {0, 1, 2, 3, 3, 2, 1, 0};
    const Bytes head = header(4, 2, 2, 3);
    const Bytes palette = palette_chunk(colours);
    const Bytes alphas = chunk("tRNS", {0, 128});
    const Bytes data = pixels(packed_rows(numbers, 4, 2));
    CHECK(reads_as(file_of({head, palette, data, end()}), coloured(numbers, 4, colours)));

    // No palette, or none before the pixels.
    const char missing[] = "the file is damaged: it has no palette";
    CHECK(refused(file_of({head, data, end()}), missing));
    CHECK(refused(file_of({head, data, palette, end()}), missing));

    const char twice[] = "the file is damaged: it has two palettes";
    CHECK(refused(file_of({head, palette, palette, data, end()}), twice));
    CHECK(refused(file_of({head, palette, data, palette, end()}), twice));

    // No colours, a colour of fewer than three bytes, and 257 colours.
    const char invalid[] = "the file is damaged: its palette is not valid";
    CHECK(refused(file_of({head, chunk("PLTE", {}), data, end()}), invalid));
    CHECK(refused(file_of({head, chunk("PLTE", {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13}), data, end()}), invalid));
    CHECK(refused(file_of({head, chunk("PLTE", {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14}), data, end()}), invalid));
    CHECK(refused(file_of({head, chunk("PLTE", Bytes(257 * 3, 7)), data, end()}), invalid));
    CHECK(reads_as(file_of({header(4, 2, 8, 3), chunk("PLTE", Bytes(256 * 3, 7)), pixels(packed_rows(numbers, 4, 8)),
                            end()}),
                   coloured(numbers, 4, std::vector<Colour>(4, Colour{7, 7, 7, 255}))));

    // Alphas before the palette, for more colours than it has, given twice,
    // or after the pixels.
    const char bad_alphas[] = "the file is damaged: the transparency of its palette is not valid";
    CHECK(refused(file_of({head, alphas, palette, data, end()}), bad_alphas));
    CHECK(refused(file_of({head, chunk("tRNS", {}), palette, data, end()}), bad_alphas));
    CHECK(refused(file_of({head, palette, chunk("tRNS", {1, 2, 3, 4, 5}), data, end()}), bad_alphas));
    CHECK(refused(file_of({head, palette, alphas, alphas, data, end()}), bad_alphas));
    CHECK(refused(file_of({head, palette, data, alphas, end()}), bad_alphas));
    CHECK(reads_as(file_of({head, palette, chunk("tRNS", {255, 255, 255, 255}), data, end()}),
                   coloured(numbers, 4, colours)));

    // A pixel with the number of a colour the palette does not have, at
    // each depth: the first number too high, in the last pixel.
    const char no_such_colour[] = "the file is damaged: a pixel has a colour that is not in its palette";
    for (const int depth : {1, 2, 4, 8}) {
        const int limit = depth == 1 ? 1 : 3;
        const std::vector<Colour> few = opaque_colours(limit);
        std::vector<int> used = some_numbers(5, 3, limit);
        const Bytes fits = file_of({header(5, 3, depth, 3), palette_chunk(few), pixels(packed_rows(used, 5, depth)), end()});
        CHECK(reads_as(fits, coloured(used, 5, few)));
        used.back() = limit;
        CHECK(refused(file_of({header(5, 3, depth, 3), palette_chunk(few), pixels(packed_rows(used, 5, depth)), end()}),
                      no_such_colour));
    }
    std::vector<int> high = numbers;
    high[2] = 255;
    CHECK(refused(file_of({header(4, 2, 8, 3), palette, pixels(packed_rows(high, 4, 8)), end()}), no_such_colour));

    // Too little pixel data: nine pixels of one bit need two bytes a row,
    // and here is one; then a row short.
    const std::vector<Colour> two = opaque_colours(2);
    const Bytes one_byte_rows = {0, 0xAA, 0, 0x55};
    CHECK(reads_as(file_of({header(8, 2, 1, 3), palette_chunk(two), pixels(one_byte_rows), end()}),
                   coloured({1, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0, 1}, 8, two)));
    CHECK(refused(file_of({header(9, 2, 1, 3), palette_chunk(two), pixels(one_byte_rows), end()}),
                  "the file is damaged: its pixel data ends early"));
    CHECK(refused(file_of({header(8, 3, 1, 3), palette_chunk(two), pixels(one_byte_rows), end()}),
                  "the file is damaged: its pixel data ends early"));
}

static void greyscale_picture_reads_as_shades() {
    // Worked out by hand: a row of each depth, with the first pixel in the
    // top bits of the first byte, and what each number is as a shade.
    const auto row_reads_as = [&](int depth, const Bytes& bytes, const std::vector<int>& shades) {
        Bytes rows = {0};
        append(rows, bytes);
        const int width = static_cast<int>(shades.size());
        Canvas expected(width, 1);
        for (int x = 0; x < width; ++x) {
            const std::uint8_t shade = static_cast<std::uint8_t>(shades[static_cast<std::size_t>(x)]);
            expected.set(x, 0, Colour{shade, shade, shade, 255});
        }
        return reads_as(file_of({header(static_cast<std::uint32_t>(width), 1, depth, 0), pixels(rows), end()}), expected);
    };
    CHECK(row_reads_as(1, {0xB2}, {255, 0, 255, 255, 0, 0, 255, 0}));
    CHECK(row_reads_as(1, {0xB2, 0x60}, {255, 0, 255, 255, 0, 0, 255, 0, 0, 255, 255}));
    CHECK(row_reads_as(2, {0xE4}, {255, 170, 85, 0}));
    CHECK(row_reads_as(2, {0x1B, 0x80}, {0, 85, 170, 255, 170}));
    CHECK(row_reads_as(4, {0xA5}, {170, 85}));
    CHECK(row_reads_as(4, {0x0F, 0x71}, {0, 255, 119, 17}));
    CHECK(row_reads_as(4, {0x0F, 0x70}, {0, 255, 119}));
    CHECK(row_reads_as(8, {0, 15, 200, 255}, {0, 15, 200, 255}));
    // The bits after the last pixel of a row are not looked at.
    CHECK(row_reads_as(1, {0xBF}, {255, 0, 255}));
    CHECK(row_reads_as(2, {0x7F}, {85}));
    CHECK(row_reads_as(4, {0x3F}, {51}));

    // Every depth, at every width from 1 to 20 and three heights: rows that
    // end in the middle of a byte and rows that fill their last one.
    for (const int depth : {1, 2, 4, 8}) {
        for (int width = 1; width <= 20; ++width) {
            for (const int height : {1, 2, 5}) {
                const std::uint32_t wide = static_cast<std::uint32_t>(width);
                const std::uint32_t high = static_cast<std::uint32_t>(height);
                const std::vector<int> numbers = some_numbers(width, height, 1 << depth, wide * 5 + high);
                for (const int padding : {0, 1}) {
                    const Bytes rows = packed_rows(numbers, width, depth, padding);
                    CHECK(reads_as(file_of({header(wide, high, depth, 0), pixels(rows), end()}),
                                   shaded(numbers, width, depth)));
                }
            }
        }
    }

    // Every shade there is at eight bits, and the longest sides.
    std::vector<int> each;
    for (int i = 0; i < 256; ++i) {
        each.push_back(255 - i);
    }
    CHECK(reads_as(file_of({header(16, 16, 8, 0), pixels(packed_rows(each, 16, 8)), end()}), shaded(each, 16, 8)));
    const std::uint32_t longest = static_cast<std::uint32_t>(Canvas::kMaxSize);
    for (const int depth : {1, 4, 8}) {
        const std::vector<int> numbers = some_numbers(Canvas::kMaxSize, 1, 1 << depth);
        CHECK(reads_as(file_of({header(longest, 1, depth, 0), pixels(packed_rows(numbers, Canvas::kMaxSize, depth)), end()}),
                       shaded(numbers, Canvas::kMaxSize, depth)));
        CHECK(reads_as(file_of({header(1, longest, depth, 0), pixels(packed_rows(numbers, 1, depth)), end()}),
                       shaded(numbers, 1, depth)));
    }

    // Black is opaque black, not the transparent black it would be with alpha.
    Canvas canvas;
    std::string error;
    const Bytes black = file_of({header(2, 1, 8, 0), pixels({0, 0, 0}), end()});
    CHECK(decode_png(black.data(), black.size(), canvas, error));
    CHECK(canvas.get(0, 0) == kBlack);
    CHECK(canvas.get(1, 0) != kTransparent);

    // A palette has no place in a greyscale file. One that is there is not used.
    const std::vector<int> numbers = some_numbers(31, 17, 16);
    const Bytes data = pixels(packed_rows(numbers, 31, 4));
    CHECK(reads_as(file_of({header(31, 17, 4, 0), palette_chunk(some_colours(16)), data, end()}), shaded(numbers, 31, 4)));

    // Saved again, it is a file with alpha that reads as the same picture.
    Canvas opened;
    const Bytes file = file_of({header(31, 17, 4, 0), data, end()});
    CHECK(decode_png(file.data(), file.size(), opened, error));
    CHECK(reads_as(encode_png(opened), shaded(numbers, 31, 4)));

    // Too little pixel data: nine pixels of one bit need two bytes a row,
    // and here is one; then a row short.
    const Bytes one_byte_rows = {0, 0xAA, 0, 0x55};
    CHECK(reads_as(file_of({header(8, 2, 1, 0), pixels(one_byte_rows), end()}),
                   shaded({1, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0, 1}, 8, 1)));
    CHECK(refused(file_of({header(9, 2, 1, 0), pixels(one_byte_rows), end()}),
                  "the file is damaged: its pixel data ends early"));
    CHECK(refused(file_of({header(8, 3, 1, 0), pixels(one_byte_rows), end()}),
                  "the file is damaged: its pixel data ends early"));
}

static void greyscale_picture_with_alpha_reads_as_shades() {
    // Every size from 1 x 1 to 12 x 12, where rows are 2 to 24 bytes long.
    for (int height = 1; height <= 12; ++height) {
        for (int width = 1; width <= 12; ++width) {
            const Canvas picture = speckled_grey(width, height, 3);
            const Bytes file = file_of({header(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), 8, 4),
                                        pixels(plain_rows_of_shades_with_alpha(picture)), end()});
            CHECK(reads_as(file, picture));
        }
    }
    const std::uint32_t longest = static_cast<std::uint32_t>(Canvas::kMaxSize);
    const Canvas wide = speckled_grey(Canvas::kMaxSize, 1);
    CHECK(reads_as(file_of({header(longest, 1, 8, 4), pixels(plain_rows_of_shades_with_alpha(wide)), end()}), wide));
    const Canvas tall = speckled_grey(1, Canvas::kMaxSize);
    CHECK(reads_as(file_of({header(1, longest, 8, 4), pixels(plain_rows_of_shades_with_alpha(tall)), end()}), tall));

    // A row by hand, each pixel a shade and then its alpha. No alpha at all
    // becomes the one transparent value, whatever the shade; the slightest
    // alpha keeps its shade.
    Canvas canvas;
    std::string error;
    const Bytes file = file_of({header(5, 1, 8, 4), pixels({0, 200, 0, 255, 0, 200, 1, 9, 254, 0, 255}), end()});
    CHECK(decode_png(file.data(), file.size(), canvas, error));
    CHECK(canvas.get(0, 0) == kTransparent);
    CHECK(canvas.get(1, 0) == kTransparent);
    CHECK(canvas.get(2, 0) == (Colour{200, 200, 200, 1}));
    CHECK(canvas.get(3, 0) == (Colour{9, 9, 9, 254}));
    CHECK(canvas.get(4, 0) == kBlack);

    // Every alpha there is, over changing shades; then open and save
    // changes nothing.
    Canvas picture(256, 4);
    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 256; ++x) {
            const std::uint8_t shade = static_cast<std::uint8_t>(x * 7 + y * 50);
            picture.set(x, y, Colour{shade, shade, shade, static_cast<std::uint8_t>(x)});
        }
    }
    const Bytes all = file_of({header(256, 4, 8, 4), pixels(plain_rows_of_shades_with_alpha(picture)), end()});
    Canvas expected = picture;
    for (int y = 0; y < 4; ++y) {
        expected.set(0, y, kTransparent);
    }
    CHECK(reads_as(all, expected));
    Canvas opened;
    CHECK(decode_png(all.data(), all.size(), opened, error));
    CHECK(reads_as(encode_png(opened), expected));

    // A row short, and a byte short.
    const Bytes rows = plain_rows_of_shades_with_alpha(speckled_grey(6, 4));
    CHECK(refused(file_of({header(6, 5, 8, 4), pixels(rows), end()}), "the file is damaged: its pixel data ends early"));
    const Bytes less(rows.begin(), rows.end() - 1);
    CHECK(refused(file_of({header(6, 4, 8, 4), pixels(less), end()}), "the file is damaged: its pixel data ends early"));
}

static void every_row_filter_is_undone_in_a_greyscale_picture() {
    // The two rows of two bytes at eight bits, where a byte is a pixel, and
    // at four, where it is two.
    const Canvas expected_bytes = shaded({0x12, 0x34, 0x56, 0x13}, 2, 8);
    const Canvas expected_halves = shaded({1, 2, 3, 4, 5, 6, 1, 3}, 4, 4);
    for (int first = 0; first < 5; ++first) {
        for (int second = 0; second < 5; ++second) {
            Bytes rows = {static_cast<std::uint8_t>(first)};
            append(rows, kTwoBytesRow0[first]);
            rows.push_back(static_cast<std::uint8_t>(second));
            append(rows, kTwoBytesRow1[second]);
            CHECK(reads_as(file_of({header(2, 2, 8, 0), pixels(rows), end()}), expected_bytes));
            CHECK(reads_as(file_of({header(4, 2, 4, 0), pixels(rows), end()}), expected_halves));
        }
    }

    // With alpha a pixel is two bytes, and the pixel to the left two bytes
    // back. Two rows of two pixels, worked out by hand:
    //
    //   row 0:   10 129     12 130
    //   row 1:  100 128    130  60
    //
    // In the last pixel the last filter goes by the pixel to the left for
    // the shade and by the one above-left for the alpha; in the one before
    // it, by the pixel above for both.
    const Bytes row0[5] = {
        {10, 129, 12, 130},  // none
        {10, 129, 2, 1},     // minus the pixel to the left
        {10, 129, 12, 130},  // minus the pixel above
        {10, 129, 7, 66},    // minus the mean of the two, rounded down
        {10, 129, 2, 1},     // minus the nearest of left, above and above-left
    };
    const Bytes row1[5] = {
        {100, 128, 130, 60},
        {100, 128, 30, 188},
        {90, 255, 118, 186},
        {95, 64, 74, 187},
        {90, 255, 30, 187},
    };
    Canvas expected(2, 2);
    expected.set(0, 0, Colour{10, 10, 10, 129});
    expected.set(1, 0, Colour{12, 12, 12, 130});
    expected.set(0, 1, Colour{100, 100, 100, 128});
    expected.set(1, 1, Colour{130, 130, 130, 60});
    for (int first = 0; first < 5; ++first) {
        for (int second = 0; second < 5; ++second) {
            Bytes rows = {static_cast<std::uint8_t>(first)};
            append(rows, row0[first]);
            rows.push_back(static_cast<std::uint8_t>(second));
            append(rows, row1[second]);
            CHECK(reads_as(file_of({header(2, 2, 8, 4), pixels(rows), end()}), expected));
        }
    }
}

static void shade_marked_as_transparent_is_refused() {
    // A greyscale picture without alpha may name one shade to be seen
    // through, in a tRNS chunk before the pixels: two bytes.
    const std::vector<int> numbers = some_numbers(6, 4, 2);
    const Bytes marked_shade = chunk("tRNS", {0, 1});
    for (const int depth : {1, 2, 4, 8}) {
        const Bytes data = pixels(packed_rows(numbers, 6, depth));
        const Bytes head = header(6, 4, depth, 0);
        const std::string reason = "the picture is " + std::to_string(depth) +
                                   "-bit greyscale with one colour marked as transparent, which cannot be opened yet";
        CHECK(refused(file_of({head, marked_shade, data, end()}), reason));
        CHECK(refused(file_of({head, data, marked_shade, end()}), reason));
        CHECK(reads_as(file_of({head, data, end()}), shaded(numbers, 6, depth)));
    }

    // With alpha the chunk has no meaning, and is skipped like any other.
    const Canvas picture = speckled_grey(6, 4);
    CHECK(reads_as(file_of({header(6, 4, 8, 4), marked_shade, pixels(plain_rows_of_shades_with_alpha(picture)), end()}),
                   picture));
}

static void pixel_data_can_be_spread_over_chunks() {
    const Canvas picture = speckled(20, 10);
    const Bytes rows = plain_rows(picture);
    const Bytes stream = zlib_compress(rows.data(), rows.size());

    // In two chunks, cut at every place there is; the ends give an empty chunk.
    for (std::size_t cut = 0; cut <= stream.size(); ++cut) {
        const Bytes first(stream.begin(), stream.begin() + static_cast<std::ptrdiff_t>(cut));
        const Bytes second(stream.begin() + static_cast<std::ptrdiff_t>(cut), stream.end());
        CHECK(reads_as(file_of({header(20, 10), chunk("IDAT", first), chunk("IDAT", second), end()}), picture));
    }

    // A chunk for every byte.
    Bytes file = file_of({header(20, 10)});
    for (const std::uint8_t byte : stream) {
        append(file, chunk("IDAT", {byte}));
    }
    append(file, end());
    CHECK(reads_as(file, picture));
}

static void chunks_that_are_not_needed_are_skipped() {
    const Canvas picture = speckled(6, 4);
    const Bytes data = pixels(plain_rows(picture));
    const Bytes gamma = chunk("gAMA", u32(45455));
    const Bytes text = chunk("tEXt", {'T', 'i', 't', 'l', 'e', 0, 'h', 'i'});
    const Bytes time = chunk("tIME", {7, 234, 12, 7, 16, 0, 0});
    const Bytes private_chunk = chunk("prIv", Bytes(300, 0xAB));

    CHECK(reads_as(file_of({header(6, 4), gamma, text, data, end()}), picture));
    CHECK(reads_as(file_of({header(6, 4), data, time, text, end()}), picture));
    CHECK(reads_as(file_of({header(6, 4), private_chunk, gamma, data, private_chunk, end()}), picture));

    // A palette may come with an RGBA picture, as a suggestion for screens
    // of few colours. It is a chunk readers must know, but the pixels do not use it.
    CHECK(reads_as(file_of({header(6, 4), chunk("PLTE", {0, 0, 0, 255, 255, 255}), data, end()}), picture));
    CHECK(reads_as(file_of({header(6, 4, 8, 2), chunk("PLTE", {0, 0, 0, 255, 255, 255}),
                            pixels(plain_rows_without_alpha(picture)), end()}),
                   opaque(picture)));

    // Whatever follows the end of the picture is not looked at.
    Bytes with_tail = file_of({header(6, 4), data, end()});
    append(with_tail, {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13});
    CHECK(reads_as(with_tail, picture));

    // Nor is anything that follows the last row inside the pixel data.
    Bytes long_rows = plain_rows(picture);
    append(long_rows, {0, 1, 2, 3, 4, 5});
    CHECK(reads_as(file_of({header(6, 4), pixels(long_rows), end()}), picture));
}

static void animated_file_shows_its_still_picture() {
    // An animated PNG keeps its frames in chunks an ordinary reader skips:
    // acTL (frame count), fcTL (where a frame goes) and fdAT (a frame's pixels).
    const Canvas still = speckled(6, 4);
    const Canvas other = speckled(6, 4, 99);
    Bytes frame_control(26, 0);
    frame_control[7] = 6;   // width
    frame_control[11] = 4;  // height
    Bytes frame = u32(2);   // the frame's place in the sequence, then pixels as in IDAT
    const Bytes other_rows = plain_rows(other);
    append(frame, zlib_compress(other_rows.data(), other_rows.size()));

    const Bytes file = file_of({header(6, 4), chunk("acTL", {0, 0, 0, 2, 0, 0, 0, 0}), chunk("fcTL", frame_control),
                                pixels(plain_rows(still)), chunk("fcTL", frame_control), chunk("fdAT", frame), end()});
    CHECK(reads_as(file, still));
}

// ---- refusing ----

static void what_is_not_a_png_file_is_refused() {
    CHECK(refused({}, kNotPng));
    CHECK(refused({0x89, 0x50, 0x4E, 0x47}, kNotPng));
    CHECK(refused({'h', 'e', 'l', 'l', 'o', ' ', 'w', 'o', 'r', 'l', 'd', '\n'}, kNotPng));
    // The start of a JPEG file and of a GIF file.
    CHECK(refused({0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00, 0x01}, kNotPng));
    CHECK(refused({'G', 'I', 'F', '8', '9', 'a', 1, 0, 1, 0, 0, 0, 0}, kNotPng));

    Canvas canvas = marked();
    std::string error;
    CHECK(!decode_png(nullptr, 0, canvas, error));
    CHECK(error == kNotPng);
}

static void cut_off_file_is_refused() {
    // Every length short of the whole file.
    const Bytes text = chunk("tEXt", {'a', 0, 'b'});
    const std::vector<Colour> colours = some_colours(4);
    const Bytes files[] = {encode_png(speckled(3, 2)),
                           file_of({header(3, 2), text, pixels(plain_rows(speckled(3, 2))), end()}),
                           file_of({header(3, 2, 2, 3), palette_chunk(colours), alphas_chunk(colours),
                                    pixels(packed_rows({0, 1, 2, 3, 2, 1}, 3, 2)), end()}),
                           file_of({header(3, 2, 2, 0), pixels(packed_rows({0, 1, 2, 3, 2, 1}, 3, 2)), end()}),
                           file_of({header(3, 2, 8, 4), pixels(plain_rows_of_shades_with_alpha(speckled_grey(3, 2))),
                                    end()})};
    for (const Bytes& file : files) {
        for (std::size_t size = 0; size < file.size(); ++size) {
            const Bytes start(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(size));
            CHECK(refused(start, size < 8 ? kNotPng : kCutOff));
        }
    }
}

static void file_with_any_bit_changed_is_refused() {
    // Every byte of a file is covered by the signature or by a chunk's CRC,
    // and a changed length moves where the CRC is looked for.
    const std::vector<Colour> colours = some_colours(4);
    const Bytes files[] = {encode_png(speckled(3, 2)),
                           file_of({header(3, 2, 2, 3), palette_chunk(colours), alphas_chunk(colours),
                                    pixels(packed_rows({0, 1, 2, 3, 2, 1}, 3, 2)), end()}),
                           file_of({header(3, 2, 2, 0), pixels(packed_rows({0, 1, 2, 3, 2, 1}, 3, 2)), end()}),
                           file_of({header(3, 2, 8, 4), pixels(plain_rows_of_shades_with_alpha(speckled_grey(3, 2))),
                                    end()})};
    for (const Bytes& file : files) {
        for (std::size_t at = 0; at < file.size(); ++at) {
            for (int bit = 0; bit < 8; ++bit) {
                Bytes damaged = file;
                damaged[at] = static_cast<std::uint8_t>(damaged[at] ^ 1 << bit);
                Canvas canvas = marked();
                std::string error;
                CHECK(!decode_png(damaged.data(), damaged.size(), canvas, error));
                CHECK(!error.empty());
                CHECK(same(canvas, marked()));
            }
        }
    }

    // One wrong CRC, in each chunk in turn.
    const Bytes parts[] = {header(3, 2), chunk("tEXt", {'a', 0, 'b'}), pixels(plain_rows(speckled(3, 2))), end()};
    for (std::size_t wrong = 0; wrong < 4; ++wrong) {
        Bytes built = file_of({});
        for (std::size_t i = 0; i < 4; ++i) {
            Bytes part = parts[i];
            if (i == wrong) {
                part.back() = static_cast<std::uint8_t>(part.back() + 1);
            }
            append(built, part);
        }
        CHECK(refused(built, kBadChecksum));
    }
}

static void other_kinds_of_png_are_refused_by_name() {
    const Bytes data = pixels(plain_rows(Canvas(2, 2)));
    struct Kind {
        int depth;
        int colour_type;
        int interlace;
        const char* name;
    };
    const Kind kinds[] = {
        {16, 0, 0, "16-bit greyscale"},
        {16, 2, 0, "16-bit RGB"},
        {16, 4, 0, "16-bit greyscale with alpha"},
        {16, 6, 0, "16-bit RGBA"},
        {1, 0, 1, "1-bit greyscale, interlaced"},
        {2, 0, 1, "2-bit greyscale, interlaced"},
        {8, 0, 1, "8-bit greyscale, interlaced"},
        {8, 4, 1, "8-bit greyscale with alpha, interlaced"},
        {16, 0, 1, "16-bit greyscale, interlaced"},
        {8, 6, 1, "8-bit RGBA, interlaced"},
        {8, 2, 1, "8-bit RGB, interlaced"},
        {1, 3, 1, "1-bit palette, interlaced"},
        {4, 3, 1, "4-bit palette, interlaced"},
        {8, 3, 1, "8-bit palette, interlaced"},
        {16, 2, 1, "16-bit RGB, interlaced"},
    };
    for (const Kind& kind : kinds) {
        const Bytes file = file_of({header(2, 2, kind.depth, kind.colour_type, kind.interlace), data, end()});
        CHECK(refused(file, std::string("the picture is ") + kind.name + kOtherKind));
    }
}

static void header_that_makes_no_sense_is_refused() {
    const Bytes data = pixels(plain_rows(Canvas(2, 2)));
    // Depths and colour types that do not exist, or do not go together.
    const int pairs[][2] = {{0, 6}, {3, 0}, {32, 6}, {8, 1}, {8, 5}, {8, 7}, {4, 2}, {16, 3}, {4, 4}, {4, 6}, {1, 6}};
    for (const auto& pair : pairs) {
        CHECK(refused(file_of({header(2, 2, pair[0], pair[1]), data, end()}), kBadHeader));
    }
    // No size, or more than the format allows.
    CHECK(refused(file_of({header(0, 2), data, end()}), kBadHeader));
    CHECK(refused(file_of({header(2, 0), data, end()}), kBadHeader));
    CHECK(refused(file_of({header(0x80000000u, 2), data, end()}), kBadHeader));
    CHECK(refused(file_of({header(2, 0xFFFFFFFFu), data, end()}), kBadHeader));
    // Ways of interlacing, compressing and filtering that do not exist.
    CHECK(refused(file_of({header(2, 2, 8, 6, 2), data, end()}), kBadHeader));
    CHECK(refused(file_of({header(2, 2, 8, 6, 0, 1), data, end()}), kBadHeader));
    CHECK(refused(file_of({header(2, 2, 8, 6, 0, 0, 1), data, end()}), kBadHeader));
}

static void picture_larger_than_a_canvas_is_refused() {
    const Bytes data = pixels(plain_rows(Canvas(2, 2)));
    CHECK(refused(file_of({header(8193, 1), data, end()}),
                  "the picture is 8193 x 1 pixels, and the largest canvas is 8192 x 8192"));
    CHECK(refused(file_of({header(1, 8193), data, end()}),
                  "the picture is 1 x 8193 pixels, and the largest canvas is 8192 x 8192"));
    CHECK(refused(file_of({header(2000000000, 2000000000), data, end()}),
                  "the picture is 2000000000 x 2000000000 pixels, and the largest canvas is 8192 x 8192"));
}

static void chunks_out_of_place_are_refused() {
    const Bytes data = pixels(plain_rows(Canvas(2, 2)));
    const Bytes text = chunk("tEXt", {'a', 0, 'b'});

    CHECK(refused(file_of({text, header(2, 2), data, end()}), "the file is damaged: it does not start with a header"));
    CHECK(refused(file_of({data, end()}), "the file is damaged: it does not start with a header"));
    CHECK(refused(file_of({chunk("IHDR", Bytes(12, 1)), data, end()}),
                  "the file is damaged: it does not start with a header"));
    CHECK(refused(file_of({header(2, 2), header(2, 2), data, end()}), "the file is damaged: it has two headers"));
    CHECK(refused(file_of({header(2, 2), data, header(2, 2), end()}), "the file is damaged: it has two headers"));
    CHECK(refused(file_of({header(2, 2), end()}), "the file is damaged: it has no pixel data"));
    CHECK(refused(file_of({header(2, 2), text, end()}), "the file is damaged: it has no pixel data"));

    // The pixel chunks have to be side by side.
    const Bytes rows = plain_rows(Canvas(2, 2));
    const Bytes stream = zlib_compress(rows.data(), rows.size());
    const Bytes first = chunk("IDAT", Bytes(stream.begin(), stream.begin() + 4));
    const Bytes second = chunk("IDAT", Bytes(stream.begin() + 4, stream.end()));
    CHECK(reads_as(file_of({header(2, 2), first, second, end()}), Canvas(2, 2)));
    CHECK(refused(file_of({header(2, 2), first, text, second, end()}),
                  "the file is damaged: its pixel data is in more than one place"));

    // Nothing ends the file.
    CHECK(refused(file_of({header(2, 2), data}), kCutOff));
    CHECK(refused(file_of({header(2, 2), data, text}), kCutOff));

    // A chunk whose capital first letter says a reader must know it, and none does.
    CHECK(refused(file_of({header(2, 2), chunk("ABCD", {1, 2, 3}), data, end()}),
                  "it needs something this program does not know about: a chunk of type ABCD"));
    CHECK(refused(file_of({header(2, 2), data, chunk("JNGx", {}), end()}),
                  "it needs something this program does not know about: a chunk of type JNGx"));
    // The same letters in small are a chunk that can be skipped.
    CHECK(reads_as(file_of({header(2, 2), chunk("abCD", {1, 2, 3}), data, end()}), Canvas(2, 2)));

    CHECK(refused(file_of({header(2, 2), chunk("ID4T", {1, 2, 3}), data, end()}),
                  "the file is damaged: a chunk has a type that is not four letters"));
}

static void pixel_data_that_is_wrong_is_refused() {
    const Canvas picture = speckled(4, 3);
    const Bytes rows = plain_rows(picture);
    const Bytes stream = zlib_compress(rows.data(), rows.size());
    const auto with_stream = [](const Bytes& data) { return file_of({header(4, 3), chunk("IDAT", data), end()}); };
    CHECK(reads_as(with_stream(stream), picture));

    // The chunk's own CRC is right in all of these: it is what is inside that is wrong.
    Bytes wrong_sum = stream;
    wrong_sum.back() = static_cast<std::uint8_t>(wrong_sum.back() ^ 0x40);
    CHECK(refused(with_stream(wrong_sum), "the file is damaged: the checksum of the compressed data does not match"));

    const Bytes short_stream(stream.begin(), stream.end() - 6);
    CHECK(refused(with_stream(short_stream), "the file is damaged: the compressed data ends early"));
    CHECK(refused(with_stream({}), "the file is damaged: the compressed data ends early"));

    CHECK(refused(with_stream({1, 2, 3, 4, 5, 6, 7, 8}), "the file is damaged: the compressed data is not valid"));

    // Good data, but less of it than the header's size needs: a row short,
    // a byte short, and none at all.
    const Bytes two_rows(rows.begin(), rows.begin() + 2 * 17);
    CHECK(refused(file_of({header(4, 3), pixels(two_rows), end()}), "the file is damaged: its pixel data ends early"));
    const Bytes less(rows.begin(), rows.end() - 1);
    CHECK(refused(file_of({header(4, 3), pixels(less), end()}), "the file is damaged: its pixel data ends early"));
    CHECK(refused(file_of({header(4, 3), pixels({}), end()}), "the file is damaged: its pixel data ends early"));
    CHECK(refused(file_of({header(4, 4), pixels(rows), end()}), "the file is damaged: its pixel data ends early"));
}

// ---- files on disk ----

static void load_reads_what_save_wrote(const std::filesystem::path& work) {
    const Canvas picture = drawing();
    const std::string path = (work / "drawing.png").string();
    std::string error;
    CHECK(save_png(picture, path, error));

    Canvas canvas = marked();
    CHECK(load_png(path, canvas, error));
    CHECK(error.empty());
    CHECK(same(canvas, picture));
}

static void load_reports_a_file_it_cannot_open(const std::filesystem::path& work) {
    Canvas canvas = marked();
    std::string error;

    const std::string missing = (work / "no_such_file.png").string();
    CHECK(!load_png(missing, canvas, error));
    CHECK(error.find("cannot open " + missing + ": ") == 0);
    CHECK(error.size() > missing.size() + 14);
    CHECK(same(canvas, marked()));

    const std::string folder = (work / "a_folder.png").string();
    std::filesystem::create_directories(folder);
    error.clear();
    CHECK(!load_png(folder, canvas, error));
    CHECK(error.find("cannot open " + folder + ": ") == 0);
    CHECK(same(canvas, marked()));

    const std::string text = (work / "notes.png").string();
    std::ofstream(text) << "not a picture at all\n";
    CHECK(!load_png(text, canvas, error));
    CHECK(error == "cannot open " + text + ": not a PNG file");
    CHECK(same(canvas, marked()));

    const std::string empty = (work / "empty.png").string();
    std::ofstream(empty).flush();
    CHECK(!load_png(empty, canvas, error));
    CHECK(error == "cannot open " + empty + ": not a PNG file");

    // A file that was cut off while being written.
    const Bytes whole = encode_png(drawing());
    const std::string cut = (work / "cut.png").string();
    std::ofstream(cut, std::ios::binary).write(reinterpret_cast<const char*>(whole.data()), 5000);
    CHECK(!load_png(cut, canvas, error));
    CHECK(error == "cannot open " + cut + ": the file is cut off");
    CHECK(same(canvas, marked()));
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: test_png_read <work folder>\n");
        return 2;
    }
    const std::filesystem::path work = argv[1];
    std::filesystem::remove_all(work);
    std::filesystem::create_directories(work);

    what_we_write_reads_back();
    canvas_takes_the_size_of_the_file();
    fully_transparent_pixels_all_become_the_same();
    open_and_save_changes_nothing();
    every_row_filter_is_undone();
    picture_without_alpha_reads_as_opaque();
    every_row_filter_is_undone_without_alpha();
    colour_marked_as_transparent_is_refused();
    palette_picture_reads_as_its_colours();
    every_row_filter_is_undone_in_a_palette_picture();
    palette_takes_its_alphas_from_the_file();
    palette_that_is_wrong_is_refused();
    greyscale_picture_reads_as_shades();
    greyscale_picture_with_alpha_reads_as_shades();
    every_row_filter_is_undone_in_a_greyscale_picture();
    shade_marked_as_transparent_is_refused();
    pixel_data_can_be_spread_over_chunks();
    chunks_that_are_not_needed_are_skipped();
    animated_file_shows_its_still_picture();
    what_is_not_a_png_file_is_refused();
    cut_off_file_is_refused();
    file_with_any_bit_changed_is_refused();
    other_kinds_of_png_are_refused_by_name();
    header_that_makes_no_sense_is_refused();
    picture_larger_than_a_canvas_is_refused();
    chunks_out_of_place_are_refused();
    pixel_data_that_is_wrong_is_refused();
    load_reads_what_save_wrote(work);
    load_reports_a_file_it_cannot_open(work);
    return check_result();
}
