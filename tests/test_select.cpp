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
using minipaint::kWhite;
using minipaint::MouseButton;
using minipaint::Palette;
using minipaint::PixelBuffer;
using minipaint::SelectionOutline;
using minipaint::SelectTool;
using minipaint::Tool;
using minipaint::Toolbox;

static const std::uint32_t kBlackPixel = 0xFF000000;
static const std::uint32_t kWhitePixel = 0xFFFFFFFF;
static const int kBlueSwatch = 13;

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

// True when the selection is exactly this box.
static bool selection_is(const App& app, int left, int top, int width, int height) {
    const SelectTool& selection = app.selection();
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

// True when the window shows the outline of this canvas box, every pixel of it
// in its dash colour, and looks like `before` everywhere else.
static bool shows_outline(const PixelBuffer& buffer, const PixelBuffer& before, int left, int top, int width,
                          int height) {
    if (buffer.width != before.width || buffer.height != before.height) {
        return false;
    }
    const int right = left + width - 1;
    const int bottom = top + height - 1;
    for (int y = 0; y < buffer.height; ++y) {
        for (int x = 0; x < buffer.width; ++x) {
            const int cx = x - App::kCanvasLeft;
            const int cy = y - App::kCanvasTop;
            const bool in_box = cx >= left && cx <= right && cy >= top && cy <= bottom;
            const bool on_edge = in_box && (cx == left || cx == right || cy == top || cy == bottom);
            const std::uint32_t expected = on_edge ? SelectionOutline::outline_pixel(x, y) : before.at(x, y);
            if (buffer.at(x, y) != expected) {
                return false;
            }
        }
    }
    return true;
}

static void select_tool_holds_the_box_between_press_and_mouse() {
    Canvas canvas(100, 80);
    SelectTool select;
    CHECK(!select.active());
    CHECK(!select.dragging());

    // Without a press, a drag does nothing.
    CHECK(!select.drag(canvas, 30, 30));
    CHECK(!select.active());

    CHECK(!select.press(canvas, 10, 20, kWhite));
    CHECK(select.dragging());
    CHECK(!select.active());
    CHECK(select.drag(canvas, 30, 25));
    CHECK(select.active());
    CHECK(select.left() == 10);
    CHECK(select.top() == 20);
    CHECK(select.width() == 21);
    CHECK(select.height() == 6);
    CHECK(!select.drag(canvas, 30, 25));

    // Up and left of the press: the same kind of box, both end pixels in it.
    CHECK(select.drag(canvas, 4, 3));
    CHECK(select.left() == 4);
    CHECK(select.top() == 3);
    CHECK(select.width() == 7);
    CHECK(select.height() == 18);

    // One pixel wide or high is still a selection; back on the first pixel there is none.
    CHECK(select.drag(canvas, 10, 21));
    CHECK(select.active());
    CHECK(select.width() == 1);
    CHECK(select.height() == 2);
    CHECK(select.drag(canvas, 10, 20));
    CHECK(!select.active());

    // Outside the canvas the far corner stops at the edge.
    CHECK(select.drag(canvas, 500, 500));
    CHECK(select.left() == 10);
    CHECK(select.top() == 20);
    CHECK(select.width() == 90);
    CHECK(select.height() == 60);
    CHECK(!select.drag(canvas, 100, 80));
    CHECK(select.drag(canvas, -7, -1));
    CHECK(select.left() == 0);
    CHECK(select.top() == 0);
    CHECK(select.width() == 11);
    CHECK(select.height() == 21);

    // After release the box stays and no longer follows the mouse.
    select.release();
    CHECK(!select.dragging());
    CHECK(select.active());
    CHECK(!select.drag(canvas, 50, 50));
    CHECK(select.width() == 11);

    // The next press outside it drops it; so does drop.
    CHECK(select.press(canvas, 60, 60, kWhite));
    CHECK(!select.active());
    CHECK(select.drag(canvas, 70, 70));
    CHECK(select.contains(60, 60));
    CHECK(select.contains(70, 70));
    CHECK(!select.contains(59, 60));
    CHECK(!select.contains(70, 71));
    CHECK(select.drop(canvas));
    CHECK(!select.active());
    CHECK(!select.contains(60, 60));
    CHECK(!select.dragging());
    CHECK(!select.drop(canvas));
    CHECK(!select.drag(canvas, 80, 70));

    // A press outside the canvas starts at the nearest pixel on it.
    CHECK(!select.press(canvas, 300, -5, kWhite));
    CHECK(select.drag(canvas, 90, 9));
    CHECK(select.left() == 90);
    CHECK(select.top() == 0);
    CHECK(select.width() == 10);
    CHECK(select.height() == 10);
}

static void outline_is_black_and_white_dashes() {
    CHECK(SelectionOutline::kDashLength == 4);
    // Along a row and down a column the colour changes every four pixels.
    for (int i = 0; i < 64; ++i) {
        const std::uint32_t expected = (i / 4) % 2 == 0 ? kBlackPixel : kWhitePixel;
        CHECK(SelectionOutline::outline_pixel(i, 0) == expected);
        CHECK(SelectionOutline::outline_pixel(0, i) == expected);
        CHECK(SelectionOutline::outline_pixel(i + 8, 16) == expected);
    }
}

static void select_button_is_the_sixth_tool() {
    App app;
    CHECK(Toolbox::tool(5) == Tool::Select);
    CHECK(!Toolbox::has_styles(Tool::Select));
    CHECK(app.tool() == Tool::Pencil);
    click_tool(app, Tool::Select);
    CHECK(app.tool() == Tool::Select);
    CHECK(!app.selection().active());

    PixelBuffer buffer;
    app.paint(buffer);
    const int top = Toolbox::button_top(Tool::Select);
    CHECK(buffer.at(Toolbox::kButtonLeft + 1, top + 1) == Toolbox::kSelectedFacePixel);
    CHECK(buffer.at(Toolbox::kButtonLeft + 1, Toolbox::button_top(Tool::Pencil) + 1) == Toolbox::kFacePixel);
    // No style buttons for it.
    CHECK(buffer.at(Toolbox::kButtonLeft, Toolbox::kDividerTop) == Toolbox::kBackgroundPixel);
    CHECK(buffer.at(Toolbox::kButtonLeft, Toolbox::kFirstStyleTop) == Toolbox::kBackgroundPixel);
}

static void drag_marks_a_box_and_leaves_the_picture_alone() {
    App app;
    click_tool(app, Tool::Select);
    const Canvas blank = app.canvas();
    PixelBuffer before;
    app.paint(before);

    drag(app, 50, 60, 250, 160);
    CHECK(app.needs_repaint());
    CHECK(selection_is(app, 50, 60, 201, 101));
    CHECK(same_pixels(app.canvas(), blank));
    CHECK(app.tool() == Tool::Select);

    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(shows_outline(buffer, before, 50, 60, 201, 101));
    // On white only the black dashes show: about half of the 600 outline pixels.
    CHECK(count_changed(buffer, before) == 299);
    // The corner pixels are part of the outline, and what is just inside and outside is not.
    CHECK(buffer.at(wx(50), wy(60)) == SelectionOutline::outline_pixel(wx(50), wy(60)));
    CHECK(buffer.at(wx(250), wy(160)) == SelectionOutline::outline_pixel(wx(250), wy(160)));
    CHECK(buffer.at(wx(51), wy(61)) == kWhitePixel);
    CHECK(buffer.at(wx(49), wy(60)) == kWhitePixel);
    CHECK(buffer.at(wx(251), wy(160)) == kWhitePixel);
    CHECK(buffer.at(wx(250), wy(161)) == kWhitePixel);

    // The outline stays until something changes it.
    CHECK(!app.needs_repaint());
    app.handle(Event::mouse_move(wx(400), wy(400)));
    CHECK(!app.needs_repaint());
    CHECK(selection_is(app, 50, 60, 201, 101));
}

static void outline_shows_on_a_dark_picture() {
    App app;
    app.canvas().resize(300, 200, kBlack);
    for (int y = 0; y < 200; ++y) {
        for (int x = 0; x < 300; ++x) {
            app.canvas().set(x, y, kBlack);
        }
    }
    click_tool(app, Tool::Select);
    PixelBuffer before;
    app.paint(before);
    CHECK(before.at(wx(150), wy(100)) == kBlackPixel);

    drag(app, 20, 20, 119, 99);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(shows_outline(buffer, before, 20, 20, 100, 80));
    // On black only the white dashes show: about half of the 356 outline pixels.
    CHECK(count_changed(buffer, before) == 180);
    CHECK(app.canvas().get(20, 20) == kBlack);
}

static void box_goes_any_way_from_the_first_corner() {
    for (int way = 0; way < 4; ++way) {
        App app;
        click_tool(app, Tool::Select);
        const int x0 = (way & 1) != 0 ? 300 : 100;
        const int x1 = (way & 1) != 0 ? 100 : 300;
        const int y0 = (way & 2) != 0 ? 220 : 40;
        const int y1 = (way & 2) != 0 ? 40 : 220;
        drag(app, x0, y0, x1, y1);
        CHECK(selection_is(app, 100, 40, 201, 181));
    }
}

static void outline_follows_the_mouse_while_the_button_is_held() {
    App app;
    click_tool(app, Tool::Select);
    const Canvas blank = app.canvas();
    PixelBuffer before;
    PixelBuffer buffer;
    app.paint(before);

    // Pressing alone shows nothing.
    app.handle(Event::mouse_down(wx(50), wy(50), MouseButton::Left));
    CHECK(!app.needs_repaint());
    CHECK(!app.selection().active());
    CHECK(app.selection().dragging());

    app.handle(Event::mouse_move(wx(350), wy(350)));
    CHECK(app.needs_repaint());
    CHECK(selection_is(app, 50, 50, 301, 301));
    app.paint(buffer);
    CHECK(shows_outline(buffer, before, 50, 50, 301, 301));

    // A move within the same pixel changes nothing.
    app.handle(Event::mouse_move(wx(350), wy(350)));
    CHECK(!app.needs_repaint());

    // Moved back: the big outline is gone, with no trail.
    app.handle(Event::mouse_move(wx(250), wy(150)));
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(shows_outline(buffer, before, 50, 50, 201, 101));

    // Letting go where the mouse already is keeps the box and needs no repaint.
    app.handle(Event::mouse_up(wx(250), wy(150), MouseButton::Left));
    CHECK(!app.needs_repaint());
    CHECK(!app.selection().dragging());
    CHECK(selection_is(app, 50, 50, 201, 101));

    // A release somewhere new moves the corner there first.
    app.handle(Event::mouse_down(wx(10), wy(10), MouseButton::Left));
    app.handle(Event::mouse_up(wx(20), wy(30), MouseButton::Left));
    CHECK(app.needs_repaint());
    CHECK(selection_is(app, 10, 10, 11, 21));
    app.paint(buffer);
    CHECK(shows_outline(buffer, before, 10, 10, 11, 21));
    CHECK(same_pixels(app.canvas(), blank));
}

static void click_outside_the_box_drops_the_selection() {
    App app;
    click_tool(app, Tool::Select);
    const Canvas blank = app.canvas();
    PixelBuffer before;
    PixelBuffer buffer;
    app.paint(before);

    // With nothing selected, a click changes nothing.
    click(app, wx(100), wy(100));
    CHECK(!app.selection().active());
    CHECK(!app.needs_repaint());

    drag(app, 50, 50, 150, 150);
    app.paint(buffer);
    CHECK(app.selection().active());

    // A click inside the box keeps it, on its edge too, and changes nothing.
    click(app, wx(100), wy(100));
    click(app, wx(50), wy(50), MouseButton::Right);
    click(app, wx(150), wy(150));
    CHECK(selection_is(app, 50, 50, 101, 101));
    CHECK(!app.selection().floating());
    CHECK(!app.needs_repaint());

    // Just outside it, the press is enough to drop it.
    app.handle(Event::mouse_down(wx(151), wy(100), MouseButton::Left));
    CHECK(!app.selection().active());
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(count_changed(buffer, before) == 0);
    app.handle(Event::mouse_up(wx(151), wy(100), MouseButton::Left));
    CHECK(!app.selection().active());
    CHECK(!app.needs_repaint());

    // Dragged out and back to the first pixel: nothing is selected either.
    app.handle(Event::mouse_down(wx(200), wy(200), MouseButton::Left));
    app.handle(Event::mouse_move(wx(300), wy(300)));
    CHECK(app.selection().active());
    app.handle(Event::mouse_move(wx(200), wy(200)));
    app.handle(Event::mouse_up(wx(200), wy(200), MouseButton::Left));
    CHECK(!app.selection().active());
    app.paint(buffer);
    CHECK(count_changed(buffer, before) == 0);
    CHECK(same_pixels(app.canvas(), blank));
}

static void new_drag_replaces_the_old_box() {
    App app;
    click_tool(app, Tool::Select);
    PixelBuffer before;
    PixelBuffer buffer;
    app.paint(before);

    drag(app, 50, 50, 150, 150);
    drag(app, 300, 200, 400, 260);
    CHECK(selection_is(app, 300, 200, 101, 61));
    app.paint(buffer);
    CHECK(shows_outline(buffer, before, 300, 200, 101, 61));
}

static void box_is_held_to_the_canvas() {
    App app;
    click_tool(app, Tool::Select);
    PixelBuffer before;
    PixelBuffer buffer;
    app.paint(before);

    // Dragged off the right and bottom edges, into the workspace and over the palette.
    app.handle(Event::mouse_down(wx(600), wy(440), MouseButton::Left));
    app.handle(Event::mouse_move(wx(700), wy(590)));
    CHECK(selection_is(app, 600, 440, 40, 40));
    app.paint(buffer);
    CHECK(shows_outline(buffer, before, 600, 440, 40, 40));
    // Off the left and top edges, over the toolbox and out of the window.
    app.handle(Event::mouse_move(-30, -30));
    app.handle(Event::mouse_up(-30, -30, MouseButton::Left));
    CHECK(selection_is(app, 0, 0, 601, 441));
    app.paint(buffer);
    CHECK(shows_outline(buffer, before, 0, 0, 601, 441));

    // The whole canvas can be selected.
    drag(app, 639, 479, 0, 0);
    CHECK(selection_is(app, 0, 0, 640, 480));
    app.paint(buffer);
    CHECK(shows_outline(buffer, before, 0, 0, 640, 480));

    // A press beside the canvas starts nothing and leaves the selection as it is.
    app.handle(Event::mouse_down(wx(660), wy(100), MouseButton::Left));
    app.handle(Event::mouse_move(wx(100), wy(100)));
    app.handle(Event::mouse_up(wx(100), wy(100), MouseButton::Left));
    CHECK(selection_is(app, 0, 0, 640, 480));
    CHECK(!app.needs_repaint());
}

static void either_button_selects_and_the_others_wait() {
    App app;
    click_tool(app, Tool::Select);
    const Canvas blank = app.canvas();

    drag(app, 10, 10, 60, 40, MouseButton::Right);
    CHECK(selection_is(app, 10, 10, 51, 31));

    // The middle button does nothing, not even drop the selection.
    drag(app, 100, 100, 200, 200, MouseButton::Middle);
    CHECK(selection_is(app, 10, 10, 51, 31));

    // While one button is dragging, the other going down or up changes nothing.
    app.handle(Event::mouse_down(wx(100), wy(100), MouseButton::Left));
    app.handle(Event::mouse_move(wx(150), wy(150)));
    app.handle(Event::mouse_down(wx(150), wy(150), MouseButton::Right));
    app.handle(Event::mouse_up(wx(150), wy(150), MouseButton::Right));
    CHECK(selection_is(app, 100, 100, 51, 51));
    CHECK(app.selection().dragging());
    app.handle(Event::mouse_move(wx(180), wy(170)));
    app.handle(Event::mouse_up(wx(180), wy(170), MouseButton::Left));
    CHECK(selection_is(app, 100, 100, 81, 71));
    CHECK(!app.selection().dragging());

    // Neither colour is used or changed.
    CHECK(app.primary_colour() == kBlack);
    CHECK(app.secondary_colour() == kWhite);
    CHECK(same_pixels(app.canvas(), blank));
}

static void choosing_another_tool_drops_the_selection() {
    App app;
    click_tool(app, Tool::Select);
    PixelBuffer before;
    PixelBuffer buffer;
    app.paint(before);
    drag(app, 50, 50, 150, 150);
    app.paint(buffer);

    // The select button again and a click on the toolbox's grey keep it.
    click_tool(app, Tool::Select);
    click(app, 1, 1);
    CHECK(selection_is(app, 50, 50, 101, 101));
    CHECK(!app.needs_repaint());
    // So does picking a colour.
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    CHECK(selection_is(app, 50, 50, 101, 101));
    app.paint(buffer);
    CHECK(buffer.at(wx(50), wy(50)) == SelectionOutline::outline_pixel(wx(50), wy(50)));
    CHECK(buffer.at(wx(50), wy(50)) == kBlackPixel);

    click_tool(app, Tool::Pencil);
    CHECK(!app.selection().active());
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(buffer.at(wx(50), wy(50)) == kWhitePixel);

    // Coming back does not bring it back, and the pencil drew no box.
    drag(app, 300, 300, 310, 300);
    click_tool(app, Tool::Select);
    CHECK(!app.selection().active());
    CHECK(app.canvas().get(305, 300) == kBlack);
    CHECK(app.canvas().get(50, 50) == kWhite);

    // The eyedropper is another tool too: it hands back to the select tool with nothing selected.
    drag(app, 50, 50, 150, 150);
    click_tool(app, Tool::Eyedropper);
    CHECK(!app.selection().active());
    click(app, wx(305), wy(300), MouseButton::Right);
    CHECK(app.tool() == Tool::Select);
    CHECK(app.secondary_colour() == kBlack);
    CHECK(app.primary_colour() == kBlack);
    CHECK(!app.selection().active());
}

static void resizing_the_canvas_drops_the_selection() {
    App app;
    click_tool(app, Tool::Select);
    drag(app, 50, 50, 150, 150);

    // The outline stays while the handle is dragged and goes when the canvas takes its new size.
    app.handle(Event::mouse_down(wx(640) + 2, wy(480) + 2, MouseButton::Left));
    app.handle(Event::mouse_move(wx(100) + 2, wy(100) + 2));
    CHECK(app.resizing());
    CHECK(selection_is(app, 50, 50, 101, 101));
    app.handle(Event::mouse_up(wx(100) + 2, wy(100) + 2, MouseButton::Left));
    CHECK(app.canvas().width() == 100);
    CHECK(app.canvas().height() == 100);
    CHECK(!app.selection().active());

    // On the smaller canvas a new box is held to the new edges.
    PixelBuffer before;
    PixelBuffer buffer;
    app.paint(before);
    app.handle(Event::mouse_down(wx(40), wy(40), MouseButton::Left));
    app.handle(Event::mouse_move(wx(300), wy(300)));
    app.handle(Event::mouse_up(wx(300), wy(300), MouseButton::Left));
    CHECK(selection_is(app, 40, 40, 60, 60));
    app.paint(buffer);
    CHECK(shows_outline(buffer, before, 40, 40, 60, 60));
}

static void outline_stays_inside_a_window_smaller_than_the_canvas() {
    // Just tall enough for the select button to fit above the palette strip.
    App app(300, 260);
    click_tool(app, Tool::Select);
    PixelBuffer before;
    PixelBuffer buffer;
    app.paint(before);

    // The box reaches past the window's right edge and under the palette strip.
    app.handle(Event::mouse_down(wx(20), wy(20), MouseButton::Left));
    app.handle(Event::mouse_move(5000, 5000));
    app.handle(Event::mouse_up(5000, 5000, MouseButton::Left));
    CHECK(selection_is(app, 20, 20, 620, 460));
    app.paint(buffer);
    CHECK(buffer.width == 300);
    CHECK(buffer.height == 260);
    int changed_outside = 0;
    for (int y = 0; y < buffer.height; ++y) {
        for (int x = 0; x < buffer.width; ++x) {
            const bool on_outline =
                y < app.palette_top() && x >= wx(20) && y >= wy(20) && (x == wx(20) || y == wy(20));
            if (on_outline) {
                CHECK(buffer.at(x, y) == SelectionOutline::outline_pixel(x, y));
            } else if (buffer.at(x, y) != before.at(x, y)) {
                ++changed_outside;
            }
        }
    }
    CHECK(changed_outside == 0);
}

int main() {
    select_tool_holds_the_box_between_press_and_mouse();
    outline_is_black_and_white_dashes();
    select_button_is_the_sixth_tool();
    drag_marks_a_box_and_leaves_the_picture_alone();
    outline_shows_on_a_dark_picture();
    box_goes_any_way_from_the_first_corner();
    outline_follows_the_mouse_while_the_button_is_held();
    click_outside_the_box_drops_the_selection();
    new_drag_replaces_the_old_box();
    box_is_held_to_the_canvas();
    either_button_selects_and_the_others_wait();
    choosing_another_tool_drops_the_selection();
    resizing_the_canvas_drops_the_selection();
    outline_stays_inside_a_window_smaller_than_the_canvas();
    return check_result();
}
