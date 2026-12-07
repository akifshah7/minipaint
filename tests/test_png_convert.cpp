// PNG files going to and coming from another program, ImageMagick's convert.
//
// Writing: convert must open each file we write without complaint, see it as
// 8-bit RGBA of the right size, and find exactly the canvas's pixels in it.
// convert checks the CRC of every chunk and the Adler-32 of the compressed
// data as it reads.
//
// Reading: we must find in each file of 8 bits or fewer that convert writes,
// of all five kinds, exactly the pixels convert itself finds there, and
// refuse its 16-bit and interlaced files by name.
//
//   test_png_convert <convert program> <work folder>
//
// The PNG files are left in the work folder.

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.h"
#include "core/canvas.h"
#include "core/colour.h"
#include "core/draw.h"
#include "core/png.h"

using minipaint::Canvas;
using minipaint::Colour;
using minipaint::kBlack;
using minipaint::kTransparent;
using minipaint::kWhite;

static std::string convert_program;
static std::filesystem::path work;

static const Colour kRed{255, 0, 0, 255};
static const Colour kGreen{0, 255, 0, 255};
static const Colour kBlue{0, 0, 255, 255};
static const Colour kYellow{255, 255, 0, 255};
static const Colour kTeal{0, 128, 128, 255};
static const Colour kLightGrey{192, 192, 192, 255};

// A colour from four numbers, of which only the lowest eight bits count.
template <typename R, typename G, typename B, typename A>
static Colour rgba(R r, G g, B b, A a) {
    return Colour{static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g), static_cast<std::uint8_t>(b),
                  static_cast<std::uint8_t>(a)};
}

// Numbers that look random but are the same on every run.
struct Random {
    std::uint32_t state;

    std::uint32_t next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }

    int below(int limit) { return static_cast<int>(next() % static_cast<std::uint32_t>(limit)); }

    Colour colour() {
        const std::uint32_t bits = next();
        return rgba(bits, bits >> 8, bits >> 16, bits >> 24);
    }
};

template <typename Pixel>
static Canvas painted(int width, int height, Pixel pixel) {
    Canvas canvas(width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            canvas.set(x, y, pixel(x, y));
        }
    }
    return canvas;
}

// Quoted for the shell, whatever characters the text has.
static std::string shell_quoted(const std::string& text) {
    std::string out = "'";
    for (const char c : text) {
        if (c == '\'') {
            out += "'\\''";
        } else {
            out += c;
        }
    }
    return out + "'";
}

static std::string read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// Runs convert with the given arguments, which are in shell syntax. It must
// succeed and have nothing to say: a warning does not change its exit status.
static bool convert_runs(const std::string& arguments) {
    // convert keeps any temporary files of its own in the work folder too.
    const std::string folder = shell_quoted(work.string());
    const std::string complaints = (work / "convert.err").string();
    const std::string command = "TMPDIR=" + folder + " MAGICK_TMPDIR=" + folder + " " + shell_quoted(convert_program) +
                                " " + arguments + " 2> " + shell_quoted(complaints);
    const bool succeeded = std::system(command.c_str()) == 0;
    const std::string said = read_file(complaints);
    std::filesystem::remove(complaints);
    if (!succeeded || !said.empty()) {
        std::fprintf(stderr, "convert %s\n%s", arguments.c_str(), said.c_str());
        return false;
    }
    return true;
}

// Has convert turn a PNG file into raw pixels, four bytes each, and say what
// its header holds: width, height, colour type (6 is red, green, blue and
// alpha), bits per channel, and 0 for not interlaced.
static bool convert_reads(const std::string& png, std::string& pixels, std::string& header) {
    const std::string raw = png + ".rgba";
    const std::string seen = png + ".txt";
    const bool ran = convert_runs(
        shell_quoted("png:" + png) + " -depth 8 -write " + shell_quoted("rgba:" + raw) +
        " -format '%w %h %[png:IHDR.color-type-orig] %[png:IHDR.bit-depth-orig] %[png:IHDR.interlace_method]' " +
        shell_quoted("info:" + seen));
    pixels = read_file(raw);
    header = read_file(seen);
    std::filesystem::remove(raw);
    std::filesystem::remove(seen);
    return ran;
}

// Whether the canvas has exactly those raw pixels. With `transparent_alike`,
// raw pixels with no alpha count as kTransparent whatever their colour, which
// is how a picture comes out of our reader.
static bool same_pixels(const Canvas& canvas, const std::string& pixels, bool transparent_alike) {
    const std::size_t expected_size =
        static_cast<std::size_t>(canvas.width()) * static_cast<std::size_t>(canvas.height()) * 4;
    if (pixels.size() != expected_size) {
        std::fprintf(stderr, "%zu bytes of pixels where %zu were expected\n", pixels.size(), expected_size);
        return false;
    }
    std::size_t wrong = 0;
    std::size_t at = 0;
    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x, at += 4) {
            Colour theirs = rgba(pixels[at], pixels[at + 1], pixels[at + 2], pixels[at + 3]);
            if (transparent_alike && theirs.a == 0) {
                theirs = kTransparent;
            }
            const Colour ours = canvas.get(x, y);
            if (theirs != ours && wrong++ == 0) {
                std::fprintf(stderr, "first wrong pixel at %d,%d: ours %d,%d,%d,%d but convert's %d,%d,%d,%d\n", x, y,
                             ours.r, ours.g, ours.b, ours.a, theirs.r, theirs.g, theirs.b, theirs.a);
            }
        }
    }
    return wrong == 0;
}

// Saves the canvas as <name>.png and has convert turn that back into raw
// pixels, which must be the canvas's. Our own reader must get the picture
// back from the file too.
static void reads_back_the_same(const std::string& name, const Canvas& canvas) {
    const int failures_before = check_failures;
    const std::string png = (work / (name + ".png")).string();

    std::string error;
    const bool saved = minipaint::save_png(canvas, png, error);
    CHECK(saved);
    if (saved) {
        std::string pixels;
        std::string header;
        CHECK(convert_reads(png, pixels, header));
        const std::string size = std::to_string(canvas.width()) + " " + std::to_string(canvas.height());
        CHECK(header == size + " 6 8 0 (Not interlaced)");
        CHECK(same_pixels(canvas, pixels, false));

        Canvas loaded(1, 1);
        const bool opened = minipaint::load_png(png, loaded, error);
        CHECK(opened);
        if (opened) {
            CHECK(loaded.width() == canvas.width() && loaded.height() == canvas.height());
            CHECK(same_pixels(loaded, pixels, true));
        }
    }
    if (!error.empty()) {
        std::fprintf(stderr, "%s\n", error.c_str());
    }
    if (check_failures != failures_before) {
        std::fprintf(stderr, "^ picture \"%s\", %d x %d\n", name.c_str(), canvas.width(), canvas.height());
    }
}

static void new_canvas() {
    reads_back_the_same("blank", Canvas());
}

// A canvas wiped with the transparent swatch: every byte of it is zero.
static void wiped_canvas() {
    reads_back_the_same("wiped", painted(640, 480, [](int, int) { return kTransparent; }));
}

// What the tools leave: hard-edged shapes in a few colours on white, some of
// them transparent, as the transparent swatch draws them.
static void drawing() {
    Canvas canvas;
    const auto filled_box = [&](int x0, int y0, int x1, int y1, Colour colour) {
        minipaint::walk_filled_rectangle(x0, y0, x1, y1, [&](int x, int y) { canvas.set(x, y, colour); });
    };
    const auto filled_ellipse = [&](int x0, int y0, int x1, int y1, Colour colour) {
        minipaint::walk_filled_ellipse(x0, y0, x1, y1, [&](int x, int y) { canvas.set(x, y, colour); });
    };
    filled_box(40, 30, 300, 200, kRed);
    filled_ellipse(200, 100, 600, 420, kBlue);
    filled_ellipse(260, 160, 420, 300, kTransparent);
    filled_box(500, 20, 620, 140, kTransparent);
    filled_box(20, 380, 180, 460, Colour{0, 128, 0, 128});
    minipaint::walk_ellipse(10, 10, 630, 470, [&](int x, int y) { canvas.set(x, y, kBlack); });
    minipaint::walk_rectangle(100, 250, 380, 440, [&](int x, int y) { canvas.set(x, y, kTeal); });
    Random random{2026};
    const Colour colours[] = {kBlack, kRed, kGreen, kBlue, kYellow, kTeal, kLightGrey, kTransparent};
    for (int i = 0; i < 60; ++i) {
        minipaint::draw_line(canvas, random.below(640), random.below(480), random.below(640), random.below(480),
                             colours[i % 8]);
    }
    reads_back_the_same("drawing", canvas);
}

// Every size from 1 x 1 to 9 x 9: pictures narrower than a pixel has bytes,
// single rows, single columns.
static void small_sizes() {
    Random random{7};
    for (int height = 1; height <= 9; ++height) {
        for (int width = 1; width <= 9; ++width) {
            const int kind = (width + 2 * height) % 3;
            const Colour paper = random.colour();
            const Colour ink = random.colour();
            const Canvas canvas = painted(width, height, [&](int x, int y) {
                if (kind == 0) {
                    return random.colour();
                }
                if (kind == 1) {
                    return (x + y) % 2 == 0 ? paper : ink;
                }
                return random.below(5) == 0 ? ink : paper;
            });
            reads_back_the_same("small_" + std::to_string(width) + "x" + std::to_string(height), canvas);
        }
    }
}

// Every value a channel can have, in every channel, with every alpha from
// fully transparent to opaque. The colour under a fully transparent pixel is
// written and read back like any other.
static void every_channel_value() {
    reads_back_the_same("every_value", painted(256, 256, [](int x, int y) {
        return rgba(x, y, x ^ y, x + y);
    }));
    reads_back_the_same("every_alpha", painted(256, 64, [](int x, int y) {
        return rgba(200 - y, y * 4, 77, x);
    }));
    reads_back_the_same("transparent_with_colour", painted(50, 40, [](int x, int y) {
        return rgba(x * 5, y * 6, 255, 0);
    }));
}

// Nothing for the compressor to find.
static void noise() {
    Random random{99};
    reads_back_the_same("noise", painted(300, 200, [&](int, int) { return random.colour(); }));
    Random opaque{100};
    reads_back_the_same("opaque_noise", painted(500, 300, [&](int, int) {
        Colour colour = opaque.colour();
        colour.a = 255;
        return colour;
    }));
}

// Smooth pictures, as a photograph opened from a file would be. Each row
// filter suits some of these rows better than the others do.
static void smooth() {
    reads_back_the_same("ramp_across", painted(700, 90, [](int x, int) {
        return rgba(x / 3, 255 - x / 3, 128, 255);
    }));
    reads_back_the_same("ramp_down", painted(90, 700, [](int, int y) {
        return rgba(y / 3, 40, y, 200);
    }));
    reads_back_the_same("rings", painted(400, 300, [](int x, int y) {
        const int far = (x - 200) * (x - 200) + (y - 150) * (y - 150);
        return rgba(far / 300, far / 170, 255 - far / 250, 128 + x / 4);
    }));
    Random random{5};
    Canvas grain(400, 300);
    for (int y = 0; y < 300; ++y) {
        for (int x = 0; x < 400; ++x) {
            // Each pixel is near the mean of the one to its left and the one above.
            const Colour left = x > 0 ? grain.get(x - 1, y) : Colour{128, 128, 128, 255};
            const Colour above = y > 0 ? grain.get(x, y - 1) : left;
            const auto near = [&](int a, int b) {
                const int value = (a + b) / 2 + random.below(9) - 4;
                return value < 0 ? 0 : value > 255 ? 255 : value;
            };
            grain.set(x, y, rgba(near(left.r, above.r), near(left.g, above.g), near(left.b, above.b), 255));
        }
    }
    reads_back_the_same("grain", grain);
}

// Two colours changing with every pixel, as dithering gives.
static void patterns() {
    reads_back_the_same("checks", painted(640, 480, [](int x, int y) { return (x + y) % 2 == 0 ? kBlack : kWhite; }));
    reads_back_the_same("stripes", painted(333, 211, [](int x, int y) {
        return x % 3 == 0 ? kRed : y % 7 == 0 ? kTransparent : kYellow;
    }));
}

// A picture of several megabytes with a bit of everything, so that the
// compressor meets copies from far back and from close by, and stretches
// with nothing to copy, many times over.
static void large() {
    Random random{31};
    Canvas canvas = painted(1500, 1100, [&](int x, int y) {
        const int tile = x / 250 + y / 220 * 6;
        switch (tile % 5) {
            case 0: return kWhite;
            case 1: return (x + y) % 2 == 0 ? kLightGrey : kWhite;
            case 2: return random.colour();
            case 3: return rgba(x, y, x + y, 255);
            default: return random.below(50) == 0 ? kTeal : kYellow;
        }
    });
    const Colour colours[] = {kBlack, kRed, kGreen, kBlue, kTransparent};
    for (int i = 0; i < 80; ++i) {
        const int x0 = random.below(1500);
        const int y0 = random.below(1100);
        const int x1 = random.below(1500);
        const int y1 = random.below(1100);
        const Colour colour = colours[i % 5];
        if (i % 4 == 0) {
            minipaint::walk_filled_ellipse(x0, y0, x0 + (x1 - x0) / 4, y0 + (y1 - y0) / 4,
                                           [&](int x, int y) { canvas.set(x, y, colour); });
        } else if (i % 4 == 1) {
            minipaint::walk_rectangle(x0, y0, x1, y1, [&](int x, int y) { canvas.set(x, y, colour); });
        } else {
            minipaint::draw_line(canvas, x0, y0, x1, y1, colour);
        }
    }
    reads_back_the_same("large", canvas);
}

// The widest and the tallest canvas there can be.
static void longest_sides() {
    Random random{12};
    reads_back_the_same("widest", painted(Canvas::kMaxSize, 3, [&](int x, int y) {
        return y == 1 ? random.colour() : x % 100 < 50 ? kBlue : kWhite;
    }));
    reads_back_the_same("tallest", painted(3, Canvas::kMaxSize, [&](int x, int y) {
        return x == 1 ? random.colour() : y % 100 < 50 ? kGreen : kTransparent;
    }));
    reads_back_the_same("one_row", painted(Canvas::kMaxSize, 1, [](int x, int) {
        return rgba(x / 32, 0, 0, 255);
    }));
    reads_back_the_same("one_column", Canvas(1, Canvas::kMaxSize));
}

// The kinds of file read so far, as convert is asked for them and as it
// reports their headers: colour type, bits per channel, interlacing. Asked
// for plain PNG, convert picks the kind itself, and for a picture of few
// colours that is a palette file with as few bits to a pixel as will do.
struct FileKind {
    const char* asked_for;
    const char* header;
};
static const FileKind kWithAlpha = {"PNG32", "6 8 0 (Not interlaced)"};
static const FileKind kWithoutAlpha = {"PNG24", "2 8 0 (Not interlaced)"};
static const FileKind kPalette = {"PNG8", "3 8 0 (Not interlaced)"};
static const FileKind kPalette8 = {"PNG", "3 8 0 (Not interlaced)"};
static const FileKind kPalette4 = {"PNG", "3 4 0 (Not interlaced)"};
static const FileKind kPalette2 = {"PNG", "3 2 0 (Not interlaced)"};
static const FileKind kPalette1 = {"PNG", "3 1 0 (Not interlaced)"};
static const FileKind kGrey8 = {"PNG", "0 8 0 (Not interlaced)"};
static const FileKind kGrey4 = {"PNG", "0 4 0 (Not interlaced)"};
static const FileKind kGrey2 = {"PNG", "0 2 0 (Not interlaced)"};
static const FileKind kGrey1 = {"PNG", "0 1 0 (Not interlaced)"};
static const FileKind kGreyWithAlpha = {"PNG", "4 8 0 (Not interlaced)"};

// Has convert make <name>.png, of the given kind, from the picture its
// arguments describe, and reads that file. What we find in it must be what
// convert finds in it; without alpha, convert finds every pixel opaque.
static void reads_what_convert_wrote(const std::string& name, const std::string& picture,
                                     const FileKind& file_kind = kWithAlpha) {
    const int failures_before = check_failures;
    const std::string png = (work / (name + ".png")).string();
    const bool made = convert_runs(picture + " " + shell_quoted(std::string(file_kind.asked_for) + ":" + png));
    CHECK(made);
    if (made) {
        std::string pixels;
        std::string header;
        CHECK(convert_reads(png, pixels, header));
        int width = 0;
        int height = 0;
        char kind[40] = "";
        CHECK(std::sscanf(header.c_str(), "%d %d %39[^\n]", &width, &height, kind) == 3);
        // Otherwise convert has not made the kind of file this is about.
        CHECK(std::string(kind) == file_kind.header);

        Canvas loaded(1, 1);
        std::string error;
        const bool opened = minipaint::load_png(png, loaded, error);
        CHECK(opened);
        if (opened) {
            CHECK(loaded.width() == width && loaded.height() == height);
            CHECK(same_pixels(loaded, pixels, true));
        } else {
            std::fprintf(stderr, "%s\n", error.c_str());
        }
    }
    if (check_failures != failures_before) {
        std::fprintf(stderr, "^ convert %s\n", picture.c_str());
    }
}

// Pictures of every sort, written by convert the way it does when left alone:
// its own choice of row filter for each row, zlib's usual compression, the
// pixel data cut into chunks of 8192 bytes, and chunks about gamma, colours
// and dates that have to be skipped.
static void pictures_from_convert() {
    reads_what_convert_wrote("from_rose", "rose:");
    reads_what_convert_wrote("from_logo", "logo:");
    reads_what_convert_wrote("from_checks", "-size 128x128 pattern:checkerboard");
    reads_what_convert_wrote("from_plasma", "-size 300x200 -seed 7 plasma:fractal");
    reads_what_convert_wrote("from_big_plasma", "-size 1200x900 -seed 5 plasma:fractal -blur 0x2");
    // With alpha: the same throughout, and a half-transparent disc on nothing.
    reads_what_convert_wrote("from_gradient",
                             "-size 256x256 gradient:red-blue -alpha set -channel A -evaluate set 50% +channel");
    reads_what_convert_wrote("from_disc", "-size 200x150 xc:none -fill '#ff000080' -draw 'circle 100,75 100,10' "
                                          "-fill '#0000ffff' -draw 'rectangle 10,10 60,40'");
    reads_what_convert_wrote("from_fade", "-size 1x8192 gradient:red-none");
    reads_what_convert_wrote("from_one_pixel", "-size 1x1 xc:'#12345678'");
    reads_what_convert_wrote("from_one_row", "-size 8192x1 gradient:black-white");
}

// The same picture written in each way zlib can be told to compress: not at
// all, which gives stored blocks; fast and thorough; and its strategies,
// among them Huffman codes without copies (2) and the fixed codes only (4).
static void compression_settings_of_convert() {
    for (const int level : {0, 1, 9}) {
        reads_what_convert_wrote("from_level_" + std::to_string(level),
                                 "logo: -define png:compression-level=" + std::to_string(level));
    }
    for (int strategy = 0; strategy <= 4; ++strategy) {
        reads_what_convert_wrote("from_strategy_" + std::to_string(strategy),
                                 "logo: -define png:compression-strategy=" + std::to_string(strategy));
    }
    // The last digit of the quality picks the row filter: 1 is none for every row.
    reads_what_convert_wrote("from_unfiltered", "rose: -quality 91");
}

// Pictures without alpha, written by convert as 8-bit RGB.
static void pictures_without_alpha_from_convert() {
    reads_what_convert_wrote("rgb_rose", "rose:", kWithoutAlpha);
    reads_what_convert_wrote("rgb_logo", "logo:", kWithoutAlpha);
    reads_what_convert_wrote("rgb_checks", "-size 128x128 pattern:checkerboard", kWithoutAlpha);
    reads_what_convert_wrote("rgb_plasma", "-size 301x199 -seed 7 plasma:fractal", kWithoutAlpha);
    reads_what_convert_wrote("rgb_big_plasma", "-size 1000x700 -seed 9 plasma:fractal -blur 0x2", kWithoutAlpha);
    reads_what_convert_wrote("rgb_one_pixel", "-size 1x1 xc:'#123456'", kWithoutAlpha);
    reads_what_convert_wrote("rgb_one_row", "-size 8192x1 gradient:red-blue", kWithoutAlpha);
    reads_what_convert_wrote("rgb_one_column", "-size 1x8192 gradient:black-yellow", kWithoutAlpha);
    // A picture with alpha written without it: convert leaves the alpha out.
    reads_what_convert_wrote("rgb_disc",
                             "-size 200x150 xc:none -fill '#ff000080' -draw 'circle 100,75 100,10' -alpha off",
                             kWithoutAlpha);
    // The kind convert picks by itself for a photograph.
    reads_what_convert_wrote("rgb_left_to_convert", "rose:", FileKind{"PNG", kWithoutAlpha.header});

    reads_what_convert_wrote("rgb_level_0", "logo: -define png:compression-level=0", kWithoutAlpha);
    reads_what_convert_wrote("rgb_strategy_2", "logo: -define png:compression-strategy=2", kWithoutAlpha);
    reads_what_convert_wrote("rgb_strategy_4", "logo: -define png:compression-strategy=4", kWithoutAlpha);
    reads_what_convert_wrote("rgb_unfiltered", "rose: -quality 91", kWithoutAlpha);
}

// Palette pictures written by convert, at each number of bits to a pixel.
static void palette_pictures_from_convert() {
    reads_what_convert_wrote("palette_rose", "rose:", kPalette);
    reads_what_convert_wrote("palette_logo", "logo:", kPalette);
    reads_what_convert_wrote("palette_plasma", "-size 301x199 -seed 7 plasma:fractal -colors 256", kPalette);
    reads_what_convert_wrote("palette_one_row", "-size 8192x1 gradient:red-blue", kPalette);
    reads_what_convert_wrote("palette_one_column", "-size 1x8192 gradient:black-yellow", kPalette);
    // The kind convert picks by itself for a drawing, and for a screenshot of
    // this program: every picture in screenshots/ with colour in it is one.
    reads_what_convert_wrote("palette_left_to_convert", "logo:", kPalette8);

    // Fewer colours, so fewer bits to a pixel: 4, 2 and 1. Left to itself
    // convert adds the background colour to the palette, which can push the
    // picture over to the next depth; without that chunk it does not. The
    // widths leave the last byte of a row part used.
    const std::string no_background = " -define png:exclude-chunk=bKGD";
    reads_what_convert_wrote("palette_16_colours", "rose: -colors 16" + no_background, kPalette4);
    reads_what_convert_wrote("palette_4_colours", "rose: -colors 4" + no_background, kPalette2);
    reads_what_convert_wrote("palette_2_colours", "rose: -colors 2" + no_background, kPalette1);
    reads_what_convert_wrote("palette_16_colours_odd", "logo: -crop 333x211+100+50 +repage -colors 13" + no_background,
                             kPalette4);
    reads_what_convert_wrote("palette_4_colours_odd", "logo: -crop 333x211+100+50 +repage -colors 3" + no_background,
                             kPalette2);
    reads_what_convert_wrote("palette_2_colours_odd", "logo: -crop 333x211+100+50 +repage -colors 2" + no_background,
                             kPalette1);
    reads_what_convert_wrote("palette_box", "-size 127x65 xc:red +antialias -fill blue -draw 'rectangle 10,10 100,40'" +
                                                no_background,
                             kPalette1);

    // Transparency: one colour of the palette that is not there at all, and
    // a palette whose colours each have an alpha of their own.
    reads_what_convert_wrote("palette_hole", "logo: -transparent white", kPalette);
    reads_what_convert_wrote("palette_disc", "-size 200x150 xc:none -fill '#ff0000ff' -draw 'circle 100,75 100,10' "
                                             "-fill '#0000ffff' -draw 'rectangle 10,10 60,40'",
                             kPalette);
    reads_what_convert_wrote("palette_fade", "-size 16x16 gradient:'#ff0000ff'-'#0000ff00' -depth 8 -type PaletteMatte",
                             kPalette8);
    reads_what_convert_wrote("palette_long_fade",
                             "-size 3x200 gradient:'#ff0000ff'-'#0000ff00' -depth 8 -type PaletteMatte", kPalette8);

    // The ways of compressing, and a row filter chosen for each row, which
    // a quality ending in 6 asks for: left alone, convert does not filter
    // the rows of a palette picture.
    reads_what_convert_wrote("palette_level_0", "logo: -define png:compression-level=0", kPalette);
    reads_what_convert_wrote("palette_strategy_2", "logo: -define png:compression-strategy=2", kPalette);
    reads_what_convert_wrote("palette_strategy_4", "logo: -define png:compression-strategy=4", kPalette);
    reads_what_convert_wrote("palette_filtered", "logo: -quality 96", kPalette);
    reads_what_convert_wrote("palette_16_colours_filtered", "rose: -colors 16 -quality 96" + no_background, kPalette4);
    reads_what_convert_wrote("palette_2_colours_filtered", "rose: -colors 2 -quality 96" + no_background, kPalette1);
}

// Greyscale pictures written by convert, at each number of bits to a pixel
// and with alpha.
static void greyscale_pictures_from_convert() {
    // Asked for a depth, convert rounds each shade to the nearest one that
    // depth has, and reads it back as a shade of 8 bits: what we make of the
    // 2-bit number 2, say, has to be the 170 convert makes of it.
    const auto at_depth = [](int depth) {
        return " -define png:color-type=0 -define png:bit-depth=" + std::to_string(depth);
    };
    reads_what_convert_wrote("grey_rose", "rose: -colorspace Gray" + at_depth(8), kGrey8);
    reads_what_convert_wrote("grey_rose_16_shades", "rose: -colorspace Gray" + at_depth(4), kGrey4);
    reads_what_convert_wrote("grey_rose_4_shades", "rose: -colorspace Gray" + at_depth(2), kGrey2);
    reads_what_convert_wrote("grey_rose_2_shades", "rose: -colorspace Gray" + at_depth(1), kGrey1);
    // Widths that leave the last byte of a row part used, and every shade
    // each depth has.
    for (const int depth : {8, 4, 2, 1}) {
        const FileKind& kind = depth == 8 ? kGrey8 : depth == 4 ? kGrey4 : depth == 2 ? kGrey2 : kGrey1;
        const std::string bits = std::to_string(depth);
        reads_what_convert_wrote("grey_plasma_" + bits,
                                 "-size 333x211 -seed 3 plasma:fractal -colorspace Gray" + at_depth(depth), kind);
        reads_what_convert_wrote("grey_ramp_" + bits, "-size 37x301 gradient:white-black" + at_depth(depth), kind);
    }
    reads_what_convert_wrote("grey_one_row", "-size 8192x1 gradient:black-white" + at_depth(8), kGrey8);
    reads_what_convert_wrote("grey_one_column", "-size 1x8192 gradient:black-white" + at_depth(1), kGrey1);

    // The kinds convert picks by itself: for a grey photograph, for a
    // picture in black and white, and for a screenshot of this program
    // before anything is drawn in colour. Four pictures in screenshots/ are
    // of these.
    reads_what_convert_wrote("grey_left_to_convert", "rose: -colorspace Gray", kGrey8);
    reads_what_convert_wrote("grey_black_and_white", "rose: -monochrome", kGrey1);
    reads_what_convert_wrote("grey_checks", "-size 127x65 pattern:checkerboard", kGrey4);

    // With alpha: the same throughout, a fade to nothing, and a hole.
    const std::string with_alpha = " -define png:color-type=4 -define png:bit-depth=8";
    reads_what_convert_wrote("grey_alpha_rose",
                             "rose: -colorspace Gray -alpha set -channel A -evaluate set 50% +channel" + with_alpha,
                             kGreyWithAlpha);
    reads_what_convert_wrote("grey_alpha_fade", "-size 64x64 gradient:'#ffffffff'-'#00000000' -depth 8" + with_alpha,
                             kGreyWithAlpha);
    reads_what_convert_wrote("grey_alpha_tall_fade", "-size 3x1000 gradient:'#000000ff'-'#ffffff00' -depth 8" + with_alpha,
                             kGreyWithAlpha);
    reads_what_convert_wrote("grey_alpha_hole", "rose: -colorspace Gray -fuzz 10% -transparent 'gray(100)'" + with_alpha,
                             kGreyWithAlpha);
    reads_what_convert_wrote("grey_alpha_left_to_convert",
                             "-size 20x20 xc:white -fill black -draw 'rectangle 2,2 10,10' -transparent white",
                             kGreyWithAlpha);

    // The ways of compressing, and a row filter chosen for each row.
    reads_what_convert_wrote("grey_level_0", "rose: -colorspace Gray -define png:compression-level=0" + at_depth(8), kGrey8);
    reads_what_convert_wrote("grey_strategy_2", "rose: -colorspace Gray -define png:compression-strategy=2" + at_depth(8),
                             kGrey8);
    reads_what_convert_wrote("grey_strategy_4", "rose: -colorspace Gray -define png:compression-strategy=4" + at_depth(4),
                             kGrey4);
    reads_what_convert_wrote("grey_filtered", "rose: -colorspace Gray -quality 96" + at_depth(8), kGrey8);
    reads_what_convert_wrote("grey_filtered_16_shades", "rose: -colorspace Gray -quality 96" + at_depth(4), kGrey4);
    reads_what_convert_wrote("grey_filtered_2_shades", "rose: -colorspace Gray -quality 96" + at_depth(1), kGrey1);
    reads_what_convert_wrote("grey_alpha_filtered",
                             "rose: -colorspace Gray -alpha set -channel A -evaluate set 50% +channel -quality 96" +
                                 with_alpha,
                             kGreyWithAlpha);
}

// The other kinds of PNG, which the reader does not take yet.
static void other_kinds_from_convert() {
    struct Kind {
        const char* name;
        const char* arguments;
        const char* called;
    };
    const Kind kinds[] = {
        {"deep", "rose: PNG64:", "16-bit RGBA"},
        {"rgb_deep", "rose: PNG48:", "16-bit RGB"},
        {"grey_deep", "rose: -colorspace Gray -define png:color-type=0 -define png:bit-depth=16 PNG:", "16-bit greyscale"},
        {"grey_interlaced", "rose: -colorspace Gray -interlace PNG -define png:color-type=0 -define png:bit-depth=8 PNG:",
         "8-bit greyscale, interlaced"},
        {"interlaced", "rose: -interlace PNG PNG32:", "8-bit RGBA, interlaced"},
        {"rgb_interlaced", "rose: -interlace PNG PNG24:", "8-bit RGB, interlaced"},
        {"palette_interlaced", "rose: -interlace PNG PNG8:", "8-bit palette, interlaced"},
        {"rgb_marked", "rose: -fuzz 10% -transparent '#30201B' PNG24:",
         "8-bit RGB with one colour marked as transparent"},
        {"grey_marked", "rose: -colorspace Gray -depth 8 -transparent 'gray(100)' PNG:",
         "8-bit greyscale with one colour marked as transparent"},
    };
    for (const Kind& kind : kinds) {
        const std::string png = (work / (std::string("kind_") + kind.name + ".png")).string();
        const std::string destination = std::string(kind.arguments) + png;
        const std::size_t format = destination.rfind(' ') + 1;
        CHECK(convert_runs(destination.substr(0, format) + shell_quoted(destination.substr(format))));

        Canvas canvas(2, 2);
        std::string error;
        CHECK(!minipaint::load_png(png, canvas, error));
        const bool marked = std::string(kind.name).find("_marked") != std::string::npos;
        const char* why = marked ? ", which cannot be opened yet"
                                 : ", and so far only pictures of 8 bits or fewer that are not interlaced can be opened";
        CHECK(error == "cannot open " + png + ": the picture is " + kind.called + why);
        CHECK(canvas.width() == 2 && canvas.height() == 2);
    }
}

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: test_png_convert <convert program> <work folder>\n");
        return 2;
    }
    convert_program = argv[1];
    work = argv[2];
    std::filesystem::remove_all(work);
    std::filesystem::create_directories(work);

    new_canvas();
    wiped_canvas();
    drawing();
    small_sizes();
    every_channel_value();
    noise();
    smooth();
    patterns();
    large();
    longest_sides();
    pictures_from_convert();
    compression_settings_of_convert();
    pictures_without_alpha_from_convert();
    palette_pictures_from_convert();
    greyscale_pictures_from_convert();
    other_kinds_from_convert();
    return check_result();
}
