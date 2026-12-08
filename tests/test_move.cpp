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
using minipaint::kTransparent;
using minipaint::kWhite;
using minipaint::MouseButton;
using minipaint::Palette;
using minipaint::PixelBuffer;
using minipaint::SelectionOutline;
using minipaint::SelectTool;
using minipaint::Step;
using minipaint::Tool;
using minipaint::Toolbox;

static const Colour kRed{255, 0, 0, 255};
static const Colour kBlue{0, 0, 255, 255};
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

// Copies a box of `from` to another place on `to`, replacing what is there.
static void copy_box(const Canvas& from, int left, int top, int width, int height, Canvas& to, int to_left,
                     int to_top) {
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            to.set(to_left + x, to_top + y, from.get(left + x, top + y));
        }
    }
}

// What a picture looks like after a box of it has been moved and put down.
static Canvas moved(const Canvas& picture, int left, int top, int width, int height, int to_left, int to_top,
                    Colour hole) {
    Canvas result = picture;
    fill_box(result, left, top, width, height, hole);
    copy_box(picture, left, top, width, height, result, to_left, to_top);
    return result;
}

// True when the window shows `picture` on the canvas, with the outline of this
// canvas box over it where the box is on the canvas, and looks like `around`
// everywhere else. `around` is a paint of the same window in the same state.
static bool window_shows(const PixelBuffer& buffer, const PixelBuffer& around, const Canvas& picture, int left,
                         int top, int width, int height) {
    if (buffer.width != around.width || buffer.height != around.height) {
        return false;
    }
    const int right = left + width - 1;
    const int bottom = top + height - 1;
    for (int y = 0; y < buffer.height; ++y) {
        for (int x = 0; x < buffer.width; ++x) {
            const int cx = x - App::kCanvasLeft;
            const int cy = y - App::kCanvasTop;
            const bool hidden = x < Toolbox::kWidth || y >= buffer.height - Palette::kHeight;
            std::uint32_t expected = around.at(x, y);
            if (!hidden && picture.contains(cx, cy)) {
                const bool in_box = cx >= left && cx <= right && cy >= top && cy <= bottom;
                const bool on_edge = in_box && (cx == left || cx == right || cy == top || cy == bottom);
                expected = on_edge ? SelectionOutline::outline_pixel(x, y)
                                   : minipaint::shown_pixel(picture.get(cx, cy), cx, cy);
            }
            if (buffer.at(x, y) != expected) {
                return false;
            }
        }
    }
    return true;
}

static void first_move_lifts_the_pixels_and_leaves_a_hole() {
    Canvas canvas(100, 80);
    fill_with_pattern(canvas);
    const Canvas picture = canvas;
    SelectTool select;
    select.press(canvas, 10, 20, kRed);
    select.drag(canvas, 29, 39);
    select.release();
    CHECK(selection_is(select, 10, 20, 20, 20));

    // Taking hold of it changes nothing, and neither does a drag that stays on the pixel.
    CHECK(!select.press(canvas, 15, 25, kRed));
    CHECK(select.dragging());
    CHECK(!select.drag(canvas, 15, 25));
    CHECK(!select.floating());
    CHECK(selection_is(select, 10, 20, 20, 20));
    CHECK(same_pixels(canvas, picture));

    // The box goes as far as the mouse does, and its pixels go with it, off the canvas.
    CHECK(select.drag(canvas, 45, 30));
    CHECK(select.floating());
    CHECK(selection_is(select, 40, 25, 20, 20));
    Canvas holed = picture;
    fill_box(holed, 10, 20, 20, 20, kRed);
    CHECK(same_pixels(canvas, holed));
    CHECK(select.lifted(40, 25) == pattern(10, 20));
    CHECK(select.lifted(59, 25) == pattern(29, 20));
    CHECK(select.lifted(40, 44) == pattern(10, 39));
    CHECK(select.lifted(59, 44) == pattern(29, 39));
    CHECK(select.lifted(45, 30) == pattern(15, 25));

    // Moving on, over the hole too, leaves the canvas alone.
    CHECK(select.drag(canvas, 16, 26));
    CHECK(selection_is(select, 11, 21, 20, 20));
    CHECK(select.lifted(11, 21) == pattern(10, 20));
    CHECK(same_pixels(canvas, holed));
    CHECK(!select.drag(canvas, 16, 26));

    // Let go, it still floats.
    select.release();
    CHECK(!select.dragging());
    CHECK(select.floating());
    CHECK(same_pixels(canvas, holed));
    CHECK(!select.drag(canvas, 60, 60));

    // A second move, held somewhere else, makes no second hole, whatever colour it is given.
    CHECK(!select.press(canvas, 30, 40, kBlue));
    CHECK(select.drag(canvas, 79, 69));
    select.release();
    CHECK(selection_is(select, 60, 50, 20, 20));
    CHECK(same_pixels(canvas, holed));

    // Dropped, the pixels land where they are.
    CHECK(select.drop(canvas));
    CHECK(!select.active());
    CHECK(!select.floating());
    CHECK(same_pixels(canvas, moved(picture, 10, 20, 20, 20, 60, 50, kRed)));
    CHECK(!select.drop(canvas));
    CHECK(same_pixels(canvas, moved(picture, 10, 20, 20, 20, 60, 50, kRed)));
}

static void press_outside_a_floating_box_puts_it_down() {
    Canvas canvas(100, 80);
    fill_with_pattern(canvas);
    const Canvas picture = canvas;
    SelectTool select;
    select.press(canvas, 10, 10, kRed);
    select.drag(canvas, 19, 14);
    select.release();
    select.press(canvas, 10, 10, kRed);
    select.drag(canvas, 13, 12);
    select.release();
    CHECK(selection_is(select, 13, 12, 10, 5));

    // Where the box was dragged out is no longer inside it.
    CHECK(select.press(canvas, 11, 11, kBlue));
    CHECK(!select.active());
    CHECK(!select.floating());
    CHECK(select.dragging());
    CHECK(same_pixels(canvas, moved(picture, 10, 10, 10, 5, 13, 12, kRed)));
    // The new box is dragged out, not moved.
    CHECK(select.drag(canvas, 30, 30));
    CHECK(selection_is(select, 11, 11, 20, 20));
    CHECK(!select.floating());
    CHECK(same_pixels(canvas, moved(picture, 10, 10, 10, 5, 13, 12, kRed)));
}

static void floating_box_may_hang_over_the_edge() {
    Canvas canvas(100, 80);
    fill_with_pattern(canvas);
    const Canvas picture = canvas;
    SelectTool select;
    select.press(canvas, 10, 10, kRed);
    select.drag(canvas, 29, 29);
    select.release();

    // The pixel it is held by stops at the canvas's edges; the rest hangs over.
    select.press(canvas, 12, 13, kRed);
    CHECK(select.drag(canvas, -50, -60));
    CHECK(selection_is(select, -2, -3, 20, 20));
    CHECK(!select.drag(canvas, -1, -1));
    CHECK(select.drag(canvas, 500, 500));
    CHECK(selection_is(select, 97, 76, 20, 20));
    CHECK(select.contains(99, 79));

    // What hung over was kept: back inside, all of it is there.
    CHECK(select.drag(canvas, 52, 53));
    select.release();
    Canvas kept = canvas;
    SelectTool copy = select;
    CHECK(copy.drop(kept));
    CHECK(same_pixels(kept, moved(picture, 10, 10, 20, 20, 50, 50, kRed)));

    // Dropped while hanging over, only the part on the canvas lands.
    select.press(canvas, 50, 50, kRed);
    select.drag(canvas, 0, 0);
    select.release();
    CHECK(selection_is(select, 0, 0, 20, 20));
    select.press(canvas, 15, 5, kRed);
    select.drag(canvas, 0, 0);
    select.release();
    CHECK(selection_is(select, -15, -5, 20, 20));
    CHECK(select.drop(canvas));
    Canvas expected = picture;
    fill_box(expected, 10, 10, 20, 20, kRed);
    copy_box(picture, 25, 15, 5, 15, expected, 0, 0);
    CHECK(same_pixels(canvas, expected));
}

static void dropped_pixels_replace_what_is_underneath() {
    Canvas canvas(60, 40);
    fill_box(canvas, 0, 0, 60, 40, kBlack);
    const Colour half_red{255, 0, 0, 128};
    fill_box(canvas, 5, 5, 10, 10, kTransparent);
    fill_box(canvas, 8, 8, 4, 4, half_red);
    const Canvas picture = canvas;
    SelectTool select;
    select.press(canvas, 5, 5, kBlue);
    select.drag(canvas, 14, 14);
    select.release();
    select.press(canvas, 5, 5, kBlue);
    select.drag(canvas, 35, 25);
    select.release();
    select.drop(canvas);

    // See-through pixels are put down as they are, not blended with the black under them.
    CHECK(canvas.get(35, 25) == kTransparent);
    CHECK(canvas.get(44, 34) == kTransparent);
    CHECK(canvas.get(38, 28) == half_red);
    CHECK(canvas.get(45, 34) == kBlack);
    CHECK(canvas.get(5, 5) == kBlue);
    CHECK(same_pixels(canvas, moved(picture, 5, 5, 10, 10, 35, 25, kBlue)));
}

// An app with the select tool chosen, blue as the secondary colour and a picture to move parts of.
static void set_up(App& app) {
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    click_tool(app, Tool::Select);
    fill_box(app.canvas(), 100, 100, 100, 50, kBlack);
    fill_box(app.canvas(), 120, 110, 30, 20, kRed);
    fill_box(app.canvas(), 300, 200, 150, 150, kRed);
}

static void drag_inside_the_box_moves_its_pixels_with_the_mouse() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    PixelBuffer around;
    PixelBuffer buffer;
    app.paint(around);

    drag(app, 80, 80, 219, 169);
    CHECK(selection_is(app.selection(), 80, 80, 140, 90));
    app.paint(buffer);
    CHECK(window_shows(buffer, around, picture, 80, 80, 140, 90));

    // Taking hold of it shows nothing new.
    app.handle(Event::mouse_down(wx(150), wy(120), MouseButton::Left));
    CHECK(!app.needs_repaint());
    CHECK(!app.selection().floating());
    CHECK(same_pixels(app.canvas(), picture));

    // 200 right and 150 down, over part of the red block: the box and what is in it are there now,
    // and where they were is the secondary colour.
    app.handle(Event::mouse_move(wx(350), wy(270)));
    CHECK(app.needs_repaint());
    CHECK(selection_is(app.selection(), 280, 230, 140, 90));
    CHECK(app.selection().floating());
    app.paint(buffer);
    CHECK(window_shows(buffer, around, moved(picture, 80, 80, 140, 90, 280, 230, kBlue), 280, 230, 140, 90));
    CHECK(buffer.at(wx(100), wy(100)) == 0xFF0000FF);
    CHECK(buffer.at(wx(300), wy(250)) == 0xFF000000);
    CHECK(buffer.at(wx(320), wy(260)) == 0xFFFF0000);
    CHECK(buffer.at(wx(285), wy(235)) == 0xFFFFFFFF); // white that came along, over the red block

    // A move within the same pixel changes nothing.
    app.handle(Event::mouse_move(wx(350), wy(270)));
    CHECK(!app.needs_repaint());

    // Moved on: no trail, and nothing of the picture rubbed out on the way.
    app.handle(Event::mouse_move(wx(160), wy(300)));
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(window_shows(buffer, around, moved(picture, 80, 80, 140, 90, 90, 260, kBlue), 90, 260, 140, 90));

    // Let go: the box stays where it is, still floating over the canvas.
    app.handle(Event::mouse_up(wx(160), wy(300), MouseButton::Left));
    CHECK(!app.needs_repaint());
    CHECK(!app.selection().dragging());
    CHECK(app.selection().floating());
    CHECK(selection_is(app.selection(), 90, 260, 140, 90));
    Canvas holed = picture;
    fill_box(holed, 80, 80, 140, 90, kBlue);
    CHECK(same_pixels(app.canvas(), holed));

    // A second move, to a release somewhere new: no second hole.
    app.handle(Event::mouse_down(wx(90), wy(260), MouseButton::Left));
    app.handle(Event::mouse_up(wx(100), wy(250), MouseButton::Left));
    CHECK(app.needs_repaint());
    CHECK(selection_is(app.selection(), 100, 250, 140, 90));
    app.paint(buffer);
    const Canvas result = moved(picture, 80, 80, 140, 90, 100, 250, kBlue);
    CHECK(window_shows(buffer, around, result, 100, 250, 140, 90));
    CHECK(same_pixels(app.canvas(), holed));

    // A click outside the box puts the pixels down and takes the outline away.
    click(app, wx(500), wy(50));
    CHECK(!app.selection().active());
    CHECK(!app.selection().floating());
    CHECK(same_pixels(app.canvas(), result));
    app.paint(buffer);
    CHECK(window_shows(buffer, around, result, 0, 0, 0, 0));
}

static void hole_takes_the_secondary_colour_of_the_moment() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    PixelBuffer around;
    PixelBuffer buffer;

    // With the transparent swatch as secondary colour, the hole is see-through. Either button moves.
    drag(app, 100, 100, 199, 149);
    click_swatch(app, kTransparentSwatch, MouseButton::Right);
    app.paint(around);
    drag(app, 110, 110, 310, 110, MouseButton::Right);
    CHECK(selection_is(app.selection(), 300, 100, 100, 50));
    CHECK(app.canvas().get(100, 100) == kTransparent);
    CHECK(app.canvas().get(199, 149) == kTransparent);
    app.paint(buffer);
    CHECK(window_shows(buffer, around, moved(picture, 100, 100, 100, 50, 300, 100, kTransparent), 300, 100, 100, 50));
    CHECK(buffer.at(wx(100), wy(100)) == 0xFFFFFFFF); // the checkerboard's light squares
    CHECK(buffer.at(wx(104), wy(100)) == 0xFFC0C0C0); // and its dark ones

    // Changing the colour afterwards changes neither the hole nor what floats.
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    click_swatch(app, kBlueSwatch);
    drag(app, 300, 100, 300, 300);
    click(app, wx(10), wy(10));
    CHECK(same_pixels(app.canvas(), moved(picture, 100, 100, 100, 50, 300, 300, kTransparent)));
    CHECK(app.primary_colour() == kBlue);
    CHECK(app.secondary_colour() == kBlue);
}

static void other_buttons_wait_while_one_is_moving() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    drag(app, 100, 100, 199, 149);

    app.handle(Event::mouse_down(wx(150), wy(120), MouseButton::Left));
    app.handle(Event::mouse_move(wx(160), wy(120)));
    app.handle(Event::mouse_down(wx(400), wy(400), MouseButton::Right));
    app.handle(Event::mouse_up(wx(400), wy(400), MouseButton::Right));
    app.handle(Event::mouse_down(wx(400), wy(400), MouseButton::Middle));
    app.handle(Event::mouse_up(wx(400), wy(400), MouseButton::Middle));
    CHECK(app.selection().dragging());
    CHECK(selection_is(app.selection(), 110, 100, 100, 50));
    app.handle(Event::mouse_move(wx(170), wy(130)));
    app.handle(Event::mouse_up(wx(170), wy(130), MouseButton::Left));
    CHECK(selection_is(app.selection(), 120, 110, 100, 50));

    // A middle-button drag inside the box moves nothing.
    drag(app, 150, 130, 300, 300, MouseButton::Middle);
    CHECK(selection_is(app.selection(), 120, 110, 100, 50));

    // A click inside the floating box neither moves it nor puts it down.
    click(app, wx(125), wy(115));
    CHECK(app.selection().floating());
    CHECK(selection_is(app.selection(), 120, 110, 100, 50));
    click_tool(app, Tool::Pencil);
    CHECK(same_pixels(app.canvas(), moved(picture, 100, 100, 100, 50, 120, 110, kBlue)));
}

static void choosing_another_tool_puts_the_pixels_down() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    PixelBuffer around;
    PixelBuffer buffer;
    drag(app, 100, 100, 199, 149);
    drag(app, 150, 120, 450, 420);
    CHECK(selection_is(app.selection(), 400, 400, 100, 50));
    const Canvas result = moved(picture, 100, 100, 100, 50, 400, 400, kBlue);

    // The select button again keeps it floating.
    click_tool(app, Tool::Select);
    CHECK(app.selection().floating());

    // The eyedropper is another tool: the pixels are on the canvas for it to pick from.
    click_tool(app, Tool::Eyedropper);
    CHECK(!app.selection().active());
    CHECK(same_pixels(app.canvas(), result));
    app.paint(around);
    click(app, wx(425), wy(415));
    CHECK(app.primary_colour() == kRed);
    CHECK(app.tool() == Tool::Select);
    CHECK(!app.selection().active());

    // Selected again and moved, then the pencil chosen: put down in the new place.
    drag(app, 400, 400, 499, 449);
    drag(app, 410, 410, 110, 110);
    click_tool(app, Tool::Pencil);
    CHECK(!app.selection().active());
    CHECK(same_pixels(app.canvas(), moved(result, 400, 400, 100, 50, 100, 100, kBlue)));
    app.paint(buffer);
    CHECK(buffer.at(wx(100), wy(100)) == 0xFF000000);
    CHECK(buffer.at(wx(400), wy(400)) == 0xFF0000FF);
}

static void resizing_the_canvas_puts_the_pixels_down_first() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    drag(app, 100, 100, 199, 149);
    drag(app, 150, 120, 250, 120);
    CHECK(selection_is(app.selection(), 200, 100, 100, 50));

    // Cropped to 250 x 120: the half of the moved block that still fits is there.
    app.handle(Event::mouse_down(wx(640) + 2, wy(480) + 2, MouseButton::Left));
    app.handle(Event::mouse_move(wx(250) + 2, wy(120) + 2));
    CHECK(app.selection().floating());
    app.handle(Event::mouse_up(wx(250) + 2, wy(120) + 2, MouseButton::Left));
    CHECK(!app.selection().active());
    Canvas expected = moved(picture, 100, 100, 100, 50, 200, 100, kBlue);
    expected.resize(250, 120, kBlue);
    CHECK(same_pixels(app.canvas(), expected));
    CHECK(app.canvas().get(249, 119) == kRed);
    CHECK(app.canvas().get(249, 105) == kBlack);
    CHECK(app.canvas().get(199, 119) == kBlue);
}

static void box_hanging_over_the_edge_shows_only_on_the_canvas() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    PixelBuffer around;
    PixelBuffer buffer;
    app.paint(around);
    drag(app, 100, 100, 199, 149);

    // Held by its middle and dragged far past the top-left corner: the held pixel stops in the corner.
    app.handle(Event::mouse_down(wx(150), wy(125), MouseButton::Left));
    app.handle(Event::mouse_move(-200, -200));
    CHECK(selection_is(app.selection(), -50, -25, 100, 50));
    app.paint(buffer);
    CHECK(window_shows(buffer, around, moved(picture, 100, 100, 100, 50, -50, -25, kBlue), -50, -25, 100, 50));
    CHECK(buffer.at(wx(-1), wy(0)) == App::kWorkspacePixel);
    CHECK(buffer.at(wx(0), wy(-1)) == App::kWorkspacePixel);
    CHECK(buffer.at(wx(49), wy(10)) == SelectionOutline::outline_pixel(wx(49), wy(10)));

    // Past the bottom-right corner, over the workspace and the resize handle.
    app.handle(Event::mouse_move(wx(900), wy(900)));
    CHECK(selection_is(app.selection(), 589, 454, 100, 50));
    app.paint(buffer);
    CHECK(window_shows(buffer, around, moved(picture, 100, 100, 100, 50, 589, 454, kBlue), 589, 454, 100, 50));
    CHECK(buffer.at(wx(640), wy(470)) == App::kWorkspacePixel);

    // Brought back, all of it is still there; put down hanging over, the part outside is gone.
    app.handle(Event::mouse_move(wx(350), wy(325)));
    app.paint(buffer);
    CHECK(window_shows(buffer, around, moved(picture, 100, 100, 100, 50, 300, 300, kBlue), 300, 300, 100, 50));
    app.handle(Event::mouse_move(wx(660), wy(325)));
    app.handle(Event::mouse_up(wx(660), wy(325), MouseButton::Left));
    CHECK(selection_is(app.selection(), 589, 300, 100, 50));
    click_tool(app, Tool::Pencil);
    CHECK(app.canvas().width() == 640);
    CHECK(same_pixels(app.canvas(), moved(picture, 100, 100, 100, 50, 589, 300, kBlue)));
    CHECK(app.canvas().get(639, 300) == kBlack);
}

static void floating_box_stays_inside_a_window_smaller_than_the_canvas() {
    // Just tall enough for the select button to fit above the palette strip.
    App app(300, 260);
    set_up(app);
    const Canvas picture = app.canvas();
    PixelBuffer around;
    PixelBuffer buffer;
    app.paint(around);
    drag(app, 100, 100, 199, 149);

    // Moved so that it reaches past the window's right edge and under the palette strip.
    drag(app, 150, 125, 250, 205);
    CHECK(selection_is(app.selection(), 200, 180, 100, 50));
    app.paint(buffer);
    CHECK(buffer.width == 300);
    CHECK(buffer.height == 260);
    CHECK(window_shows(buffer, around, moved(picture, 100, 100, 100, 50, 200, 180, kBlue), 200, 180, 100, 50));
    CHECK(buffer.at(wx(220), wy(190)) == 0xFFFF0000);
}

// Marks the box from 10,20 to 29,39 on a patterned 100 x 80 canvas and moves
// it by the given amounts, one drag for each. The first drag is given red for
// the hole and the later ones blue, which should change nothing.
static void mark_and_move(SelectTool& select, Canvas& canvas, const int moves[][2], int count) {
    select.press(canvas, 10, 20, kRed);
    select.drag(canvas, 29, 39);
    select.release();
    for (int i = 0; i < count; ++i) {
        const int grab_x = select.left() + 5;
        const int grab_y = select.top() + 5;
        // Held where it shows on the canvas, in case it hangs over the edge.
        const int hold_x = grab_x < 0 ? 0 : grab_x;
        const int hold_y = grab_y < 0 ? 0 : grab_y;
        select.press(canvas, hold_x, hold_y, i == 0 ? kRed : kBlue);
        select.drag(canvas, hold_x + moves[i][0], hold_y + moves[i][1]);
        select.release();
    }
}

static void putting_down_records_the_move_as_one_step() {
    // Far away, a few pixels so that it lands on its own hole, partly off the
    // canvas, and by several drags.
    const int far[][2] = {{50, 30}};
    const int near[][2] = {{3, -2}};
    const int off[][2] = {{80, 50}};
    const int several[][2] = {{50, 30}, {-70, -40}, {30, 20}};
    const struct {
        const int (*moves)[2];
        int count;
    } cases[] = {{far, 1}, {near, 1}, {off, 1}, {several, 3}};
    for (const auto& moved : cases) {
        Canvas canvas(100, 80);
        fill_with_pattern(canvas);
        const Canvas picture = canvas;

        // The same move put down without a step, to compare with.
        Canvas plain = picture;
        SelectTool unrecorded;
        mark_and_move(unrecorded, plain, moved.moves, moved.count);
        CHECK(unrecorded.lifted_off_canvas());
        CHECK(unrecorded.drop(plain));

        SelectTool select;
        mark_and_move(select, canvas, moved.moves, moved.count);
        Step step;
        CHECK(select.drop(canvas, &step));
        CHECK(!select.active());
        CHECK(!select.lifted_off_canvas());
        CHECK(!step.empty());
        CHECK(same_pixels(canvas, plain));
        CHECK(plain.get(10, 20) == kRed); // the hole, which the landing leaves this corner of

        for (int round = 0; round < 2; ++round) {
            step.undo(canvas);
            CHECK(same_pixels(canvas, picture));
            step.redo(canvas);
            CHECK(same_pixels(canvas, plain));
        }
    }
}

static void putting_down_where_it_was_lifted_records_nothing() {
    Canvas canvas(100, 80);
    fill_with_pattern(canvas);
    const Canvas picture = canvas;
    SelectTool select;
    const int there_and_back[][2] = {{50, 30}, {-50, -30}};
    mark_and_move(select, canvas, there_and_back, 2);
    CHECK(select.floating());
    CHECK(!same_pixels(canvas, picture)); // the hole
    Step step;
    CHECK(select.drop(canvas, &step));
    CHECK(step.empty());
    CHECK(same_pixels(canvas, picture));
}

static void putting_down_a_pasted_block_records_where_it_lands() {
    Canvas canvas(100, 80);
    fill_with_pattern(canvas);
    const Canvas picture = canvas;
    minipaint::PixelBlock block;
    block.width = 4;
    block.height = 3;
    block.pixels.assign(12, kRed);

    // In the corner, where it is pasted, and hanging over the far corner.
    for (const bool moved : {false, true}) {
        SelectTool select;
        CHECK(select.paste(canvas, block));
        CHECK(select.floating());
        CHECK(!select.lifted_off_canvas());
        CHECK(same_pixels(canvas, picture));
        if (moved) {
            select.press(canvas, 1, 1, kBlue);
            select.drag(canvas, 99, 79);
            select.release();
            CHECK(same_pixels(canvas, picture));
        }
        Step step;
        CHECK(select.drop(canvas, &step));
        CHECK(!select.active());
        CHECK(!step.empty());
        CHECK(canvas.get(moved ? 98 : 0, moved ? 78 : 0) == kRed);
        CHECK(canvas.get(moved ? 99 : 3, moved ? 79 : 2) == kRed);
        const Canvas landed = canvas;

        for (int round = 0; round < 2; ++round) {
            step.undo(canvas);
            CHECK(same_pixels(canvas, picture));
            step.redo(canvas);
            CHECK(same_pixels(canvas, landed));
        }
        step.undo(canvas);
    }

    // Put down on pixels that are the same already, it records nothing.
    fill_box(canvas, 0, 0, 4, 3, kRed);
    SelectTool select;
    CHECK(select.paste(canvas, block));
    Step step;
    CHECK(select.drop(canvas, &step));
    CHECK(step.empty());
}

static void dropping_a_box_that_was_not_moved_records_nothing() {
    Canvas canvas(100, 80);
    fill_with_pattern(canvas);
    const Canvas picture = canvas;
    SelectTool select;
    mark_and_move(select, canvas, nullptr, 0);
    Step step;
    CHECK(select.drop(canvas, &step));
    CHECK(step.empty());
    CHECK(same_pixels(canvas, picture));
    CHECK(!select.drop(canvas, &step)); // nothing left to drop
}

int main() {
    first_move_lifts_the_pixels_and_leaves_a_hole();
    press_outside_a_floating_box_puts_it_down();
    floating_box_may_hang_over_the_edge();
    dropped_pixels_replace_what_is_underneath();
    drag_inside_the_box_moves_its_pixels_with_the_mouse();
    hole_takes_the_secondary_colour_of_the_moment();
    other_buttons_wait_while_one_is_moving();
    choosing_another_tool_puts_the_pixels_down();
    resizing_the_canvas_puts_the_pixels_down_first();
    box_hanging_over_the_edge_shows_only_on_the_canvas();
    floating_box_stays_inside_a_window_smaller_than_the_canvas();
    putting_down_records_the_move_as_one_step();
    putting_down_where_it_was_lifted_records_nothing();
    putting_down_a_pasted_block_records_where_it_lands();
    dropping_a_box_that_was_not_moved_records_nothing();
    return check_result();
}
