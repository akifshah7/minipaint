#include <cstdint>

#include "check.h"
#include "core/canvas.h"
#include "core/history.h"
#include "core/tools.h"

using minipaint::Canvas;
using minipaint::Colour;
using minipaint::History;
using minipaint::kBlack;
using minipaint::kTransparent;
using minipaint::kWhite;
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
    Canvas canvas(20, 10);
    History history;
    CHECK(history.size() == 0);
    CHECK(!history.undo(canvas));

    Step first;
    first.set(canvas, 1, 1, kRed);
    first.set(canvas, 2, 1, kRed);
    history.add(first);
    Step second;
    second.set(canvas, 2, 1, kBlue); // over the first
    second.set(canvas, 3, 1, kBlue);
    history.add(second);
    CHECK(history.size() == 2);

    CHECK(history.undo(canvas));
    CHECK(history.size() == 1);
    CHECK(canvas.get(1, 1) == kRed);
    CHECK(canvas.get(2, 1) == kRed);
    CHECK(canvas.get(3, 1) == kWhite);

    CHECK(history.undo(canvas));
    CHECK(history.size() == 0);
    CHECK(count(canvas, kWhite) == 200);

    CHECK(!history.undo(canvas));
    CHECK(count(canvas, kWhite) == 200);
}

static void history_does_not_keep_a_step_that_changed_nothing() {
    Canvas canvas(20, 10);
    History history;
    Step real;
    real.set(canvas, 1, 1, kRed);
    history.add(real);
    Step nothing;
    nothing.set(canvas, 1, 1, kRed);
    history.add(nothing);
    CHECK(history.size() == 1);

    CHECK(history.undo(canvas));
    CHECK(canvas.get(1, 1) == kWhite);
}

static void history_cleared_undoes_nothing() {
    Canvas canvas(20, 10);
    History history;
    Step step;
    step.set(canvas, 1, 1, kRed);
    history.add(step);
    history.clear();
    CHECK(history.size() == 0);
    CHECK(!history.undo(canvas));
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
    Canvas canvas(20, 10);
    History history;
    CHECK(history.undone() == 0);
    CHECK(!history.redo(canvas));

    Step first;
    first.set(canvas, 1, 1, kRed);
    first.set(canvas, 2, 1, kRed);
    history.add(first);
    Step second;
    second.set(canvas, 2, 1, kBlue); // over the first
    second.set(canvas, 3, 1, kBlue);
    history.add(second);
    const Canvas both = canvas;
    CHECK(!history.redo(canvas)); // nothing undone yet
    CHECK(same_pixels(canvas, both));

    CHECK(history.undo(canvas));
    CHECK(history.undo(canvas));
    CHECK(history.size() == 0);
    CHECK(history.undone() == 2);
    CHECK(count(canvas, kWhite) == 200);

    CHECK(history.redo(canvas));
    CHECK(history.size() == 1);
    CHECK(history.undone() == 1);
    CHECK(canvas.get(1, 1) == kRed);
    CHECK(canvas.get(2, 1) == kRed);
    CHECK(canvas.get(3, 1) == kWhite);

    CHECK(history.redo(canvas));
    CHECK(history.size() == 2);
    CHECK(history.undone() == 0);
    CHECK(same_pixels(canvas, both));
    CHECK(!history.redo(canvas));
    CHECK(same_pixels(canvas, both));
}

static void history_forgets_undone_steps_when_one_is_added() {
    Canvas canvas(20, 10);
    History history;
    Step first;
    first.set(canvas, 1, 1, kRed);
    history.add(first);
    Step second;
    second.set(canvas, 2, 1, kRed);
    history.add(second);
    history.undo(canvas);
    CHECK(history.undone() == 1);

    // A step that changed nothing is not added, and forgets nothing.
    Step nothing;
    nothing.set(canvas, 1, 1, kRed);
    history.add(nothing);
    CHECK(history.size() == 1);
    CHECK(history.undone() == 1);

    Step third;
    third.set(canvas, 3, 1, kBlue);
    history.add(third);
    CHECK(history.size() == 2);
    CHECK(history.undone() == 0);
    CHECK(!history.redo(canvas));
    CHECK(canvas.get(2, 1) == kWhite);
    CHECK(canvas.get(3, 1) == kBlue);
}

static void history_cleared_redoes_nothing() {
    Canvas canvas(20, 10);
    History history;
    Step step;
    step.set(canvas, 1, 1, kRed);
    history.add(step);
    history.undo(canvas);
    history.clear();
    CHECK(history.undone() == 0);
    CHECK(!history.redo(canvas));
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
    Canvas canvas = patterned(64, 48);
    const Canvas at_start = canvas;
    History history;

    Step first;
    first.set(canvas, 60, 40, kRed); // will be cropped off
    first.set(canvas, 5, 5, kRed);
    history.add(first);
    const Canvas drawn = canvas;
    Step shrink;
    shrink.resize(canvas, 30, 20, kBlue);
    history.add(shrink);
    const Canvas shrunk = canvas;
    Step second;
    second.set(canvas, 29, 19, kBlack);
    second.set(canvas, 60, 40, kBlack); // off the canvas now: nothing
    history.add(second);
    Step grow;
    grow.resize(canvas, 80, 60, kTransparent);
    history.add(grow);
    Step third;
    third.set(canvas, 60, 40, kBlack); // in the new area
    history.add(third);
    const Canvas at_end = canvas;
    CHECK(history.size() == 5);
    CHECK(canvas.get(70, 50) == kTransparent);

    CHECK(history.undo(canvas));
    CHECK(history.undo(canvas));
    CHECK(history.undo(canvas));
    CHECK(same_pixels(canvas, shrunk));
    CHECK(history.undo(canvas));
    CHECK(same_pixels(canvas, drawn));
    CHECK(history.undo(canvas));
    CHECK(same_pixels(canvas, at_start));

    while (history.redo(canvas)) {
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
    return check_result();
}
