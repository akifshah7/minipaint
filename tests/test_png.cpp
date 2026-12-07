// The PNG writer, as far as it can be checked without reading a picture back:
// the file's structure, its checksums, and writing it to disk. That the
// pixels come back unchanged is checked by test_png_convert.
//
//   test_png <work folder>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.h"
#include "core/canvas.h"
#include "core/checksum.h"
#include "core/colour.h"
#include "core/png.h"

using minipaint::adler32;
using minipaint::Canvas;
using minipaint::Colour;
using minipaint::crc32;
using minipaint::encode_png;
using minipaint::kTransparent;
using minipaint::kWhite;
using minipaint::save_png;

using Bytes = std::vector<std::uint8_t>;

struct Chunk {
    std::string type;
    Bytes data;
    bool crc_ok = false;
};

static std::uint32_t u32_at(const Bytes& bytes, std::size_t at) {
    return static_cast<std::uint32_t>(bytes[at]) << 24 | static_cast<std::uint32_t>(bytes[at + 1]) << 16 |
           static_cast<std::uint32_t>(bytes[at + 2]) << 8 | static_cast<std::uint32_t>(bytes[at + 3]);
}

// Splits a PNG file into its chunks. `well_formed` is cleared if the file
// does not start with the PNG signature or does not divide up exactly.
static std::vector<Chunk> chunks_of(const Bytes& file, bool& well_formed) {
    static const std::uint8_t signature[8] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    std::vector<Chunk> chunks;
    well_formed = file.size() >= 8 && std::equal(signature, signature + 8, file.begin());
    std::size_t at = 8;
    while (well_formed && at < file.size()) {
        if (file.size() - at < 12) {
            well_formed = false;
            break;
        }
        const std::size_t size = u32_at(file, at);
        if (size > file.size() - at - 12) {
            well_formed = false;
            break;
        }
        Chunk chunk;
        chunk.type.assign(file.begin() + at + 4, file.begin() + at + 8);
        chunk.data.assign(file.begin() + at + 8, file.begin() + at + 8 + size);
        chunk.crc_ok = crc32(file.data() + at + 4, size + 4) == u32_at(file, at + 8 + size);
        chunks.push_back(chunk);
        at += 12 + size;
    }
    return chunks;
}

static Bytes read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return Bytes(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// A canvas with no two neighbouring pixels alike.
static Canvas speckled(int width, int height) {
    Canvas canvas(width, height);
    std::uint32_t seed = static_cast<std::uint32_t>(width * 131 + height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            canvas.set(x, y, Colour{static_cast<std::uint8_t>(seed), static_cast<std::uint8_t>(seed >> 8),
                                    static_cast<std::uint8_t>(seed >> 16), static_cast<std::uint8_t>(seed >> 24)});
        }
    }
    return canvas;
}

static void one_transparent_pixel_is_the_well_known_smallest_file() {
    Canvas canvas(1, 1);
    canvas.set(0, 0, kTransparent);
    const Bytes expected = {
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,  // signature
        0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,  // IHDR, 13 bytes
        0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,  // 1 x 1
        0x08, 0x06, 0x00, 0x00, 0x00,                    // 8 bits, RGBA, not interlaced
        0x1F, 0x15, 0xC4, 0x89,
        0x00, 0x00, 0x00, 0x0A, 0x49, 0x44, 0x41, 0x54,  // IDAT, 10 bytes
        0x78, 0x9C, 0x63, 0x00, 0x01, 0x00,              // filter 0 and four zero bytes, compressed
        0x00, 0x05, 0x00, 0x01,                          // Adler-32 of those five bytes
        0x0D, 0x0A, 0x2D, 0xB4,
        0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44,  // IEND, empty
        0xAE, 0x42, 0x60, 0x82,
    };
    CHECK(encode_png(canvas) == expected);
}

static void file_is_signature_then_header_pixels_and_end() {
    const Canvas canvases[] = {Canvas(),           Canvas(1, 1),    speckled(3, 5),
                               speckled(300, 200), Canvas(8192, 1), Canvas(1, 8192)};
    for (const Canvas& canvas : canvases) {
        const Bytes file = encode_png(canvas);
        bool well_formed = false;
        const std::vector<Chunk> chunks = chunks_of(file, well_formed);
        CHECK(well_formed);
        CHECK(chunks.size() == 3);
        if (!well_formed || chunks.size() != 3) {
            continue;
        }
        for (const Chunk& chunk : chunks) {
            CHECK(chunk.crc_ok);
        }

        const Chunk& header = chunks[0];
        CHECK(header.type == "IHDR");
        CHECK(header.data.size() == 13);
        if (header.data.size() == 13) {
            CHECK(u32_at(header.data, 0) == static_cast<std::uint32_t>(canvas.width()));
            CHECK(u32_at(header.data, 4) == static_cast<std::uint32_t>(canvas.height()));
            CHECK(header.data[8] == 8);   // bits per channel
            CHECK(header.data[9] == 6);   // red, green, blue, alpha
            CHECK(header.data[10] == 0);  // compression: deflate
            CHECK(header.data[11] == 0);  // filtering: the five row filters
            CHECK(header.data[12] == 0);  // not interlaced
        }

        const Chunk& pixels = chunks[1];
        CHECK(pixels.type == "IDAT");
        CHECK(pixels.data.size() >= 8);
        if (pixels.data.size() >= 8) {
            CHECK(pixels.data[0] == 0x78);
            CHECK((pixels.data[0] * 256 + pixels.data[1]) % 31 == 0);
        }

        CHECK(chunks[2].type == "IEND");
        CHECK(chunks[2].data.empty());
    }
}

// The Adler-32 that closes the compressed pixels.
static std::uint32_t pixel_checksum(const Canvas& canvas) {
    bool well_formed = false;
    const std::vector<Chunk> chunks = chunks_of(encode_png(canvas), well_formed);
    if (!well_formed || chunks.size() != 3 || chunks[1].data.size() < 8) {
        CHECK(false);
        return 0;
    }
    return u32_at(chunks[1].data, chunks[1].data.size() - 4);
}

static void rows_are_filtered_to_leave_the_smallest_numbers() {
    // The checksum is over the rows as they go into the compressor, each
    // headed by the number of its filter, so it shows which filters were used.
    const int width = 37;
    const int height = 11;
    const std::size_t row_size = 1 + 4 * static_cast<std::size_t>(width);

    // All zeros: no filter can improve on leaving the rows alone.
    Canvas clear(width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            clear.set(x, y, kTransparent);
        }
    }
    const Bytes zeros(row_size * height, 0);
    CHECK(pixel_checksum(clear) == adler32(zeros.data(), zeros.size()));

    // All white: the top row is best told as "same as the pixel to the left",
    // which leaves only its first pixel, and every other row as "same as the
    // row above", which leaves nothing.
    Bytes white(row_size * height, 0);
    white[0] = 1;
    white[1] = white[2] = white[3] = white[4] = 0xFF;
    for (int y = 1; y < height; ++y) {
        white[row_size * y] = 2;
    }
    CHECK(pixel_checksum(Canvas(width, height)) == adler32(white.data(), white.size()));

    // Opaque greys that get one step lighter with each row. The top row is
    // again best told from the left. Below it the last filter fits best: it
    // goes by the pixels to the left, above and above-left together, and is
    // right about every pixel but the first of a row, which has only the one
    // above to go by and is a step lighter than that.
    Canvas ramp(width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const std::uint8_t grey = static_cast<std::uint8_t>(100 + y);
            ramp.set(x, y, Colour{grey, grey, grey, 255});
        }
    }
    Bytes steps(row_size * height, 0);
    steps[0] = 1;
    steps[1] = steps[2] = steps[3] = 100;
    steps[4] = 0xFF;
    for (int y = 1; y < height; ++y) {
        steps[row_size * y] = 4;
        steps[row_size * y + 1] = steps[row_size * y + 2] = steps[row_size * y + 3] = 1;
    }
    CHECK(pixel_checksum(ramp) == adler32(steps.data(), steps.size()));
}

// Rows that repeat the one above are not tried against every filter: they
// are known to come out as zeros. The filter each gets must still be the one
// the trying-out would have picked.
static void rows_like_the_one_above_get_the_filter_they_would_have_got() {
    const int width = 53;
    const std::size_t row_size = 1 + 4 * static_cast<std::size_t>(width);
    const Colour red{255, 0, 0, 255};
    // What each row is: w for all white, z for all zeros, r for white with one
    // red pixel, and = for the same as the row above.
    const std::string rows = "zz=w==z=r==w=zr=wr=w";
    const int height = static_cast<int>(rows.size());
    Canvas canvas(width, height);
    Bytes expected(row_size * rows.size(), 0);
    char above = 'z';  // above the first row there is nothing, which counts as zeros
    for (int y = 0; y < height; ++y) {
        const char kind = rows[static_cast<std::size_t>(y)] == '=' ? above : rows[static_cast<std::size_t>(y)];
        for (int x = 0; x < width; ++x) {
            canvas.set(x, y, kind == 'z' ? kTransparent : kind == 'r' && x == 20 ? red : kWhite);
        }
        std::uint8_t* out = expected.data() + row_size * static_cast<std::size_t>(y);
        if (kind == 'z') {
            // All zeros as it is: filter 0, whatever is above.
        } else if (kind == above) {
            out[0] = 2;  // the row above takes all of it away
        } else if (kind == 'w' && above == 'r') {
            // White under white with a red pixel: told from above, only the
            // pixel under the red one is left, as white minus red.
            out[0] = 2;
            out[1 + 4 * 20 + 1] = 0xFF;
            out[1 + 4 * 20 + 2] = 0xFF;
        } else if (kind == 'w') {
            // White under zeros, told from the left: only the first pixel is left.
            out[0] = 1;
            out[1] = out[2] = out[3] = out[4] = 0xFF;
        } else if (above == 'w') {
            // Red on white, under white: told from above, only the red pixel
            // is left, as red minus white.
            out[0] = 2;
            out[1 + 4 * 20 + 1] = 1;
            out[1 + 4 * 20 + 2] = 1;
        } else {
            // Red on white, under zeros: told from the left, the first pixel
            // is left, and the red one and the one after it as differences.
            out[0] = 1;
            out[1] = out[2] = out[3] = out[4] = 0xFF;
            out[1 + 4 * 20 + 1] = 1;
            out[1 + 4 * 20 + 2] = 1;
            out[1 + 4 * 21 + 1] = 0xFF;
            out[1 + 4 * 21 + 2] = 0xFF;
        }
        above = kind;
    }
    CHECK(pixel_checksum(canvas) == adler32(expected.data(), expected.size()));

    // And the picture comes back as it was.
    const Bytes file = minipaint::encode_png(canvas);
    Canvas back(1, 1);
    std::string error;
    CHECK(minipaint::decode_png(file.data(), file.size(), back, error));
    CHECK(back.width() == width && back.height() == height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            CHECK(back.get(x, y) == canvas.get(x, y));
        }
    }
}

static void blank_canvas_makes_a_small_file() {
    // 1.2 million bytes of white.
    CHECK(encode_png(Canvas()).size() < 3000);
}

static void same_picture_gives_the_same_file() {
    Canvas canvas = speckled(40, 30);
    const Bytes first = encode_png(canvas);
    CHECK(encode_png(canvas) == first);

    const Canvas copy = canvas;
    CHECK(encode_png(copy) == first);

    // One channel of one pixel is enough to make it a different file.
    Colour corner = canvas.get(39, 29);
    corner.a = static_cast<std::uint8_t>(corner.a ^ 1);
    canvas.set(39, 29, corner);
    CHECK(encode_png(canvas) != first);
}

static void save_writes_the_encoded_bytes(const std::filesystem::path& work) {
    const Canvas canvas = speckled(64, 48);
    const std::filesystem::path path = work / "speckled.png";
    std::string error;
    CHECK(save_png(canvas, path.string(), error));
    CHECK(error.empty());
    CHECK(read_file(path) == encode_png(canvas));
}

static void save_replaces_a_file_that_is_there(const std::filesystem::path& work) {
    const std::filesystem::path path = work / "replaced.png";
    std::string error;

    // A long file first, then a short one in its place: nothing of the long
    // one may be left behind.
    const Canvas big = speckled(200, 100);
    CHECK(save_png(big, path.string(), error));
    const Canvas small(2, 2);
    CHECK(save_png(small, path.string(), error));
    CHECK(read_file(path) == encode_png(small));
    CHECK(read_file(path).size() < encode_png(big).size());
}

static void save_reports_a_file_it_cannot_write(const std::filesystem::path& work) {
    const Canvas canvas(4, 4);

    // In a folder that does not exist.
    const std::filesystem::path missing = work / "no_such_folder" / "picture.png";
    std::string error;
    CHECK(!save_png(canvas, missing.string(), error));
    CHECK(error.find(missing.string()) != std::string::npos);
    CHECK(!std::filesystem::exists(missing));

    // Where there is a folder of that name already.
    const std::filesystem::path folder = work / "a_folder.png";
    std::filesystem::create_directories(folder);
    error.clear();
    CHECK(!save_png(canvas, folder.string(), error));
    CHECK(error.find(folder.string()) != std::string::npos);
    CHECK(std::filesystem::is_directory(folder));
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: test_png <work folder>\n");
        return 2;
    }
    const std::filesystem::path work = argv[1];
    std::filesystem::remove_all(work);
    std::filesystem::create_directories(work);

    one_transparent_pixel_is_the_well_known_smallest_file();
    file_is_signature_then_header_pixels_and_end();
    rows_are_filtered_to_leave_the_smallest_numbers();
    rows_like_the_one_above_get_the_filter_they_would_have_got();
    blank_canvas_makes_a_small_file();
    same_picture_gives_the_same_file();
    save_writes_the_encoded_bytes(work);
    save_replaces_a_file_that_is_there(work);
    save_reports_a_file_it_cannot_write(work);
    return check_result();
}
