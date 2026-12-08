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
using minipaint::PixelBlock;
using minipaint::PixelBuffer;
using minipaint::SelectionOutline;
using minipaint::SelectTool;
using minipaint::Tool;
using minipaint::Toolbox;

static const Colour kRed{255, 0, 0, 255};
static const Colour kBlue{0, 0, 255, 255};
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

static void press_copy(App& app) { app.handle(Event::key_down(Key::C, true)); }
static void press_paste(App& app) { app.handle(Event::key_down(Key::V, true)); }
static void press_cut(App& app) { app.handle(Event::key_down(Key::X, true)); }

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

// What a picture looks like with a box of `from` put down on it somewhere.
static Canvas with_copy(const Canvas& picture, const Canvas& from, int left, int top, int width, int height,
                        int to_left, int to_top) {
    Canvas result = picture;
    copy_box(from, left, top, width, height, result, to_left, to_top);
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

static void copy_takes_the_pixels_of_the_box() {
    Canvas canvas(100, 80);
    fill_with_pattern(canvas);
    const Canvas picture = canvas;
    SelectTool select;
    PixelBlock block;

    // With nothing selected there is nothing to copy.
    CHECK(!select.copy(canvas, block));
    CHECK(block.empty());

    select.press(canvas, 10, 20, kRed);
    select.drag(canvas, 39, 29);
    select.release();
    CHECK(select.copy(canvas, block));
    CHECK(!block.empty());
    CHECK(block.width == 30);
    CHECK(block.height == 10);
    CHECK(block.pixels.size() == 300);
    CHECK(block.pixels[0] == pattern(10, 20));
    CHECK(block.pixels[29] == pattern(39, 20));
    CHECK(block.pixels[30] == pattern(10, 21));
    CHECK(block.pixels[299] == pattern(39, 29));

    // Copying changes neither the picture nor the selection.
    CHECK(same_pixels(canvas, picture));
    CHECK(selection_is(select, 10, 20, 30, 10));
    CHECK(!select.floating());

    // A copy with nothing selected leaves the earlier one alone.
    select.drop(canvas);
    CHECK(!select.copy(canvas, block));
    CHECK(block.width == 30);
    CHECK(block.pixels.size() == 300);

    // A new copy replaces it, here in the middle of dragging a box out.
    select.press(canvas, 50, 50, kRed);
    select.drag(canvas, 53, 51);
    CHECK(select.copy(canvas, block));
    CHECK(select.dragging());
    CHECK(block.width == 4);
    CHECK(block.height == 2);
    CHECK(block.pixels.size() == 8);
    CHECK(block.pixels[7] == pattern(53, 51));
}

static void paste_floats_the_block_in_the_top_left_corner() {
    Canvas canvas(100, 80);
    fill_with_pattern(canvas);
    const Canvas picture = canvas;
    SelectTool select;
    PixelBlock block;

    // Nothing copied: nothing pasted, and the selection there is stays.
    select.press(canvas, 10, 20, kRed);
    select.drag(canvas, 39, 29);
    select.release();
    CHECK(!select.paste(canvas, block));
    CHECK(selection_is(select, 10, 20, 30, 10));

    CHECK(select.copy(canvas, block));
    CHECK(select.paste(canvas, block));
    CHECK(selection_is(select, 0, 0, 30, 10));
    CHECK(select.floating());
    CHECK(!select.dragging());
    CHECK(select.lifted(0, 0) == pattern(10, 20));
    CHECK(select.lifted(29, 9) == pattern(39, 29));
    // The canvas is as it was: the box copied from was not floating, and the pasted one has not landed.
    CHECK(same_pixels(canvas, picture));

    // Moved, it leaves no hole: it came from nowhere.
    CHECK(!select.press(canvas, 5, 5, kRed));
    CHECK(select.drag(canvas, 65, 55));
    select.release();
    CHECK(selection_is(select, 60, 50, 30, 10));
    CHECK(same_pixels(canvas, picture));

    // Dropped, it lands like any floating selection.
    CHECK(select.drop(canvas));
    const Canvas once = with_copy(picture, picture, 10, 20, 30, 10, 60, 50);
    CHECK(same_pixels(canvas, once));

    // The block is still there to paste again, as it was copied, whatever the canvas has become.
    fill_box(canvas, 10, 20, 30, 10, kBlue);
    CHECK(select.paste(canvas, block));
    CHECK(select.drop(canvas));
    Canvas twice = once;
    fill_box(twice, 10, 20, 30, 10, kBlue);
    copy_box(picture, 10, 20, 30, 10, twice, 0, 0);
    CHECK(same_pixels(canvas, twice));
}

static void paste_puts_down_the_selection_there_was() {
    Canvas canvas(100, 80);
    fill_with_pattern(canvas);
    const Canvas picture = canvas;
    SelectTool select;
    PixelBlock block;
    select.press(canvas, 10, 20, kRed);
    select.drag(canvas, 39, 29);
    select.release();
    select.copy(canvas, block);

    // A floating one lands where it is, hole and all, before the new one appears.
    select.press(canvas, 10, 20, kRed);
    select.drag(canvas, 60, 60);
    select.release();
    CHECK(select.paste(canvas, block));
    CHECK(selection_is(select, 0, 0, 30, 10));
    Canvas expected = picture;
    fill_box(expected, 10, 20, 30, 10, kRed);
    copy_box(picture, 10, 20, 30, 10, expected, 60, 60);
    CHECK(same_pixels(canvas, expected));

    // Pasting over a pasted one that has not been moved puts that one down in the corner.
    CHECK(select.paste(canvas, block));
    CHECK(selection_is(select, 0, 0, 30, 10));
    copy_box(picture, 10, 20, 30, 10, expected, 0, 0);
    CHECK(same_pixels(canvas, expected));
}

static void copy_of_a_floating_selection_is_what_floats() {
    Canvas canvas(100, 80);
    fill_with_pattern(canvas);
    const Canvas picture = canvas;
    SelectTool select;
    PixelBlock block;
    select.press(canvas, 10, 20, kRed);
    select.drag(canvas, 29, 39);
    select.release();

    // Moved until most of it hangs over the corner: the copy is still all of it,
    // and not the red hole or the canvas under it.
    select.press(canvas, 25, 35, kRed);
    select.drag(canvas, 0, 0);
    select.release();
    CHECK(selection_is(select, -15, -15, 20, 20));
    CHECK(select.copy(canvas, block));
    CHECK(block.width == 20);
    CHECK(block.height == 20);
    CHECK(block.pixels[0] == pattern(10, 20));
    CHECK(block.pixels[399] == pattern(29, 39));
    CHECK(selection_is(select, -15, -15, 20, 20));
    CHECK(select.floating());

    // Pasted: the hanging one lands, cropped, and the whole block floats in the corner over it.
    CHECK(select.paste(canvas, block));
    Canvas expected = picture;
    fill_box(expected, 10, 20, 20, 20, kRed);
    copy_box(picture, 25, 35, 5, 5, expected, 0, 0);
    CHECK(same_pixels(canvas, expected));
    CHECK(select.drop(canvas));
    copy_box(picture, 10, 20, 20, 20, expected, 0, 0);
    CHECK(same_pixels(canvas, expected));
}

static void pasted_block_larger_than_the_canvas_hangs_over() {
    Canvas canvas(100, 80);
    fill_with_pattern(canvas);
    const Canvas picture = canvas;
    SelectTool select;
    PixelBlock block;
    select.press(canvas, 0, 0, kRed);
    select.drag(canvas, 99, 79);
    select.release();
    select.copy(canvas, block);
    select.drop(canvas);

    canvas.resize(40, 30, kBlue);
    fill_box(canvas, 0, 0, 40, 30, kBlack);
    CHECK(select.paste(canvas, block));
    CHECK(selection_is(select, 0, 0, 100, 80));
    CHECK(select.lifted(99, 79) == pattern(99, 79));
    CHECK(canvas.get(0, 0) == kBlack);
    CHECK(select.drop(canvas));
    Canvas expected = picture;
    expected.resize(40, 30, kBlue);
    CHECK(same_pixels(canvas, expected));
}

static void pasted_pixels_replace_what_is_underneath() {
    Canvas canvas(60, 40);
    fill_box(canvas, 0, 0, 60, 40, kBlack);
    const Colour half_red{255, 0, 0, 128};
    fill_box(canvas, 30, 20, 10, 10, kTransparent);
    fill_box(canvas, 33, 23, 4, 4, half_red);
    SelectTool select;
    PixelBlock block;
    select.press(canvas, 30, 20, kBlue);
    select.drag(canvas, 39, 29);
    select.release();
    select.copy(canvas, block);
    select.paste(canvas, block);
    select.drop(canvas);

    // See-through pixels are put down as they are, not blended with the black under them.
    CHECK(canvas.get(0, 0) == kTransparent);
    CHECK(canvas.get(9, 9) == kTransparent);
    CHECK(canvas.get(3, 3) == half_red);
    CHECK(canvas.get(10, 9) == kBlack);
    CHECK(canvas.get(30, 20) == kTransparent);
}

// An app with the select tool chosen, blue as the secondary colour and a picture to copy parts of.
static void set_up(App& app) {
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    click_tool(app, Tool::Select);
    fill_box(app.canvas(), 100, 100, 100, 50, kBlack);
    fill_box(app.canvas(), 120, 110, 30, 20, kRed);
    fill_box(app.canvas(), 0, 0, 60, 300, kRed);
}

static void ctrl_c_and_ctrl_v_paste_a_floating_copy_in_the_corner() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    PixelBuffer around;
    PixelBuffer buffer;
    app.paint(around);
    CHECK(app.clipboard().empty());

    drag(app, 80, 80, 219, 169);
    app.paint(buffer);

    // Copying shows nothing and changes nothing.
    press_copy(app);
    CHECK(!app.needs_repaint());
    CHECK(app.clipboard().width == 140);
    CHECK(app.clipboard().height == 90);
    CHECK(selection_is(app.selection(), 80, 80, 140, 90));
    CHECK(!app.selection().floating());
    CHECK(same_pixels(app.canvas(), picture));

    // Pasting drops the box copied from and floats the copy in the corner, over what is there.
    press_paste(app);
    CHECK(app.needs_repaint());
    CHECK(app.tool() == Tool::Select);
    CHECK(selection_is(app.selection(), 0, 0, 140, 90));
    CHECK(app.selection().floating());
    CHECK(same_pixels(app.canvas(), picture));
    app.paint(buffer);
    CHECK(window_shows(buffer, around, with_copy(picture, picture, 80, 80, 140, 90, 0, 0), 0, 0, 140, 90));
    CHECK(buffer.at(wx(20), wy(20)) == 0xFF000000);
    CHECK(buffer.at(wx(40), wy(30)) == 0xFFFF0000);
    CHECK(buffer.at(wx(10), wy(10)) == 0xFFFFFFFF); // white that came along, over the red
    CHECK(buffer.at(wx(100), wy(100)) == 0xFF000000); // the block copied from is still there

    // It is a selection like any other: moved, it leaves no hole.
    drag(app, 50, 40, 350, 290);
    CHECK(selection_is(app.selection(), 300, 250, 140, 90));
    CHECK(same_pixels(app.canvas(), picture));
    app.paint(buffer);
    CHECK(window_shows(buffer, around, with_copy(picture, picture, 80, 80, 140, 90, 300, 250), 300, 250, 140, 90));

    // A click outside it puts it down.
    click(app, wx(600), wy(50));
    const Canvas once = with_copy(picture, picture, 80, 80, 140, 90, 300, 250);
    CHECK(!app.selection().active());
    CHECK(same_pixels(app.canvas(), once));

    // The copy is kept: pasted again with nothing selected, and once more over that one.
    press_paste(app);
    CHECK(selection_is(app.selection(), 0, 0, 140, 90));
    CHECK(same_pixels(app.canvas(), once));
    press_paste(app);
    CHECK(selection_is(app.selection(), 0, 0, 140, 90));
    const Canvas twice = with_copy(once, picture, 80, 80, 140, 90, 0, 0);
    CHECK(same_pixels(app.canvas(), twice));
    app.paint(buffer);
    CHECK(window_shows(buffer, around, twice, 0, 0, 140, 90));

    // Deleted, a pasted selection is thrown away.
    app.handle(Event::key_down(Key::Delete));
    CHECK(!app.selection().active());
    CHECK(same_pixels(app.canvas(), twice));
    CHECK(app.clipboard().width == 140);
}

static void keys_without_ctrl_or_without_anything_to_act_on_do_nothing() {
    App app;
    set_up(app);
    PixelBuffer buffer;
    app.paint(buffer);

    // Nothing selected, nothing copied.
    press_copy(app);
    press_paste(app);
    CHECK(app.clipboard().empty());
    CHECK(!app.selection().active());
    CHECK(!app.needs_repaint());

    // C and V alone are not copy and paste.
    drag(app, 100, 100, 149, 149);
    app.paint(buffer);
    app.handle(Event::key_down(Key::C));
    CHECK(app.clipboard().empty());
    press_copy(app);
    app.handle(Event::key_down(Key::V));
    CHECK(selection_is(app.selection(), 100, 100, 50, 50));
    CHECK(!app.selection().floating());
    CHECK(!app.needs_repaint());

    // Ctrl with Delete is still Delete.
    app.handle(Event::key_down(Key::Delete, true));
    CHECK(!app.selection().active());
    CHECK(app.canvas().get(100, 100) == kBlue);

    // A copy with nothing selected keeps the earlier one, taken before the delete.
    press_copy(app);
    CHECK(app.clipboard().width == 50);
    press_paste(app);
    CHECK(app.selection().lifted(0, 0) == kBlack);
    CHECK(app.selection().lifted(20, 10) == kRed);
}

static void paste_chooses_the_select_tool() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    PixelBuffer around;
    PixelBuffer buffer;
    app.paint(around);
    drag(app, 100, 100, 199, 149);
    press_copy(app);

    // With the pencil: the box copied from was dropped when the pencil was chosen.
    click_tool(app, Tool::Pencil);
    CHECK(!app.selection().active());
    app.paint(buffer);
    press_paste(app);
    CHECK(app.needs_repaint());
    CHECK(app.tool() == Tool::Select);
    CHECK(selection_is(app.selection(), 0, 0, 100, 50));
    CHECK(same_pixels(app.canvas(), picture));
    app.paint(buffer);
    CHECK(window_shows(buffer, around, with_copy(picture, picture, 100, 100, 100, 50, 0, 0), 0, 0, 100, 50));
    CHECK(buffer.at(Toolbox::kButtonLeft + 1, Toolbox::button_top(Tool::Select) + 1) == Toolbox::kSelectedFacePixel);
    CHECK(buffer.at(Toolbox::kButtonLeft + 1, Toolbox::button_top(Tool::Pencil) + 1) == Toolbox::kFacePixel);

    // Choosing another tool puts it down, as it does any selection.
    click_tool(app, Tool::Rectangle);
    const Canvas once = with_copy(picture, picture, 100, 100, 100, 50, 0, 0);
    CHECK(same_pixels(app.canvas(), once));

    // With the eyedropper, which would otherwise hand back to the rectangle tool.
    click_tool(app, Tool::Eyedropper);
    press_paste(app);
    CHECK(app.tool() == Tool::Select);
    CHECK(selection_is(app.selection(), 0, 0, 100, 50));
    drag(app, 10, 10, 310, 310);
    CHECK(app.tool() == Tool::Select);
    CHECK(selection_is(app.selection(), 300, 300, 100, 50));
    CHECK(same_pixels(app.canvas(), once));
}

static void paste_puts_down_a_moved_selection_first() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    drag(app, 100, 100, 199, 149);
    drag(app, 150, 120, 450, 320);
    CHECK(selection_is(app.selection(), 400, 300, 100, 50));

    // The copy is of the floating pixels, not of the canvas under them.
    press_copy(app);
    CHECK(app.clipboard().pixels[0] == kBlack);
    press_paste(app);
    CHECK(selection_is(app.selection(), 0, 0, 100, 50));
    Canvas expected = picture;
    fill_box(expected, 100, 100, 100, 50, kBlue);
    copy_box(picture, 100, 100, 100, 50, expected, 400, 300);
    CHECK(same_pixels(app.canvas(), expected));
    click_tool(app, Tool::Pencil);
    copy_box(picture, 100, 100, 100, 50, expected, 0, 0);
    CHECK(same_pixels(app.canvas(), expected));
}

static void copy_and_paste_wait_while_a_mouse_button_is_held() {
    App app;
    set_up(app);

    // While a box is being dragged out, nothing is copied.
    app.handle(Event::mouse_down(wx(100), wy(100), MouseButton::Left));
    app.handle(Event::mouse_move(wx(149), wy(149)));
    press_copy(app);
    CHECK(app.clipboard().empty());
    app.handle(Event::mouse_up(wx(149), wy(149), MouseButton::Left));
    press_copy(app);
    CHECK(app.clipboard().width == 50);

    // While it is being moved, nothing is pasted.
    app.handle(Event::mouse_down(wx(120), wy(120), MouseButton::Left));
    app.handle(Event::mouse_move(wx(320), wy(320)));
    press_paste(app);
    CHECK(selection_is(app.selection(), 300, 300, 50, 50));
    CHECK(app.selection().dragging());
    app.handle(Event::mouse_up(wx(320), wy(320), MouseButton::Left));

    // Nor in the middle of a pencil stroke.
    click_tool(app, Tool::Pencil);
    app.handle(Event::mouse_down(wx(400), wy(10), MouseButton::Left));
    press_paste(app);
    CHECK(app.tool() == Tool::Pencil);
    CHECK(!app.selection().active());
    app.handle(Event::mouse_move(wx(410), wy(10)));
    app.handle(Event::mouse_up(wx(410), wy(10), MouseButton::Left));
    CHECK(app.canvas().get(405, 10) == kBlack);
}

static void ctrl_x_copies_the_box_and_then_deletes_it() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    PixelBuffer buffer;
    drag(app, 80, 80, 219, 169);
    app.paint(buffer);

    // The same as Ctrl+C and then Delete, to the pixel.
    App two_steps;
    set_up(two_steps);
    drag(two_steps, 80, 80, 219, 169);
    press_copy(two_steps);
    two_steps.handle(Event::key_down(Key::Delete));

    press_cut(app);
    CHECK(app.needs_repaint());
    CHECK(!app.selection().active());
    CHECK(app.tool() == Tool::Select);
    CHECK(app.clipboard().width == 140);
    CHECK(app.clipboard().height == 90);
    CHECK(app.clipboard().pixels == two_steps.clipboard().pixels);
    CHECK(app.clipboard().pixels[20 * 140 + 20] == kBlack);
    Canvas wiped = picture;
    fill_box(wiped, 80, 80, 140, 90, kBlue);
    CHECK(same_pixels(app.canvas(), wiped));
    CHECK(same_pixels(app.canvas(), two_steps.canvas()));
    CHECK(app.undo_steps() == two_steps.undo_steps());
    CHECK(app.redo_steps() == 0);
    PixelBuffer two_steps_buffer;
    app.paint(buffer);
    two_steps.paint(two_steps_buffer);
    CHECK(buffer.pixels == two_steps_buffer.pixels);
    CHECK(buffer.at(wx(100), wy(100)) == 0xFF0000FF);

    // What was cut can be pasted, more than once.
    press_paste(app);
    CHECK(selection_is(app.selection(), 0, 0, 140, 90));
    CHECK(same_pixels(app.canvas(), wiped));
    drag(app, 10, 10, 310, 210);
    press_paste(app);
    click_tool(app, Tool::Pencil);
    Canvas expected = wiped;
    copy_box(picture, 80, 80, 140, 90, expected, 300, 200);
    copy_box(picture, 80, 80, 140, 90, expected, 0, 0);
    CHECK(same_pixels(app.canvas(), expected));
}

static void ctrl_x_on_a_floating_selection_takes_it_off_the_picture() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    drag(app, 100, 100, 199, 149);
    drag(app, 150, 120, 450, 320);
    CHECK(app.selection().floating());

    // The floating pixels are copied and thrown away; the hole stays and nothing lands.
    press_cut(app);
    CHECK(!app.selection().active());
    CHECK(app.clipboard().width == 100);
    CHECK(app.clipboard().pixels[0] == kBlack);
    CHECK(app.clipboard().pixels[10 * 100 + 20] == kRed);
    Canvas holed = picture;
    fill_box(holed, 100, 100, 100, 50, kBlue);
    CHECK(same_pixels(app.canvas(), holed));

    // A pasted selection can be cut again: it is gone, and the copy is the same.
    press_paste(app);
    CHECK(app.selection().floating());
    press_cut(app);
    CHECK(!app.selection().active());
    CHECK(app.clipboard().width == 100);
    CHECK(app.clipboard().pixels[0] == kBlack);
    CHECK(same_pixels(app.canvas(), holed));
}

static void ctrl_x_with_nothing_to_cut_does_nothing() {
    App app;
    set_up(app);
    const Canvas picture = app.canvas();
    PixelBuffer buffer;
    app.paint(buffer);

    // Nothing selected.
    press_cut(app);
    CHECK(app.clipboard().empty());
    CHECK(!app.needs_repaint());

    // X alone is not cut.
    drag(app, 100, 100, 149, 149);
    app.paint(buffer);
    app.handle(Event::key_down(Key::X));
    CHECK(app.clipboard().empty());
    CHECK(selection_is(app.selection(), 100, 100, 50, 50));
    CHECK(!app.needs_repaint());
    CHECK(same_pixels(app.canvas(), picture));

    // While the mouse button is held it waits: here in the middle of a move.
    app.handle(Event::mouse_down(wx(120), wy(120), MouseButton::Left));
    app.handle(Event::mouse_move(wx(130), wy(120)));
    press_cut(app);
    CHECK(app.clipboard().empty());
    CHECK(selection_is(app.selection(), 110, 100, 50, 50));
    app.handle(Event::mouse_up(wx(130), wy(120), MouseButton::Left));
    press_cut(app);
    CHECK(app.clipboard().width == 50);
    CHECK(!app.selection().active());

    // With nothing selected, a second cut keeps the copy and changes nothing.
    const Canvas after = app.canvas();
    app.paint(buffer);
    press_cut(app);
    CHECK(app.clipboard().width == 50);
    CHECK(app.clipboard().pixels[0] == kBlack);
    CHECK(!app.needs_repaint());
    CHECK(same_pixels(app.canvas(), after));
}

int main() {
    copy_takes_the_pixels_of_the_box();
    paste_floats_the_block_in_the_top_left_corner();
    paste_puts_down_the_selection_there_was();
    copy_of_a_floating_selection_is_what_floats();
    pasted_block_larger_than_the_canvas_hangs_over();
    pasted_pixels_replace_what_is_underneath();
    ctrl_c_and_ctrl_v_paste_a_floating_copy_in_the_corner();
    keys_without_ctrl_or_without_anything_to_act_on_do_nothing();
    paste_chooses_the_select_tool();
    paste_puts_down_a_moved_selection_first();
    copy_and_paste_wait_while_a_mouse_button_is_held();
    ctrl_x_copies_the_box_and_then_deletes_it();
    ctrl_x_on_a_floating_selection_takes_it_off_the_picture();
    ctrl_x_with_nothing_to_cut_does_nothing();
    return check_result();
}
