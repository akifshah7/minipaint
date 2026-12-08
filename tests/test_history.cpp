#include <algorithm>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "check.h"
#include "core/canvas.h"
#include "core/history.h"
#include "core/layers.h"
#include "core/tools.h"

using minipaint::Canvas;
using minipaint::Colour;
using minipaint::History;
using minipaint::kBlack;
using minipaint::kTransparent;
using minipaint::kWhite;
using minipaint::Layers;
using minipaint::Pencil;
using minipaint::Shape;
using minipaint::ShapeTool;
using minipaint::Step;

static const Colour kRed{255, 0, 0, 255};
static const Colour kBlue{0, 0, 255, 255};

// A colour that is different at every position of a canvas up to 256 x 256,
// see-through in places.
static Colour pattern(int x, int y) {
    return Colour{static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y), static_cast<std::uint8_t>(x ^ y),
                  static_cast<std::uint8_t>(255 - (x + y) % 3 * 100)};
}

static Canvas patterned(int width, int height) {
    Canvas canvas(width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            canvas.set(x, y, pattern(x, y));
        }
    }
    return canvas;
}

static bool same_pixels(const Canvas& a, const Canvas& b) {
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

static int count(const Canvas& canvas, Colour colour) {
    int n = 0;
    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            if (canvas.get(x, y) == colour) {
                ++n;
            }
        }
    }
    return n;
}

static void step_sets_pixels_and_puts_them_back() {
    Canvas canvas = patterned(20, 10);
    const Canvas before = canvas;
    Step step;
    CHECK(step.empty());
    step.set(canvas, 3, 4, kRed);
    step.set(canvas, 19, 9, kTransparent);
    CHECK(!step.empty());
    CHECK(canvas.get(3, 4) == kRed);
    CHECK(canvas.get(19, 9) == kTransparent);

    step.undo(canvas);
    CHECK(same_pixels(canvas, before));
}

static void step_ignores_what_changes_nothing() {
    Canvas canvas(20, 10);
    Step step;
    step.set(canvas, 5, 5, kWhite); // already white
    step.set(canvas, -1, 5, kRed);  // outside
    step.set(canvas, 20, 5, kRed);
    step.set(canvas, 5, 10, kRed);
    CHECK(step.empty());
    CHECK(count(canvas, kWhite) == 200);
}

static void step_puts_back_a_pixel_changed_twice() {
    Canvas canvas = patterned(8, 8);
    const Canvas before = canvas;
    Step step;
    step.set(canvas, 2, 2, kRed);
    step.set(canvas, 2, 2, kBlue);
    step.set(canvas, 2, 2, kRed);
    CHECK(canvas.get(2, 2) == kRed);
    step.undo(canvas);
    CHECK(same_pixels(canvas, before));
}

static void history_undoes_the_latest_step_first() {
    Layers layers(20, 10);
    Canvas& canvas = layers.active();
    History history;
    CHECK(history.size() == 0);
    CHECK(!history.undo(layers));

    Step first;
    first.set(canvas, 1, 1, kRed);
    first.set(canvas, 2, 1, kRed);
    history.add(0, first);
    Step second;
    second.set(canvas, 2, 1, kBlue); // over the first
    second.set(canvas, 3, 1, kBlue);
    history.add(0, second);
    CHECK(history.size() == 2);

    CHECK(history.undo(layers));
    CHECK(history.size() == 1);
    CHECK(canvas.get(1, 1) == kRed);
    CHECK(canvas.get(2, 1) == kRed);
    CHECK(canvas.get(3, 1) == kWhite);

    CHECK(history.undo(layers));
    CHECK(history.size() == 0);
    CHECK(count(canvas, kWhite) == 200);

    CHECK(!history.undo(layers));
    CHECK(count(canvas, kWhite) == 200);
}

static void history_does_not_keep_a_step_that_changed_nothing() {
    Layers layers(20, 10);
    Canvas& canvas = layers.active();
    History history;
    Step real;
    real.set(canvas, 1, 1, kRed);
    history.add(0, real);
    Step nothing;
    nothing.set(canvas, 1, 1, kRed);
    history.add(0, nothing);
    CHECK(history.size() == 1);

    CHECK(history.undo(layers));
    CHECK(canvas.get(1, 1) == kWhite);
}

static void history_cleared_undoes_nothing() {
    Layers layers(20, 10);
    Canvas& canvas = layers.active();
    History history;
    Step step;
    step.set(canvas, 1, 1, kRed);
    history.add(0, step);
    history.clear();
    CHECK(history.size() == 0);
    CHECK(!history.undo(layers));
    CHECK(canvas.get(1, 1) == kRed);
}

static void step_is_drawn_again_after_being_undone() {
    Canvas canvas = patterned(40, 30);
    const Canvas before = canvas;
    Step step;
    for (int y = 4; y < 20; ++y) {
        for (int x = 3; x < 33; ++x) {
            step.set(canvas, x, y, (x + y) % 2 == 0 ? kRed : kTransparent);
        }
    }
    step.set(canvas, 10, 10, kBlue); // some of them a second and a third time
    step.set(canvas, 11, 10, kBlue);
    step.set(canvas, 10, 10, kBlack);
    step.set(canvas, 39, 29, kBlue);
    const Canvas after = canvas;

    for (int round = 0; round < 3; ++round) {
        step.undo(canvas);
        CHECK(same_pixels(canvas, before));
        step.redo(canvas);
        CHECK(same_pixels(canvas, after));
    }
}

static void history_redoes_undone_steps_in_the_order_they_were_drawn() {
    Layers layers(20, 10);
    Canvas& canvas = layers.active();
    History history;
    CHECK(history.undone() == 0);
    CHECK(!history.redo(layers));

    Step first;
    first.set(canvas, 1, 1, kRed);
    first.set(canvas, 2, 1, kRed);
    history.add(0, first);
    Step second;
    second.set(canvas, 2, 1, kBlue); // over the first
    second.set(canvas, 3, 1, kBlue);
    history.add(0, second);
    const Canvas both = canvas;
    CHECK(!history.redo(layers)); // nothing undone yet
    CHECK(same_pixels(canvas, both));

    CHECK(history.undo(layers));
    CHECK(history.undo(layers));
    CHECK(history.size() == 0);
    CHECK(history.undone() == 2);
    CHECK(count(canvas, kWhite) == 200);

    CHECK(history.redo(layers));
    CHECK(history.size() == 1);
    CHECK(history.undone() == 1);
    CHECK(canvas.get(1, 1) == kRed);
    CHECK(canvas.get(2, 1) == kRed);
    CHECK(canvas.get(3, 1) == kWhite);

    CHECK(history.redo(layers));
    CHECK(history.size() == 2);
    CHECK(history.undone() == 0);
    CHECK(same_pixels(canvas, both));
    CHECK(!history.redo(layers));
    CHECK(same_pixels(canvas, both));
}

static void history_forgets_undone_steps_when_one_is_added() {
    Layers layers(20, 10);
    Canvas& canvas = layers.active();
    History history;
    Step first;
    first.set(canvas, 1, 1, kRed);
    history.add(0, first);
    Step second;
    second.set(canvas, 2, 1, kRed);
    history.add(0, second);
    history.undo(layers);
    CHECK(history.undone() == 1);

    // A step that changed nothing is not added, and forgets nothing.
    Step nothing;
    nothing.set(canvas, 1, 1, kRed);
    history.add(0, nothing);
    CHECK(history.size() == 1);
    CHECK(history.undone() == 1);

    Step third;
    third.set(canvas, 3, 1, kBlue);
    history.add(0, third);
    CHECK(history.size() == 2);
    CHECK(history.undone() == 0);
    CHECK(!history.redo(layers));
    CHECK(canvas.get(2, 1) == kWhite);
    CHECK(canvas.get(3, 1) == kBlue);
}

static void history_cleared_redoes_nothing() {
    Layers layers(20, 10);
    Canvas& canvas = layers.active();
    History history;
    Step step;
    step.set(canvas, 1, 1, kRed);
    history.add(0, step);
    history.undo(layers);
    history.clear();
    CHECK(history.undone() == 0);
    CHECK(!history.redo(layers));
    CHECK(canvas.get(1, 1) == kWhite);
}

static void resize_step_puts_back_the_size_and_the_cropped_pixels() {
    const int sizes[][2] = {{20, 10}, {64, 10}, {20, 48}, {100, 80}, {100, 10}, {20, 80}, {1, 1}};
    for (const auto& size : sizes) {
        Canvas canvas = patterned(64, 48);
        const Canvas before = canvas;
        Step step;
        step.resize(canvas, size[0], size[1], kBlue);
        CHECK(!step.empty());
        CHECK(canvas.width() == size[0]);
        CHECK(canvas.height() == size[1]);
        // What Canvas::resize alone makes of it.
        Canvas expected = before;
        expected.resize(size[0], size[1], kBlue);
        CHECK(same_pixels(canvas, expected));

        for (int round = 0; round < 2; ++round) {
            step.undo(canvas);
            CHECK(same_pixels(canvas, before));
            step.redo(canvas);
            CHECK(same_pixels(canvas, expected));
        }
    }
}

static void resize_step_to_the_same_size_is_empty() {
    Canvas canvas = patterned(64, 48);
    const Canvas before = canvas;
    Step step;
    step.resize(canvas, 64, 48, kBlue);
    CHECK(step.empty());
    CHECK(same_pixels(canvas, before));
}

static void resize_step_holds_sizes_to_the_limits() {
    Canvas canvas = patterned(64, 48);
    const Canvas before = canvas;
    Step step;
    step.resize(canvas, 0, -5, kBlue);
    CHECK(canvas.width() == 1);
    CHECK(canvas.height() == 1);
    step.undo(canvas);
    CHECK(same_pixels(canvas, before));

    Canvas one(1, 1);
    Step same;
    same.resize(one, -3, 0, kBlue); // held to 1 x 1, which it is already
    CHECK(same.empty());

    Canvas strip = patterned(64, 2);
    const Canvas strip_before = strip;
    Step wide;
    wide.resize(strip, Canvas::kMaxSize + 100, 1, kBlue);
    CHECK(strip.width() == Canvas::kMaxSize);
    CHECK(strip.height() == 1);
    CHECK(strip.get(Canvas::kMaxSize - 1, 0) == kBlue);
    wide.undo(strip);
    CHECK(same_pixels(strip, strip_before));
}

static void history_goes_through_resizes_and_drawing_in_turn() {
    Layers layers(64, 48);
    Canvas& canvas = layers.active();
    canvas = patterned(64, 48);
    const Canvas at_start = canvas;
    History history;

    Step first;
    first.set(canvas, 60, 40, kRed); // will be cropped off
    first.set(canvas, 5, 5, kRed);
    history.add(0, first);
    const Canvas drawn = canvas;
    history.resize(layers, 30, 20, kBlue);
    const Canvas shrunk = canvas;
    Step second;
    second.set(canvas, 29, 19, kBlack);
    second.set(canvas, 60, 40, kBlack); // off the canvas now: nothing
    history.add(0, second);
    history.resize(layers, 80, 60, kTransparent);
    history.resize(layers, 80, 60, kRed); // the size it has: nothing
    Step third;
    third.set(canvas, 60, 40, kBlack); // in the new area
    history.add(0, third);
    const Canvas at_end = canvas;
    CHECK(history.size() == 5);
    CHECK(canvas.get(70, 50) == kTransparent);

    CHECK(history.undo(layers));
    CHECK(history.undo(layers));
    CHECK(history.undo(layers));
    CHECK(same_pixels(canvas, shrunk));
    CHECK(history.undo(layers));
    CHECK(same_pixels(canvas, drawn));
    CHECK(history.undo(layers));
    CHECK(same_pixels(canvas, at_start));

    while (history.redo(layers)) {
    }
    CHECK(history.size() == 5);
    CHECK(same_pixels(canvas, at_end));
}

static void pencil_hands_back_its_stroke() {
    Canvas canvas = patterned(64, 48);
    const Canvas before = canvas;
    Pencil pencil;
    pencil.press(canvas, 5, 5, kRed);
    pencil.drag(canvas, 40, 5);
    pencil.drag(canvas, 40, 30);
    pencil.drag(canvas, 10, 2); // back across the first leg
    Step stroke = pencil.release();
    CHECK(!stroke.empty());
    CHECK(canvas.get(5, 5) == kRed);
    CHECK(canvas.get(40, 30) == kRed);
    CHECK(!same_pixels(canvas, before));
    const Canvas after = canvas;

    stroke.undo(canvas);
    CHECK(same_pixels(canvas, before));
    stroke.redo(canvas);
    CHECK(same_pixels(canvas, after));
}

static void pencil_stroke_off_the_canvas_is_put_back() {
    Canvas canvas = patterned(64, 48);
    const Canvas before = canvas;
    Pencil pencil;
    pencil.press(canvas, 60, 40, kBlack);
    pencil.drag(canvas, 500, 300);
    pencil.drag(canvas, 500, 20);
    pencil.drag(canvas, -30, 20); // back in at the right edge and out at the left
    Step stroke = pencil.release();
    CHECK(canvas.get(63, 42) == kBlack);
    CHECK(canvas.get(63, 20) == kBlack);
    CHECK(canvas.get(0, 20) == kBlack);

    stroke.undo(canvas);
    CHECK(same_pixels(canvas, before));
}

static void pencil_starts_each_stroke_afresh() {
    Canvas canvas(64, 48);
    Pencil pencil;
    pencil.press(canvas, 5, 5, kBlack);
    pencil.drag(canvas, 20, 5);
    Step first = pencil.release();
    CHECK(pencil.release().empty()); // nothing drawn since

    pencil.press(canvas, 5, 9, kBlack);
    pencil.drag(canvas, 20, 9);
    Step second = pencil.release();

    // The second stroke takes back only its own pixels.
    second.undo(canvas);
    CHECK(count(canvas, kBlack) == 16);
    CHECK(canvas.get(5, 5) == kBlack);
    CHECK(canvas.get(20, 5) == kBlack);
    first.undo(canvas);
    CHECK(count(canvas, kBlack) == 0);
}

static void pencil_stroke_that_changes_nothing_is_empty() {
    Canvas canvas(64, 48);
    Pencil pencil;
    pencil.press(canvas, 5, 5, kWhite);
    pencil.drag(canvas, 30, 30);
    CHECK(pencil.release().empty());
}

static void step_puts_back_pixels_set_in_any_order() {
    // Along a row in both directions, with gaps, down a column, and a block
    // row by row: however the pixels fall into runs, each gets its own colour back.
    Canvas canvas = patterned(40, 30);
    const Canvas before = canvas;
    Step step;
    for (int x = 5; x <= 30; ++x) {
        step.set(canvas, x, 3, kRed);
    }
    for (int x = 30; x >= 5; --x) {
        step.set(canvas, x, 5, kRed);
    }
    canvas.set(12, 7, kRed); // already red when the step gets there
    for (int x = 5; x <= 30; ++x) {
        step.set(canvas, x, 7, kRed);
    }
    for (int y = 0; y < 30; ++y) {
        step.set(canvas, 35, y, kBlue);
    }
    for (int y = 10; y < 25; ++y) {
        for (int x = 0; x < 40; ++x) { // the whole width: one row's end meets the next row's start
            step.set(canvas, x, y, kBlue);
        }
    }
    step.set(canvas, 0, 25, kBlue);
    step.set(canvas, 39, 9, kBlue);
    CHECK(count(canvas, kBlue) == 40 * 15 + 15 + 2);

    step.undo(canvas);
    Canvas expected = before;
    expected.set(12, 7, kRed);
    CHECK(same_pixels(canvas, expected));
}

static void shape_hands_back_what_it_drew() {
    const Shape shapes[] = {Shape::Line, Shape::Rectangle, Shape::FilledRectangle, Shape::Ellipse,
                            Shape::FilledEllipse};
    for (const Shape shape : shapes) {
        // Inside the canvas, then reaching out of it to the right and below.
        const int ends[2][4] = {{10, 8, 50, 40}, {30, 20, 90, 70}};
        for (const auto& end : ends) {
            Canvas canvas = patterned(64, 48);
            const Canvas before = canvas;
            ShapeTool tool;
            tool.press(shape, end[0], end[1], kRed);
            tool.drag(end[2], end[3]);
            Step drawn = tool.release(canvas);
            CHECK(!drawn.empty());
            CHECK(count(canvas, kRed) > 30);

            const Canvas after = canvas;
            drawn.undo(canvas);
            CHECK(same_pixels(canvas, before));
            drawn.redo(canvas);
            CHECK(same_pixels(canvas, after));
        }
    }
}

static void shape_that_draws_nothing_hands_back_an_empty_step() {
    Canvas canvas(64, 48);
    ShapeTool tool;
    CHECK(tool.release(canvas).empty()); // not pressed

    tool.press(Shape::FilledRectangle, 5, 5, kWhite);
    tool.drag(40, 30);
    CHECK(tool.release(canvas).empty()); // white on white

    tool.press(Shape::Rectangle, 100, 100, kRed);
    tool.drag(200, 200);
    CHECK(tool.release(canvas).empty()); // all of it off the canvas
    CHECK(count(canvas, kWhite) == 64 * 48);
}

static void run_is_set_and_put_back() {
    const Canvas before = patterned(40, 30);
    Canvas canvas = before;
    Step step;
    step.set_run(canvas, 5, 7, 20, kRed);
    CHECK(!step.empty());
    CHECK(count(canvas, kRed) == 20);
    CHECK(canvas.get(4, 7) == pattern(4, 7));
    CHECK(canvas.get(5, 7) == kRed);
    CHECK(canvas.get(24, 7) == kRed);
    CHECK(canvas.get(25, 7) == pattern(25, 7));
    const Canvas after = canvas;

    step.undo(canvas);
    CHECK(same_pixels(canvas, before));
    step.redo(canvas);
    CHECK(same_pixels(canvas, after));
    step.undo(canvas);
    CHECK(same_pixels(canvas, before));
}

static void run_is_cut_off_at_the_canvas_edges() {
    Canvas canvas(40, 30);
    Step step;
    step.set_run(canvas, -10, 3, 15, kRed);   // columns 0..4
    step.set_run(canvas, 35, 4, 15, kRed);    // columns 35..39
    step.set_run(canvas, -10, 5, 100, kRed);  // the whole row
    step.set_run(canvas, -2000000000, 6, INT_MAX, kRed); // ends at column 147483646, far to the right
    step.set_run(canvas, 39, 7, INT_MAX, kRed);          // one pixel, with a length that would overflow
    CHECK(count(canvas, kRed) == 5 + 5 + 40 + 40 + 1);
    CHECK(canvas.get(4, 3) == kRed);
    CHECK(canvas.get(5, 3) == kWhite);
    CHECK(canvas.get(34, 4) == kWhite);
    CHECK(canvas.get(39, 7) == kRed);

    // Nothing of these is on the canvas.
    Step off;
    off.set_run(canvas, 0, -1, 40, kBlue);
    off.set_run(canvas, 0, 30, 40, kBlue);
    off.set_run(canvas, 40, 3, 5, kBlue);
    off.set_run(canvas, -5, 3, 5, kBlue);
    off.set_run(canvas, -2000000000, 3, 1999999999, kBlue);
    off.set_run(canvas, 10, 3, 0, kBlue);
    off.set_run(canvas, 10, 3, -7, kBlue);
    off.set_run(canvas, INT_MAX, INT_MAX, INT_MAX, kBlue);
    off.set_run(canvas, INT_MIN, INT_MIN, INT_MIN, kBlue);
    CHECK(off.empty());
    CHECK(count(canvas, kBlue) == 0);

    step.undo(canvas);
    CHECK(count(canvas, kWhite) == 40 * 30);
}

static void run_that_changes_nothing_is_empty() {
    Canvas canvas(40, 30);
    Step step;
    step.set_run(canvas, 0, 0, 40, kWhite);
    step.set_run(canvas, 10, 10, 3, kWhite);
    CHECK(step.empty());
    CHECK(step.colours_held() == 0);

    // Only the pixels that change are kept.
    canvas.set(12, 10, kBlue);
    step.set_run(canvas, 0, 10, 40, kWhite);
    CHECK(!step.empty());
    CHECK(step.colours_held() == 1);
    step.undo(canvas);
    CHECK(canvas.get(12, 10) == kBlue);
    CHECK(count(canvas, kWhite) == 40 * 30 - 1);
}

// The point of a run: a stretch of one colour is kept as that one colour,
// however long it is, and still comes back right.
static void flat_stretches_take_one_colour_each() {
    Canvas canvas(200, 10);
    Step flat;
    for (int y = 0; y < 10; ++y) {
        flat.set_run(canvas, 0, y, 200, kRed);
    }
    CHECK(count(canvas, kRed) == 2000);
    CHECK(flat.colours_held() == 10);
    flat.undo(canvas);
    CHECK(count(canvas, kWhite) == 2000);
    CHECK(flat.colours_held() == 10);
    flat.redo(canvas);
    CHECK(count(canvas, kRed) == 2000);
    flat.undo(canvas);

    // A row of long and short stretches, some of them the new colour already:
    // 50 white, 1 black, 2 white, 3 blue, 30 red, 4 black, 110 white.
    const auto draw = [](Canvas& on) {
        on.set(50, 4, kBlack);
        for (int x = 53; x < 56; ++x) on.set(x, 4, kBlue);
        for (int x = 56; x < 86; ++x) on.set(x, 4, kRed);
        for (int x = 86; x < 90; ++x) on.set(x, 4, kBlack);
    };
    draw(canvas);
    const Canvas before = canvas;
    Step mixed;
    mixed.set_run(canvas, 0, 4, 200, kRed);
    CHECK(count(canvas, kRed) == 200);
    // One each for the 50, the 4 and the 110; one a pixel for the 1, the 2 and the 3; none for the red.
    CHECK(mixed.colours_held() == 3 + 6);
    const Canvas after = canvas;
    mixed.undo(canvas);
    CHECK(same_pixels(canvas, before));
    mixed.redo(canvas);
    CHECK(same_pixels(canvas, after));
    mixed.undo(canvas);
    CHECK(same_pixels(canvas, before));

    // Pixel by pixel, the same change holds a colour for every pixel.
    Step slow;
    for (int x = 0; x < 200; ++x) {
        slow.set(canvas, x, 4, kRed);
    }
    CHECK(same_pixels(canvas, after));
    CHECK(slow.colours_held() == 170);
    slow.undo(canvas);
    CHECK(same_pixels(canvas, before));
}

static void run_and_single_pixels_over_each_other_are_put_back() {
    const Canvas before(60, 5);
    Canvas canvas = before;
    Step step;
    step.set_run(canvas, 0, 2, 60, kRed);  // flat: kept as one colour
    step.set(canvas, 30, 2, kBlue);        // a pixel of it changed again
    step.set(canvas, 31, 2, kBlue);
    step.set_run(canvas, 20, 2, 20, kBlack); // over both, in three stretches
    step.set(canvas, 60, 2, kBlue);        // off the canvas
    step.set(canvas, 59, 2, kBlue);        // the run's last pixel
    step.set_run(canvas, 0, 2, 60, kRed);  // and back to all red
    const Canvas after = canvas;
    CHECK(count(after, kRed) == 60);
    for (int round = 0; round < 3; ++round) {
        step.undo(canvas);
        CHECK(same_pixels(canvas, before));
        step.redo(canvas);
        CHECK(same_pixels(canvas, after));
    }
}

static void stretch_is_found_and_set() {
    Canvas canvas(50, 6);
    canvas.set(30, 2, kBlack);
    const Canvas before = canvas;
    Step step;
    // From column 10 up to the black pixel.
    CHECK(step.set_stretch(canvas, 10, 2, kRed) == 20);
    CHECK(count(canvas, kRed) == 20);
    CHECK(canvas.get(9, 2) == kWhite);
    CHECK(canvas.get(10, 2) == kRed);
    CHECK(canvas.get(29, 2) == kRed);
    CHECK(canvas.get(30, 2) == kBlack);
    CHECK(step.colours_held() == 1);
    // The black pixel alone, and then from after it to the edge of the canvas.
    CHECK(step.set_stretch(canvas, 30, 2, kBlue) == 1);
    CHECK(step.set_stretch(canvas, 31, 2, kBlue) == 19);
    CHECK(count(canvas, kBlue) == 20);
    CHECK(canvas.get(49, 2) == kBlue);
    CHECK(canvas.get(0, 3) == kWhite);
    // The last pixel of a row is a stretch of one.
    CHECK(step.set_stretch(canvas, 49, 5, kRed) == 1);
    const Canvas after = canvas;

    // A stretch that already has the colour is measured and left alone.
    Step same;
    CHECK(same.set_stretch(canvas, 0, 0, kWhite) == 50);
    CHECK(same.set_stretch(canvas, 12, 2, kRed) == 18);
    CHECK(same.empty());
    // And outside the canvas there is none.
    CHECK(same.set_stretch(canvas, -1, 0, kRed) == 0);
    CHECK(same.set_stretch(canvas, 50, 0, kRed) == 0);
    CHECK(same.set_stretch(canvas, 0, -1, kRed) == 0);
    CHECK(same.set_stretch(canvas, 0, 6, kRed) == 0);
    CHECK(same.empty());
    CHECK(same_pixels(canvas, after));

    step.undo(canvas);
    CHECK(same_pixels(canvas, before));
    step.redo(canvas);
    CHECK(same_pixels(canvas, after));
}

// Numbers that look random and are the same on every run.
struct Dice {
    std::uint32_t state;
    int below(int limit) {
        state = state * 1664525u + 1013904223u;
        return static_cast<int>((state >> 8) % static_cast<std::uint32_t>(limit));
    }
};

// Steps made of runs, stretches and single pixels in any order, over pictures
// with flat parts and busy parts, against the same changes made with nothing
// but single pixels: the canvas, undo, redo and empty all come out the same.
static void runs_and_stretches_do_what_single_pixels_do() {
    const Colour colours[4] = {kWhite, kBlack, kBlue, {255, 255, 255, 128}};
    Dice dice{7};
    long held_by_runs = 0;
    long held_by_pixels = 0;
    for (int round = 0; round < 2000; ++round) {
        const int width = 1 + dice.below(round % 4 == 0 ? 5 : 70);
        const int height = 1 + dice.below(8);
        // Out of 100 pixels, how many differ from the one before: flat pictures to busy ones.
        const int busy = dice.below(4) == 0 ? 60 : dice.below(12);
        Canvas picture(width, height);
        Colour colour = colours[0];
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                if (dice.below(100) < busy) {
                    colour = colours[dice.below(4)];
                }
                picture.set(x, y, colour);
            }
        }

        Canvas canvas = picture;
        Canvas expected = picture;
        Step step;
        Step pixels;
        const int changes = 1 + dice.below(12);
        for (int change = 0; change < changes; ++change) {
            const Colour to = colours[dice.below(4)];
            const int x = dice.below(width + 6) - 3;
            const int y = dice.below(height + 2) - 1;
            const int kind = dice.below(3);
            if (kind == 0) {
                step.set(canvas, x, y, to);
                pixels.set(expected, x, y, to);
            } else if (kind == 1) {
                const int length = dice.below(width + 8) - 2;
                step.set_run(canvas, x, y, length, to);
                for (int i = 0; i < length; ++i) {
                    pixels.set(expected, x + i, y, to);
                }
            } else {
                int length = 0;
                if (expected.contains(x, y)) {
                    const Colour old = expected.get(x, y);
                    while (x + length < width && expected.get(x + length, y) == old) {
                        ++length;
                    }
                }
                CHECK(step.set_stretch(canvas, x, y, to) == length);
                for (int i = 0; i < length; ++i) {
                    pixels.set(expected, x + i, y, to);
                }
            }
        }
        const bool same = same_pixels(canvas, expected);
        CHECK(same);
        CHECK(step.empty() == pixels.empty());
        CHECK(step.colours_held() <= pixels.colours_held());
        held_by_runs += static_cast<long>(step.colours_held());
        held_by_pixels += static_cast<long>(pixels.colours_held());
        for (int again = 0; again < 2; ++again) {
            step.undo(canvas);
            CHECK(same_pixels(canvas, picture));
            step.redo(canvas);
            CHECK(same_pixels(canvas, expected));
        }
        if (!same) {
            break;
        }
    }
    // Enough of the pictures were flat for the runs to have paid off.
    CHECK(held_by_pixels > 20000);
    CHECK(2 * held_by_runs < held_by_pixels);
}

// A step that sets ten pixels of one row, with a gap after each, so that it
// takes the same memory whichever row it is.
static Step dots(Canvas& canvas, int row, Colour colour) {
    Step step;
    for (int x = 0; x < 20; x += 2) {
        step.set(canvas, x, row, colour);
    }
    return step;
}

// What one such step takes in a history.
static std::size_t bytes_of_dots() {
    Layers layers(20, 10);
    History history;
    history.add(0, dots(layers.active(), 0, kRed));
    return history.bytes();
}

static void history_counts_the_memory_its_steps_take() {
    CHECK(History::kDefaultLimit == std::size_t{256} * 1024 * 1024);
    Layers layers(20, 10);
    Canvas& canvas = layers.active();
    History history;
    CHECK(history.bytes() == 0);

    // Ten colours of four bytes at the least, and the same for the same step.
    const std::size_t each = bytes_of_dots();
    CHECK(each >= 10 * sizeof(Colour));
    history.add(0, dots(canvas, 0, kRed));
    history.add(0, dots(canvas, 1, kRed));
    CHECK(history.bytes() == 2 * each);

    // A step takes at least its colours, four bytes each.
    Step busy;
    for (int x = 0; x < 20; ++x) {
        busy.set(canvas, x, 2, pattern(x, 2));
    }
    CHECK(busy.bytes() >= 20 * sizeof(Colour));
    const std::size_t held = busy.bytes();
    history.add(0, std::move(busy));
    CHECK(history.bytes() >= 2 * each + held);
    history.add(0, dots(canvas, 3, kRed));
    CHECK(history.bytes() >= 3 * each + held);

    // Only the steps that can be undone are counted, and a step counts the
    // same again once it is redone.
    const std::size_t all = history.bytes();
    CHECK(history.undo(layers));
    CHECK(history.undo(layers));
    CHECK(history.bytes() == 2 * each);
    CHECK(history.redo(layers));
    CHECK(history.redo(layers));
    CHECK(history.bytes() == all);
    history.clear();
    CHECK(history.bytes() == 0);
}

static void history_forgets_the_oldest_steps_over_its_limit() {
    const std::size_t each = bytes_of_dots();
    // Room for exactly three, and one byte short of it.
    for (const bool exact : {true, false}) {
        const std::size_t kept = exact ? 3 : 2;
        Layers layers(20, 10);
        Canvas& canvas = layers.active();
        History history(exact ? 3 * each : 3 * each - 1);
        for (int row = 0; row < 5; ++row) {
            CHECK(history.add(0, dots(canvas, row, kRed)));
            CHECK(history.size() == std::min<std::size_t>(static_cast<std::size_t>(row) + 1, kept));
            CHECK(history.bytes() <= 3 * each);
        }
        CHECK(history.bytes() == kept * each);
        CHECK(count(canvas, kRed) == 50);

        // The steps that are left are the latest ones, and what the
        // forgotten ones drew stays.
        for (std::size_t i = 0; i < kept; ++i) {
            CHECK(history.undo(layers));
        }
        CHECK(!history.undo(layers));
        CHECK(count(canvas, kRed) == 10 * (5 - static_cast<int>(kept)));
        CHECK(canvas.get(0, 0) == kRed);
        CHECK(canvas.get(0, 4) == kWhite);
        for (std::size_t i = 0; i < kept; ++i) {
            CHECK(history.redo(layers));
        }
        CHECK(!history.redo(layers));
        CHECK(count(canvas, kRed) == 50);
    }
}

static void history_always_keeps_the_latest_step() {
    Layers layers(20, 10);
    Canvas& canvas = layers.active();
    History history(1); // too little for any step
    for (int row = 0; row < 3; ++row) {
        CHECK(history.add(0, dots(canvas, row, kRed)));
        CHECK(history.size() == 1);
    }
    CHECK(history.bytes() == bytes_of_dots());
    CHECK(history.undo(layers));
    CHECK(!history.undo(layers));
    CHECK(count(canvas, kRed) == 20);
    CHECK(canvas.get(0, 2) == kWhite);
    CHECK(history.redo(layers));
    CHECK(count(canvas, kRed) == 30);
}

// A step that gives every pixel of rows 10 to 29 of a 40 x 30 canvas a
// colour of its own.
static Step blot(Canvas& canvas) {
    Step step;
    for (int y = 10; y < 30; ++y) {
        for (int x = 0; x < 40; ++x) {
            step.set(canvas, x, y, pattern(x, y));
        }
    }
    return step;
}

static void a_large_step_pushes_out_as_many_as_it_takes() {
    const std::size_t each = bytes_of_dots();
    std::size_t large = 0;
    {
        Layers layers(40, 30);
        History history;
        history.add(0, blot(layers.active()));
        large = history.bytes();
    }
    CHECK(large > 3 * each);

    // Room for the large step and one small one, which is room for the four
    // small ones before it.
    Layers layers(40, 30);
    Canvas& canvas = layers.active();
    History history(large + each);
    for (int row = 0; row < 4; ++row) {
        history.add(0, dots(canvas, row, kRed));
    }
    CHECK(history.size() == 4);
    CHECK(history.add(0, blot(canvas)));
    CHECK(history.size() == 2);
    CHECK(history.bytes() == large + each);

    CHECK(history.undo(layers));
    CHECK(canvas.get(5, 20) == kWhite);
    CHECK(history.undo(layers));
    CHECK(canvas.get(0, 3) == kWhite);
    CHECK(!history.undo(layers));
    CHECK(count(canvas, kRed) == 30); // the three small steps that were forgotten
}

static void undoing_and_redoing_forget_nothing() {
    const std::size_t each = bytes_of_dots();
    Layers layers(20, 10);
    Canvas& canvas = layers.active();
    History history(3 * each);
    for (int row = 0; row < 3; ++row) {
        history.add(0, dots(canvas, row, kRed));
    }
    for (int round = 0; round < 3; ++round) {
        CHECK(history.undo(layers));
        CHECK(history.undo(layers));
        CHECK(history.size() == 1);
        CHECK(history.undone() == 2);
        CHECK(history.redo(layers));
        CHECK(history.redo(layers));
        CHECK(history.size() == 3);
        CHECK(history.bytes() == 3 * each);
    }
    // A step added after an undo takes the place of the undone one, and
    // only then is the oldest forgotten.
    CHECK(history.undo(layers));
    history.add(0, dots(canvas, 5, kBlue));
    CHECK(history.size() == 3);
    history.add(0, dots(canvas, 6, kBlue));
    CHECK(history.size() == 3);
    CHECK(history.undo(layers));
    CHECK(history.undo(layers));
    CHECK(history.undo(layers));
    CHECK(!history.undo(layers));
    CHECK(canvas.get(0, 0) == kRed);
    CHECK(canvas.get(0, 1) == kWhite);
}

static void a_deleted_layer_counts_and_is_let_go_with_its_step() {
    const std::size_t each = bytes_of_dots();
    const std::size_t pixels = 20 * 10 * sizeof(Colour);
    {
        // With room for it, the layer is kept beside the steps before it.
        Layers layers(20, 10);
        History history;
        history.add(0, dots(layers.active(), 0, kRed));
        history.add_layer(layers);
        const std::size_t before = history.bytes();
        CHECK(history.delete_layer(layers));
        CHECK(history.bytes() >= before + pixels);
        CHECK(history.size() == 3);
        // Put back, it is the picture's again and no longer counted.
        CHECK(history.undo(layers));
        CHECK(history.bytes() == before);
        CHECK(history.redo(layers));
        CHECK(history.bytes() >= before + pixels);
    }
    {
        // Without room for it, it is the only step kept, and can still be
        // brought back.
        Layers layers(20, 10);
        History history(pixels);
        history.add(0, dots(layers.active(), 0, kRed));
        history.add_layer(layers);
        layers.active().set(3, 3, kBlue);
        CHECK(history.size() == 2);
        CHECK(history.delete_layer(layers));
        CHECK(history.size() == 1);
        CHECK(layers.count() == 1);
        CHECK(history.undo(layers));
        CHECK(layers.count() == 2);
        CHECK(layers.layer(1).get(3, 3) == kBlue);
        CHECK(!history.undo(layers));
        CHECK(history.redo(layers));
        CHECK(layers.count() == 1);

        // The next step lets the deleted layer go for good.
        history.add(0, dots(layers.active(), 1, kRed));
        CHECK(history.size() == 1);
        CHECK(history.bytes() == each);
        CHECK(history.undo(layers));
        CHECK(!history.undo(layers));
        CHECK(layers.count() == 1);
    }
}

static void a_layer_whose_step_is_forgotten_stays() {
    Layers layers(20, 10);
    History history(1); // only the latest step is kept
    history.add_layer(layers);
    history.add(1, dots(layers.active(), 0, kRed));
    history.add_layer(layers);
    CHECK(history.move_layer(layers, -1));
    CHECK(history.size() == 1);
    CHECK(layers.count() == 3);
    CHECK(layers.active_index() == 1);

    // The move is taken back, and the layers before it are there to stay.
    CHECK(history.undo(layers));
    CHECK(layers.active_index() == 2);
    CHECK(!history.undo(layers));
    CHECK(layers.count() == 3);
    CHECK(layers.layer(1).get(0, 0) == kRed);

    // A resize of all three is one step, kept though it is over the limit.
    history.resize(layers, 10, 5, kBlue);
    CHECK(history.size() == 1);
    CHECK(history.bytes() >= 3 * (20 * 10 - 10 * 5) * sizeof(Colour));
    CHECK(history.undo(layers));
    CHECK(layers.width() == 20);
    CHECK(layers.layer(1).get(18, 0) == kRed);
}

int main() {
    step_sets_pixels_and_puts_them_back();
    step_ignores_what_changes_nothing();
    step_puts_back_a_pixel_changed_twice();
    step_puts_back_pixels_set_in_any_order();
    history_undoes_the_latest_step_first();
    history_does_not_keep_a_step_that_changed_nothing();
    history_cleared_undoes_nothing();
    step_is_drawn_again_after_being_undone();
    history_redoes_undone_steps_in_the_order_they_were_drawn();
    history_forgets_undone_steps_when_one_is_added();
    history_cleared_redoes_nothing();
    resize_step_puts_back_the_size_and_the_cropped_pixels();
    resize_step_to_the_same_size_is_empty();
    resize_step_holds_sizes_to_the_limits();
    history_goes_through_resizes_and_drawing_in_turn();
    pencil_hands_back_its_stroke();
    pencil_stroke_off_the_canvas_is_put_back();
    pencil_starts_each_stroke_afresh();
    pencil_stroke_that_changes_nothing_is_empty();
    shape_hands_back_what_it_drew();
    shape_that_draws_nothing_hands_back_an_empty_step();
    run_is_set_and_put_back();
    run_is_cut_off_at_the_canvas_edges();
    run_that_changes_nothing_is_empty();
    flat_stretches_take_one_colour_each();
    run_and_single_pixels_over_each_other_are_put_back();
    stretch_is_found_and_set();
    runs_and_stretches_do_what_single_pixels_do();
    history_counts_the_memory_its_steps_take();
    history_forgets_the_oldest_steps_over_its_limit();
    history_always_keeps_the_latest_step();
    a_large_step_pushes_out_as_many_as_it_takes();
    undoing_and_redoing_forget_nothing();
    a_deleted_layer_counts_and_is_let_go_with_its_step();
    a_layer_whose_step_is_forgotten_stays();
    return check_result();
}
