#include <algorithm>
#include <cstdlib>

#include "check.h"
#include "core/canvas.h"
#include "core/draw.h"
#include "core/tools.h"

using minipaint::Canvas;
using minipaint::Colour;
using minipaint::kBlack;
using minipaint::kWhite;
using minipaint::Pencil;

static int count_not_white(const Canvas& canvas) {
    int count = 0;
    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            if (canvas.get(x, y) != kWhite) {
                ++count;
            }
        }
    }
    return count;
}

// True when the black pixels are exactly one unbroken line from one point to the other:
// one pixel per step along the longer axis, each next to the one before, and no others.
static bool is_unbroken_line(const Canvas& canvas, int x0, int y0, int x1, int y1) {
    const int dx = std::abs(x1 - x0);
    const int dy = std::abs(y1 - y0);
    const bool along_x = dx >= dy;
    const int steps = std::max(dx, dy);
    if (count_not_white(canvas) != steps + 1) {
        return false;
    }
    if (canvas.get(x0, y0) != kBlack || canvas.get(x1, y1) != kBlack) {
        return false;
    }

    int previous = along_x ? y0 : x0;
    for (int i = 0; i <= steps; ++i) {
        const int major = along_x ? x0 + (x1 > x0 ? i : -i) : y0 + (y1 > y0 ? i : -i);
        int found = 0;
        int minor = 0;
        for (int candidate = previous - 1; candidate <= previous + 1; ++candidate) {
            const Colour pixel = along_x ? canvas.get(major, candidate) : canvas.get(candidate, major);
            if (pixel == kBlack) {
                ++found;
                minor = candidate;
            }
        }
        if (found != 1) {
            return false;
        }
        previous = minor;
    }
    return previous == (along_x ? y1 : x1);
}

static void lines_are_unbroken_in_every_direction() {
    const int ends[][4] = {
        {5, 5, 5, 5},     // a single point
        {2, 7, 60, 7},    // horizontal
        {7, 2, 7, 60},    // vertical
        {3, 3, 50, 50},   // exact diagonal
        {50, 3, 3, 50},   // the other diagonal
        {1, 1, 62, 20},   // shallow
        {1, 1, 20, 62},   // steep
        {62, 20, 1, 1},   // shallow, right to left
        {20, 62, 1, 1},   // steep, bottom to top
        {60, 5, 4, 33},
        {4, 58, 61, 40},
        {0, 0, 63, 63},   // corner to corner
        {10, 10, 11, 40}, // nearly vertical
        {10, 10, 40, 11}, // nearly horizontal
    };
    for (const auto& end : ends) {
        Canvas canvas(64, 64);
        minipaint::draw_line(canvas, end[0], end[1], end[2], end[3], kBlack);
        CHECK(is_unbroken_line(canvas, end[0], end[1], end[2], end[3]));
    }
}

static void line_uses_the_colour_given() {
    Canvas canvas(8, 8);
    const Colour half_red{255, 0, 0, 128};
    minipaint::draw_line(canvas, 1, 1, 6, 1, half_red);
    CHECK(canvas.get(1, 1) == half_red);
    CHECK(canvas.get(6, 1) == half_red);
    CHECK(canvas.get(7, 1) == kWhite);
    CHECK(count_not_white(canvas) == 6);
}

static void line_leaving_the_canvas_is_cut_off() {
    Canvas canvas(10, 10);
    minipaint::draw_line(canvas, -20, 5, 30, 5, kBlack);
    CHECK(count_not_white(canvas) == 10);
    CHECK(canvas.get(0, 5) == kBlack);
    CHECK(canvas.get(9, 5) == kBlack);

    Canvas missed(10, 10);
    minipaint::draw_line(missed, -5, -5, 30, -5, kBlack);
    minipaint::draw_line(missed, 20, 0, 40, 300, kBlack);
    CHECK(count_not_white(missed) == 0);
}

static void pencil_press_marks_one_pixel() {
    Canvas canvas(64, 64);
    Pencil pencil;
    CHECK(!pencil.drawing());
    pencil.press(canvas, 9, 4, kBlack);
    CHECK(pencil.drawing());
    CHECK(canvas.get(9, 4) == kBlack);
    CHECK(count_not_white(canvas) == 1);
    pencil.release();
    CHECK(!pencil.drawing());
}

static void pencil_joins_far_apart_positions() {
    Canvas canvas(64, 64);
    Pencil pencil;
    pencil.press(canvas, 2, 3, kBlack);
    pencil.drag(canvas, 60, 41);
    pencil.release();
    CHECK(is_unbroken_line(canvas, 2, 3, 60, 41));
}

static void pencil_stroke_follows_each_position_in_turn() {
    Canvas canvas(64, 64);
    Pencil pencil;
    pencil.press(canvas, 5, 5, kBlack);
    pencil.drag(canvas, 40, 5);
    pencil.drag(canvas, 40, 30);
    pencil.release();
    // 36 pixels across, then 25 more down from the shared corner.
    CHECK(count_not_white(canvas) == 61);
    CHECK(canvas.get(5, 5) == kBlack);
    CHECK(canvas.get(22, 5) == kBlack);
    CHECK(canvas.get(40, 5) == kBlack);
    CHECK(canvas.get(40, 17) == kBlack);
    CHECK(canvas.get(40, 30) == kBlack);
}

static void pencil_draws_nothing_unless_pressed() {
    Canvas canvas(64, 64);
    Pencil pencil;
    pencil.drag(canvas, 30, 30);
    CHECK(count_not_white(canvas) == 0);

    pencil.press(canvas, 1, 1, kBlack);
    pencil.release();
    pencil.drag(canvas, 30, 30);
    CHECK(count_not_white(canvas) == 1);
}

int main() {
    lines_are_unbroken_in_every_direction();
    line_uses_the_colour_given();
    line_leaving_the_canvas_is_cut_off();
    pencil_press_marks_one_pixel();
    pencil_joins_far_apart_positions();
    pencil_stroke_follows_each_position_in_turn();
    pencil_draws_nothing_unless_pressed();
    return check_result();
}
