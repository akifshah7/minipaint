#include "check.h"
#include "core/tools.h"
#include "ui/app.h"
#include "ui/palette.h"
#include "ui/selection.h"
#include "ui/toolbox.h"

using minipaint::App;
using minipaint::Canvas;
using minipaint::Colour;
using minipaint::Event;
using minipaint::kBlack;
using minipaint::Key;
using minipaint::kTransparent;
using minipaint::kWhite;
using minipaint::MouseButton;
using minipaint::Palette;
using minipaint::PixelBuffer;
using minipaint::SelectTool;
using minipaint::Step;
using minipaint::Tool;
using minipaint::Toolbox;

static const Colour kRed{255, 0, 0, 255};
static const Colour kBlue{0, 0, 255, 255};
static const int kRedSwatch = 5;
static const int kBlueSwatch = 13;
static const int kTransparentSwatch = 16;

// Window position of a canvas pixel.
static int wx(int canvas_x) { return canvas_x + App::kCanvasLeft; }
static int wy(int canvas_y) { return canvas_y + App::kCanvasTop; }

static void click(App& app, int x, int y, MouseButton button = MouseButton::Left) {
    app.handle(Event::mouse_down(x, y, button));
    app.handle(Event::mouse_up(x, y, button));
}

static void click_tool(App& app, Tool tool) {
    click(app, Toolbox::kButtonLeft + Toolbox::kButtonSize / 2, Toolbox::button_top(tool) + Toolbox::kButtonSize / 2);
}

static void click_swatch(App& app, int index, MouseButton button = MouseButton::Left) {
    click(app, Palette::swatch_left(index) + Palette::kSwatchSize / 2,
          app.palette_top() + Palette::kSwatchTop + Palette::kSwatchSize / 2, button);
}

// A drag between two canvas positions in one jump.
static void drag(App& app, int x0, int y0, int x1, int y1, MouseButton button = MouseButton::Left) {
    app.handle(Event::mouse_down(wx(x0), wy(y0), button));
    app.handle(Event::mouse_move(wx(x1), wy(y1)));
    app.handle(Event::mouse_up(wx(x1), wy(y1), button));
}

static void press_delete(App& app) { app.handle(Event::key_down(Key::Delete)); }

static bool selection_is(const SelectTool& selection, int left, int top, int width, int height) {
    return selection.active() && selection.left() == left && selection.top() == top && selection.width() == width &&
           selection.height() == height;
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

static int count_changed(const PixelBuffer& buffer, const PixelBuffer& before) {
    if (buffer.width != before.width || buffer.height != before.height) {
        return -1;
    }
    int count = 0;
    for (int y = 0; y < buffer.height; ++y) {
        for (int x = 0; x < buffer.width; ++x) {
            if (buffer.at(x, y) != before.at(x, y)) {
                ++count;
            }
        }
    }
    return count;
}

// A colour that is different at every position of a canvas up to 256 x 256.
static Colour pattern(int x, int y) {
    return Colour{static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y), 77, 255};
}

static void fill_with_pattern(Canvas& canvas) {
    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            canvas.set(x, y, pattern(x, y));
        }
    }
}

static void fill_box(Canvas& canvas, int left, int top, int width, int height, Colour colour) {
    for (int y = top; y < top + height; ++y) {
        for (int x = left; x < left + width; ++x) {
            canvas.set(x, y, colour);
        }
    }
}

static void wipe_fills_the_box_and_drops_the_selection() {
    Canvas canvas(100, 80);
    fill_with_pattern(canvas);
    const Canvas picture = canvas;
    SelectTool select;

    // With nothing selected there is nothing to wipe.
    CHECK(!select.wipe(canvas, kRed));
    CHECK(same_pixels(canvas, picture));

    select.press(canvas, 29, 39, kBlue);
    select.drag(canvas, 10, 20);
    select.release();
    CHECK(select.wipe(canvas, kRed));
    CHECK(!select.active());
    CHECK(!select.floating());
    Canvas expected = picture;
    fill_box(expected, 10, 20, 20, 20, kRed);
    CHECK(same_pixels(canvas, expected));
    CHECK(canvas.get(9, 20) == pattern(9, 20));
    CHECK(canvas.get(30, 39) == pattern(30, 39));
    CHECK(canvas.get(29, 40) == pattern(29, 40));

    // Once is enough.
    CHECK(!select.wipe(canvas, kBlue));
    CHECK(same_pixels(canvas, expected));

    // A box along the canvas's edges, wiped to see-through, in the middle of dragging it out.
    select.press(canvas, 90, 70, kBlue);
    select.drag(canvas, 200, 200);
    CHECK(select.dragging());
    CHECK(select.wipe(canvas, kTransparent));
    CHECK(!select.dragging());
    CHECK(!select.drag(canvas, 50, 50));
    CHECK(!select.active());
    fill_box(expected, 90, 70, 10, 10, kTransparent);
    CHECK(same_pixels(canvas, expected));
}

static void wipe_throws_floating_pixels_away() {
    Canvas canvas(100, 80);
    fill_with_pattern(canvas);
    const Canvas picture = canvas;
    SelectTool select;
    select.press(canvas, 10, 20, kBlue);
    select.drag(canvas, 29, 39);
    select.release();
    select.press(canvas, 10, 20, kBlue);
    select.drag(canvas, 50, 40);
    select.release();
    CHECK(select.floating());

    // The hole it left stays; what it floats over is not touched, and it does not land.
    Canvas holed = picture;
    fill_box(holed, 10, 20, 20, 20, kBlue);
    CHECK(select.wipe(canvas, kRed));
    CHECK(!select.active());
    CHECK(!select.floating());
    CHECK(same_pixels(canvas, holed));
    CHECK(!select.drop(canvas));
    CHECK(same_pixels(canvas, holed));

    // The same for one hanging over the edge, in the middle of a move.
    select.press(canvas, 60, 60, kBlue);
    select.drag(canvas, 79, 79);
    select.release();
    select.press(canvas, 70, 70, kBlue);
    select.drag(canvas, 0, 0);
    CHECK(select.left() == -10);
    fill_box(holed, 60, 60, 20, 20, kBlue);
    CHECK(select.wipe(canvas, kRed));
    CHECK(!select.dragging());
    CHECK(same_pixels(canvas, holed));
}

// The step a wipe records takes the delete back and does it again, and the
// canvas ends up the same with or without one.
static void wipe_records_the_delete_as_one_step() {
    Canvas canvas(100, 80);
    fill_with_pattern(canvas);
    const Canvas picture = canvas;

    // A box that was not moved: the step is the fill.
    SelectTool select;
    select.press(canvas, 10, 20, kBlue);
    select.drag(canvas, 29, 39);
    select.release();
    Step filled;
    CHECK(select.wipe(canvas, kRed, &filled));
    CHECK(!filled.empty());
    Canvas wiped = picture;
    fill_box(wiped, 10, 20, 20, 20, kRed);
    for (int round = 0; round < 2; ++round) {
        CHECK(same_pixels(canvas, wiped));
        filled.undo(canvas);
        CHECK(same_pixels(canvas, picture));
        filled.redo(canvas);
    }
    CHECK(same_pixels(canvas, wiped));

    // Filled with what it already has, nothing changes and nothing is recorded.
    select.press(canvas, 12, 22, kBlue);
    select.drag(canvas, 25, 35);
    select.release();
    Step same;
    CHECK(select.wipe(canvas, kRed, &same));
    CHECK(same.empty());
    CHECK(same_pixels(canvas, wiped));

    // With nothing selected, nothing is recorded either.
    CHECK(!select.wipe(canvas, kBlue, &same));
    CHECK(same.empty());

    // Moved pixels thrown away, here hanging over the edge: the step is the
    // hole, in the colour it was given, and undoing it puts them back where
    // they were lifted from.
    canvas = picture;
    select.press(canvas, 60, 50, kBlue);
    select.drag(canvas, 79, 69);
    select.release();
    select.press(canvas, 70, 60, kBlue);
    select.drag(canvas, 0, 0);
    select.release();
    CHECK(select.lifted_off_canvas());
    Step thrown;
    CHECK(select.wipe(canvas, kRed, &thrown));
    CHECK(!thrown.empty());
    CHECK(!select.active());
    Canvas holed = picture;
    fill_box(holed, 60, 50, 20, 20, kBlue);
    for (int round = 0; round < 2; ++round) {
        CHECK(same_pixels(canvas, holed));
        thrown.undo(canvas);
        CHECK(same_pixels(canvas, picture));
        thrown.redo(canvas);
    }
    CHECK(same_pixels(canvas, holed));

    // A pasted block was never on the canvas: throwing it away records nothing.
    minipaint::PixelBlock block;
    block.width = 4;
    block.height = 3;
    block.pixels.assign(12, kRed);
    CHECK(select.paste(canvas, block));
    Step pasted;
    CHECK(select.wipe(canvas, kRed, &pasted));
    CHECK(pasted.empty());
    CHECK(same_pixels(canvas, holed));
}

// An app with the select tool chosen, blue as the secondary colour and a picture to delete parts of.
static void set_up(App& app) {
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    click_tool(app, Tool::Select);
    fill_box(app.canvas(), 100, 100, 100, 50, kBlack);
    fill_box(app.canvas(), 300, 200, 150, 150, kRed);
}

static void delete_wipes_the_box_to_the_secondary_colour() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    PixelBuffer buffer;
    drag(app, 150, 120, 349, 249);
    app.paint(buffer);

    press_delete(app);
    CHECK(app.needs_repaint());
    CHECK(!app.selection().active());
    CHECK(app.tool() == Tool::Select);
    Canvas expected = picture;
    fill_box(expected, 150, 120, 200, 130, kBlue);
    CHECK(same_pixels(app.canvas(), expected));
    CHECK(app.canvas().get(149, 120) == kBlack);
    CHECK(app.canvas().get(350, 249) == kRed);
    CHECK(app.secondary_colour() == kBlue);

    // The window shows the wiped picture and no outline: just what an app with that picture shows.
    app.paint(buffer);
    App plain;
    set_up(plain);
    plain.canvas() = expected;
    PixelBuffer plain_buffer;
    plain.paint(plain_buffer);
    CHECK(count_changed(buffer, plain_buffer) == 0);
    CHECK(buffer.at(wx(150), wy(120)) == 0xFF0000FF);
    CHECK(buffer.at(wx(349), wy(249)) == 0xFF0000FF);

    // Pressed again, or held down, it does nothing more.
    press_delete(app);
    press_delete(app);
    CHECK(!app.needs_repaint());
    CHECK(same_pixels(app.canvas(), expected));

    // The select tool goes on working.
    drag(app, 10, 10, 19, 14);
    CHECK(selection_is(app.selection(), 10, 10, 10, 5));
    press_delete(app);
    fill_box(expected, 10, 10, 10, 5, kBlue);
    CHECK(same_pixels(app.canvas(), expected));
}

static void delete_uses_the_secondary_colour_of_the_moment() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    drag(app, 100, 100, 149, 149);

    // Picked after the box was marked. The primary colour plays no part.
    click_swatch(app, kRedSwatch);
    click_swatch(app, kTransparentSwatch, MouseButton::Right);
    CHECK(selection_is(app.selection(), 100, 100, 50, 50));
    press_delete(app);
    Canvas expected = picture;
    fill_box(expected, 100, 100, 50, 50, kTransparent);
    CHECK(same_pixels(app.canvas(), expected));
    CHECK(app.primary_colour() == kRed);

    // See-through shows as the checkerboard.
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(buffer.at(wx(100), wy(100)) == 0xFFFFFFFF);
    CHECK(buffer.at(wx(104), wy(100)) == 0xFFC0C0C0);
    CHECK(buffer.at(wx(150), wy(100)) == 0xFF000000);
}

static void delete_without_a_selection_does_nothing() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    PixelBuffer buffer;
    app.paint(buffer);

    press_delete(app);
    CHECK(!app.needs_repaint());
    CHECK(same_pixels(app.canvas(), picture));

    // A box dropped by a click outside it, or by choosing another tool, is no longer there to delete.
    drag(app, 100, 100, 149, 149);
    click(app, wx(400), wy(100));
    press_delete(app);
    drag(app, 100, 100, 149, 149);
    click_tool(app, Tool::Pencil);
    press_delete(app);
    CHECK(same_pixels(app.canvas(), picture));

    // With the other tools it does nothing either.
    for (const Tool tool : {Tool::Pencil, Tool::Eyedropper, Tool::Line, Tool::Rectangle, Tool::Ellipse}) {
        click_tool(app, tool);
        app.paint(buffer);
        press_delete(app);
        CHECK(!app.needs_repaint());
        CHECK(app.tool() == tool);
    }
    CHECK(same_pixels(app.canvas(), picture));
}

static void delete_throws_a_floating_selection_away() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    PixelBuffer buffer;

    // The black block, moved over the red one.
    drag(app, 100, 100, 199, 149);
    drag(app, 150, 120, 400, 300);
    CHECK(selection_is(app.selection(), 350, 280, 100, 50));
    CHECK(app.selection().floating());
    app.paint(buffer);
    CHECK(buffer.at(wx(400), wy(300)) == 0xFF000000);

    // The secondary colour now is not the one the hole was made with.
    click_swatch(app, kRedSwatch, MouseButton::Right);
    app.paint(buffer);
    press_delete(app);
    CHECK(app.needs_repaint());
    CHECK(!app.selection().active());
    CHECK(!app.selection().floating());

    // The block is gone, its hole is as it was, and the red block under it is whole.
    Canvas expected = picture;
    fill_box(expected, 100, 100, 100, 50, kBlue);
    CHECK(same_pixels(app.canvas(), expected));
    app.paint(buffer);
    CHECK(buffer.at(wx(400), wy(300)) == 0xFFFF0000);
    CHECK(buffer.at(wx(150), wy(120)) == 0xFF0000FF);

    // Nothing lands later.
    click_tool(app, Tool::Pencil);
    CHECK(same_pixels(app.canvas(), expected));
}

static void delete_waits_while_a_mouse_button_is_held() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    PixelBuffer buffer;
    app.paint(buffer);

    // While a box is being dragged out.
    app.handle(Event::mouse_down(wx(100), wy(100), MouseButton::Left));
    app.handle(Event::mouse_move(wx(149), wy(149)));
    app.paint(buffer);
    press_delete(app);
    CHECK(!app.needs_repaint());
    CHECK(selection_is(app.selection(), 100, 100, 50, 50));
    CHECK(app.selection().dragging());
    CHECK(same_pixels(app.canvas(), picture));
    app.handle(Event::mouse_move(wx(199), wy(149)));
    app.handle(Event::mouse_up(wx(199), wy(149), MouseButton::Left));
    CHECK(selection_is(app.selection(), 100, 100, 100, 50));

    // While it is being moved.
    app.handle(Event::mouse_down(wx(150), wy(120), MouseButton::Right));
    app.handle(Event::mouse_move(wx(160), wy(120)));
    press_delete(app);
    CHECK(app.selection().floating());
    CHECK(app.selection().dragging());
    app.handle(Event::mouse_move(wx(170), wy(130)));
    app.handle(Event::mouse_up(wx(170), wy(130), MouseButton::Right));
    CHECK(selection_is(app.selection(), 120, 110, 100, 50));

    // While the canvas's resize handle is held.
    app.handle(Event::mouse_down(wx(640) + 2, wy(480) + 2, MouseButton::Left));
    press_delete(app);
    CHECK(app.selection().floating());
    CHECK(app.resizing());
    app.handle(Event::mouse_up(wx(640) + 2, wy(480) + 2, MouseButton::Left));

    // A press that starts nothing does not hold the key back: here on the grey beside the canvas.
    click_tool(app, Tool::Select);
    drag(app, 300, 200, 349, 249);
    app.handle(Event::mouse_down(wx(700), wy(100), MouseButton::Left));
    press_delete(app);
    CHECK(!app.selection().active());
    CHECK(app.canvas().get(300, 200) == kBlue);
    CHECK(app.canvas().get(349, 249) == kBlue);
    CHECK(app.canvas().get(350, 249) == kRed);
    app.handle(Event::mouse_up(wx(700), wy(100), MouseButton::Left));

    // Nor does it break a pencil stroke.
    click_tool(app, Tool::Pencil);
    app.handle(Event::mouse_down(wx(10), wy(10), MouseButton::Left));
    press_delete(app);
    app.handle(Event::mouse_move(wx(20), wy(10)));
    app.handle(Event::mouse_up(wx(20), wy(10), MouseButton::Left));
    CHECK(app.canvas().get(15, 10) == kBlack);
    CHECK(app.canvas().get(20, 10) == kBlack);
}

int main() {
    wipe_fills_the_box_and_drops_the_selection();
    wipe_throws_floating_pixels_away();
    wipe_records_the_delete_as_one_step();
    delete_wipes_the_box_to_the_secondary_colour();
    delete_uses_the_secondary_colour_of_the_moment();
    delete_without_a_selection_does_nothing();
    delete_throws_a_floating_selection_away();
    delete_waits_while_a_mouse_button_is_held();
    return check_result();
}
