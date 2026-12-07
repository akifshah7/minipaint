#include "check.h"
#include "core/canvas.h"
#include "core/colour.h"

using minipaint::Canvas;
using minipaint::Colour;
using minipaint::kTransparent;
using minipaint::kWhite;

static void colour_compares_all_four_channels() {
    const Colour red{255, 0, 0, 255};
    CHECK(red == (Colour{255, 0, 0, 255}));
    CHECK(red != (Colour{254, 0, 0, 255}));
    CHECK(red != (Colour{255, 1, 0, 255}));
    CHECK(red != (Colour{255, 0, 1, 255}));
    CHECK(red != (Colour{255, 0, 0, 254}));
    CHECK(kWhite == (Colour{255, 255, 255, 255}));
    CHECK(kTransparent.a == 0);
}

static void new_canvas_is_640x480_opaque_white() {
    const Canvas canvas;
    CHECK(canvas.width() == 640);
    CHECK(canvas.height() == 480);

    int not_white = 0;
    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            if (canvas.get(x, y) != kWhite) {
                ++not_white;
            }
        }
    }
    CHECK(not_white == 0);
}

static void set_then_get_keeps_colour_and_alpha() {
    Canvas canvas(4, 3);
    const Colour half_blue{10, 20, 200, 128};
    canvas.set(3, 2, half_blue);
    CHECK(canvas.get(3, 2) == half_blue);
    CHECK(canvas.get(2, 2) == kWhite);
    CHECK(canvas.get(3, 1) == kWhite);

    canvas.set(0, 0, kTransparent);
    CHECK(canvas.get(0, 0) == kTransparent);
}

static void outside_the_edges_is_safe() {
    Canvas canvas(4, 3);
    const Colour red{255, 0, 0, 255};
    const int outside[][2] = {{-1, 0}, {0, -1}, {4, 0}, {0, 3}, {4, 3}, {-1, -1}, {1000000, 1}, {1, -1000000}};
    for (const auto& point : outside) {
        CHECK(!canvas.contains(point[0], point[1]));
        CHECK(canvas.get(point[0], point[1]) == kTransparent);
        canvas.set(point[0], point[1], red);
    }

    int changed = 0;
    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            CHECK(canvas.contains(x, y));
            if (canvas.get(x, y) != kWhite) {
                ++changed;
            }
        }
    }
    CHECK(changed == 0);
}

static void size_is_limited() {
    CHECK(Canvas::kMaxSize == 8192);

    const Canvas wide(8193, 1);
    CHECK(wide.width() == 8192);
    CHECK(wide.height() == 1);
    CHECK(wide.get(8191, 0) == kWhite);

    const Canvas tall(1, 1000000);
    CHECK(tall.width() == 1);
    CHECK(tall.height() == 8192);
    CHECK(tall.get(0, 8191) == kWhite);

    const Canvas exact(8192, 2);
    CHECK(exact.width() == 8192);

    const Canvas empty(0, -5);
    CHECK(empty.width() == 1);
    CHECK(empty.height() == 1);
}

static void growing_keeps_the_picture_and_fills_the_new_area() {
    Canvas canvas(4, 3);
    const Colour red{255, 0, 0, 255};
    const Colour fill{0, 0, 255, 128};
    canvas.set(0, 0, red);
    canvas.set(3, 2, red);

    canvas.resize(6, 5, fill);
    CHECK(canvas.width() == 6);
    CHECK(canvas.height() == 5);
    int wrong = 0;
    for (int y = 0; y < 5; ++y) {
        for (int x = 0; x < 6; ++x) {
            Colour expected = fill;
            if (x < 4 && y < 3) {
                expected = ((x == 0 && y == 0) || (x == 3 && y == 2)) ? red : kWhite;
            }
            if (canvas.get(x, y) != expected) {
                ++wrong;
            }
        }
    }
    CHECK(wrong == 0);
    CHECK(canvas.get(6, 0) == kTransparent);
    CHECK(canvas.get(0, 5) == kTransparent);

    // Wider only, and taller only.
    Canvas wide(2, 2);
    wide.set(1, 1, red);
    wide.resize(5, 2, fill);
    CHECK(wide.get(1, 1) == red);
    CHECK(wide.get(0, 1) == kWhite);
    CHECK(wide.get(2, 0) == fill);
    CHECK(wide.get(4, 1) == fill);
    wide.resize(5, 4, kWhite);
    CHECK(wide.get(1, 1) == red);
    CHECK(wide.get(4, 1) == fill);
    CHECK(wide.get(0, 2) == kWhite);
    CHECK(wide.get(4, 3) == kWhite);
}

static void shrinking_crops() {
    Canvas canvas(6, 5);
    const Colour red{255, 0, 0, 255};
    const Colour blue{0, 0, 255, 255};
    canvas.set(1, 1, red);
    canvas.set(5, 4, red);
    canvas.set(2, 4, red);
    canvas.set(5, 1, red);

    canvas.resize(3, 2, blue);
    CHECK(canvas.width() == 3);
    CHECK(canvas.height() == 2);
    CHECK(canvas.get(1, 1) == red);
    CHECK(canvas.get(0, 0) == kWhite);
    CHECK(canvas.get(2, 1) == kWhite);
    CHECK(canvas.get(3, 1) == kTransparent);

    // What was cropped off does not come back.
    canvas.resize(6, 5, blue);
    CHECK(canvas.get(1, 1) == red);
    CHECK(canvas.get(5, 4) == blue);
    CHECK(canvas.get(2, 4) == blue);
    CHECK(canvas.get(5, 1) == blue);

    // One direction grows while the other shrinks.
    canvas.resize(8, 1, kWhite);
    CHECK(canvas.width() == 8);
    CHECK(canvas.height() == 1);
    CHECK(canvas.get(0, 0) == kWhite);
    CHECK(canvas.get(5, 0) == blue);
    CHECK(canvas.get(7, 0) == kWhite);
}

static void resize_keeps_to_the_size_limits() {
    Canvas canvas(4, 3);
    const Colour red{255, 0, 0, 255};
    canvas.set(3, 2, red);

    canvas.resize(4, 3, red);
    CHECK(canvas.get(0, 0) == kWhite);

    canvas.resize(100000, 3, kWhite);
    CHECK(canvas.width() == 8192);
    CHECK(canvas.height() == 3);
    CHECK(canvas.get(3, 2) == red);
    CHECK(canvas.get(8191, 2) == kWhite);

    canvas.resize(2, 100000, kWhite);
    CHECK(canvas.width() == 2);
    CHECK(canvas.height() == 8192);
    CHECK(canvas.get(1, 8191) == kWhite);

    canvas.resize(0, -7, kWhite);
    CHECK(canvas.width() == 1);
    CHECK(canvas.height() == 1);
    CHECK(canvas.get(0, 0) == kWhite);
}

int main() {
    growing_keeps_the_picture_and_fills_the_new_area();
    shrinking_crops();
    resize_keeps_to_the_size_limits();
    colour_compares_all_four_channels();
    new_canvas_is_640x480_opaque_white();
    set_then_get_keeps_colour_and_alpha();
    outside_the_edges_is_safe();
    size_is_limited();
    return check_result();
}
