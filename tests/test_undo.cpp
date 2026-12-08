#include <cstddef>
#include <cstdint>

#include "check.h"
#include "core/tools.h"
#include "ui/app.h"
#include "ui/palette.h"
#include "ui/resize.h"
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
using minipaint::ShapeStyle;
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

static void click_style(App& app, ShapeStyle style) {
    click(app, Toolbox::kButtonLeft + Toolbox::kButtonSize / 2, Toolbox::style_top(style) + Toolbox::kButtonSize / 2);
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

static void press_undo(App& app) { app.handle(Event::key_down(Key::Z, true)); }
static void press_redo(App& app) { app.handle(Event::key_down(Key::Y, true)); }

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

// Gives the canvas a colour that is different at every position up to
// 256 x 256, see-through in places, as an opened picture might be.
static void fill_with_pattern(Canvas& canvas) {
    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            canvas.set(x, y,
                       Colour{static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y),
                              static_cast<std::uint8_t>(x ^ y), static_cast<std::uint8_t>(255 - (x + y) % 3 * 100)});
        }
    }
}

static void ctrl_z_takes_back_the_last_stroke() {
    App app;
    const Canvas blank = app.canvas();
    PixelBuffer blank_window;
    app.paint(blank_window);
    CHECK(app.undo_steps() == 0);

    drag(app, 50, 50, 350, 350);
    CHECK(count(app.canvas(), kBlack) == 301);
    CHECK(app.undo_steps() == 1);
    PixelBuffer window;
    app.paint(window);
    CHECK(!app.needs_repaint());

    press_undo(app);
    CHECK(same_pixels(app.canvas(), blank));
    CHECK(app.undo_steps() == 0);
    CHECK(app.needs_repaint());
    app.paint(window);
    CHECK(window.pixels == blank_window.pixels);
    CHECK(app.tool() == Tool::Pencil);
}

static void a_stroke_of_many_moves_is_one_step() {
    App app;
    const Canvas blank = app.canvas();
    app.handle(Event::mouse_down(wx(10), wy(10), MouseButton::Left));
    app.handle(Event::mouse_move(wx(100), wy(10)));
    app.handle(Event::mouse_move(wx(100), wy(100)));
    app.handle(Event::mouse_move(wx(50), wy(5))); // back across the first leg
    app.handle(Event::mouse_move(wx(50), wy(5)));
    app.handle(Event::mouse_up(wx(10), wy(100), MouseButton::Left));
    CHECK(app.undo_steps() == 1);
    CHECK(count(app.canvas(), kBlack) > 300);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), blank));
}

static void each_ctrl_z_takes_back_one_stroke_latest_first() {
    App app;
    const Canvas blank = app.canvas();
    click_swatch(app, kRedSwatch);
    click_swatch(app, kBlueSwatch, MouseButton::Right);

    drag(app, 50, 50, 350, 350);
    const Canvas one = app.canvas();
    drag(app, 350, 50, 50, 350, MouseButton::Right); // crosses the first at 200,200
    const Canvas two = app.canvas();
    click(app, wx(200), wy(100)); // a click is a stroke of one pixel
    CHECK(app.undo_steps() == 3);
    CHECK(app.canvas().get(200, 200) == kBlue);
    CHECK(app.canvas().get(200, 100) == kRed);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), two));
    press_undo(app);
    CHECK(same_pixels(app.canvas(), one));
    CHECK(app.canvas().get(200, 200) == kRed); // the first stroke is whole again where they crossed
    press_undo(app);
    CHECK(same_pixels(app.canvas(), blank));
    CHECK(app.undo_steps() == 0);

    // The colours are not part of what is undone.
    CHECK(app.primary_colour() == kRed);
    CHECK(app.secondary_colour() == kBlue);
}

static void ctrl_z_with_nothing_to_undo_does_nothing() {
    App app;
    const Canvas blank = app.canvas();
    PixelBuffer window;
    app.paint(window);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), blank));
    CHECK(!app.needs_repaint());

    drag(app, 50, 50, 350, 350);
    press_undo(app);
    app.paint(window);
    press_undo(app); // the one stroke is already taken back
    CHECK(same_pixels(app.canvas(), blank));
    CHECK(!app.needs_repaint());
}

static void z_without_ctrl_does_nothing() {
    App app;
    drag(app, 50, 50, 350, 350);
    const Canvas drawn = app.canvas();
    PixelBuffer window;
    app.paint(window);

    app.handle(Event::key_down(Key::Z));
    CHECK(same_pixels(app.canvas(), drawn));
    CHECK(app.undo_steps() == 1);
    CHECK(!app.needs_repaint());
}

static void ctrl_z_waits_while_a_stroke_is_being_drawn() {
    App app;
    const Canvas blank = app.canvas();
    drag(app, 10, 10, 100, 10);
    const Canvas one = app.canvas();

    app.handle(Event::mouse_down(wx(10), wy(50), MouseButton::Left));
    app.handle(Event::mouse_move(wx(100), wy(50)));
    press_undo(app); // ignored: the button is down
    CHECK(app.canvas().get(10, 10) == kBlack);
    CHECK(app.canvas().get(100, 50) == kBlack);
    app.handle(Event::mouse_move(wx(100), wy(90)));
    app.handle(Event::mouse_up(wx(100), wy(90), MouseButton::Left));
    CHECK(app.undo_steps() == 2);

    press_undo(app); // the whole second stroke, both parts
    CHECK(same_pixels(app.canvas(), one));
    press_undo(app);
    CHECK(same_pixels(app.canvas(), blank));
}

static void a_stroke_drawn_after_an_undo_is_the_next_one_undone() {
    App app;
    const Canvas blank = app.canvas();
    drag(app, 10, 10, 100, 10);
    const Canvas one = app.canvas();
    drag(app, 10, 20, 100, 20);
    press_undo(app);
    drag(app, 10, 30, 100, 30);
    CHECK(app.undo_steps() == 2);
    CHECK(app.canvas().get(50, 20) == kWhite);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), one));
    press_undo(app);
    CHECK(same_pixels(app.canvas(), blank));
}

static void undo_puts_back_exactly_what_was_under_the_stroke() {
    App app;
    app.canvas().resize(200, 150, kWhite);
    fill_with_pattern(app.canvas());
    const Canvas picture = app.canvas();

    click_swatch(app, kTransparentSwatch);
    drag(app, 5, 5, 190, 140); // a see-through stroke
    click_swatch(app, kRedSwatch, MouseButton::Right);
    drag(app, 190, 5, 5, 140, MouseButton::Right);
    CHECK(app.canvas().get(5, 5) == kTransparent);
    CHECK(app.canvas().get(190, 5) == kRed);

    press_undo(app);
    CHECK(app.canvas().get(5, 5) == kTransparent);
    CHECK(app.canvas().get(190, 5) == picture.get(190, 5));
    press_undo(app);
    CHECK(same_pixels(app.canvas(), picture));
}

static void a_stroke_cut_off_at_the_canvas_edge_is_taken_back() {
    App app;
    const Canvas blank = app.canvas();
    drag(app, 320, 240, 672, 292); // ends in the grey right of the canvas
    CHECK(app.canvas().get(639, 287) == kBlack);
    CHECK(app.undo_steps() == 1);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), blank));
}

static void a_stroke_that_changes_nothing_is_not_a_step() {
    App app;
    const Canvas blank = app.canvas();
    drag(app, 10, 10, 100, 10);
    const Canvas one = app.canvas();

    drag(app, 10, 50, 100, 50, MouseButton::Right); // white on white
    drag(app, 20, 10, 80, 10);                      // black on black
    CHECK(same_pixels(app.canvas(), one));
    CHECK(app.undo_steps() == 1);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), blank));
}

static void a_stroke_partly_over_its_own_colour_puts_back_only_what_it_changed() {
    App app;
    drag(app, 10, 10, 100, 10);
    const Canvas one = app.canvas();
    drag(app, 50, 10, 150, 10); // half over the first
    CHECK(count(app.canvas(), kBlack) == 141);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), one));
}

static void what_changes_no_pixel_keeps_the_strokes() {
    App app;
    const Canvas blank = app.canvas();
    drag(app, 50, 50, 350, 350);

    click_swatch(app, kRedSwatch);
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    app.handle(Event::window_resized(1000, 700));
    click_tool(app, Tool::Eyedropper);
    click(app, wx(200), wy(200)); // picks black and goes back to the pencil
    click_tool(app, Tool::Line);
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 300, 200);           // marks a box
    click(app, wx(150), wy(150));            // a click inside it
    app.handle(Event::key_down(Key::C, true)); // copies it
    click(app, wx(400), wy(400));            // drops it
    // The resize handle, let go where it was grabbed.
    click(app, wx(640) + 3, wy(480) + 3);
    CHECK(app.undo_steps() == 1);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), blank));
}

// The five shapes: each tool with each style it has.
struct ShapeChoice {
    Tool tool;
    ShapeStyle style;
};
static const ShapeChoice kShapes[] = {{Tool::Line, ShapeStyle::Outline},
                                      {Tool::Rectangle, ShapeStyle::Outline},
                                      {Tool::Rectangle, ShapeStyle::Filled},
                                      {Tool::Ellipse, ShapeStyle::Outline},
                                      {Tool::Ellipse, ShapeStyle::Filled}};

static void choose(App& app, ShapeChoice shape) {
    click_tool(app, shape.tool);
    if (Toolbox::has_styles(shape.tool)) {
        click_style(app, shape.style);
    }
}

static void ctrl_z_goes_back_through_shapes_and_strokes_in_turn() {
    for (const ShapeChoice shape : kShapes) {
        App app;
        app.canvas().resize(200, 150, kWhite);
        fill_with_pattern(app.canvas());
        const Canvas picture = app.canvas();
        click_swatch(app, kRedSwatch);
        click_swatch(app, kBlueSwatch, MouseButton::Right);

        drag(app, 10, 10, 180, 140);
        const Canvas with_stroke = app.canvas();
        choose(app, shape);
        drag(app, 170, 20, 30, 120, MouseButton::Right); // across the stroke
        const Canvas with_shape = app.canvas();
        CHECK(!same_pixels(with_shape, with_stroke));
        CHECK(app.undo_steps() == 2);
        click_tool(app, Tool::Pencil);
        drag(app, 100, 5, 100, 145); // across both
        CHECK(app.undo_steps() == 3);

        press_undo(app);
        CHECK(same_pixels(app.canvas(), with_shape));
        press_undo(app);
        CHECK(same_pixels(app.canvas(), with_stroke));
        press_undo(app);
        CHECK(same_pixels(app.canvas(), picture));
        CHECK(app.undo_steps() == 0);
        press_undo(app);
        CHECK(same_pixels(app.canvas(), picture));
    }
}

static void shapes_drawn_one_after_another_are_taken_back_one_at_a_time() {
    App app;
    const Canvas blank = app.canvas();
    Canvas after[5] = {blank, blank, blank, blank, blank};
    int drawn = 0;
    for (const ShapeChoice shape : kShapes) {
        choose(app, shape);
        // Each over part of the one before.
        drag(app, 40 + drawn * 60, 40 + drawn * 40, 240 + drawn * 60, 200 + drawn * 40);
        after[drawn] = app.canvas();
        ++drawn;
    }
    CHECK(app.undo_steps() == 5);

    // The tool and style in use are those of the last shape, whichever is undone.
    for (int left = 4; left >= 1; --left) {
        press_undo(app);
        CHECK(same_pixels(app.canvas(), after[left - 1]));
    }
    press_undo(app);
    CHECK(same_pixels(app.canvas(), blank));
    CHECK(app.tool() == Tool::Ellipse);
    CHECK(app.shape_style() == ShapeStyle::Filled);
}

static void a_shape_reaching_off_the_canvas_is_taken_back() {
    for (const ShapeChoice shape : kShapes) {
        App app;
        app.canvas().resize(200, 150, kWhite);
        fill_with_pattern(app.canvas());
        const Canvas picture = app.canvas();
        choose(app, shape);
        // Let go in the grey, right of the canvas and below it.
        drag(app, 60, 50, 420, 330);
        CHECK(!same_pixels(app.canvas(), picture));
        CHECK(app.undo_steps() == 1);

        press_undo(app);
        CHECK(same_pixels(app.canvas(), picture));
    }
}

static void a_filled_shape_over_the_whole_canvas_is_taken_back() {
    App app;
    fill_with_pattern(app.canvas());
    const Canvas picture = app.canvas();
    click_swatch(app, kTransparentSwatch);
    choose(app, {Tool::Rectangle, ShapeStyle::Filled});
    drag(app, 0, 0, 639, 479);
    CHECK(count(app.canvas(), kTransparent) == 640 * 480);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), picture));
}

static void a_shape_that_changes_nothing_is_not_a_step() {
    App app;
    const Canvas blank = app.canvas();
    drag(app, 10, 10, 100, 10);
    const Canvas one = app.canvas();
    choose(app, {Tool::Rectangle, ShapeStyle::Filled});
    drag(app, 200, 200, 300, 300, MouseButton::Right); // white on white
    CHECK(same_pixels(app.canvas(), one));
    CHECK(app.undo_steps() == 1);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), blank));
}

static void ctrl_z_waits_while_a_shape_is_dragged_out() {
    App app;
    const Canvas blank = app.canvas();
    drag(app, 10, 10, 100, 10);
    const Canvas one = app.canvas();
    click_tool(app, Tool::Line);

    app.handle(Event::mouse_down(wx(50), wy(50), MouseButton::Left));
    app.handle(Event::mouse_move(wx(300), wy(200)));
    press_undo(app); // ignored: the button is down
    CHECK(same_pixels(app.canvas(), one));
    CHECK(app.undo_steps() == 1);
    app.handle(Event::mouse_up(wx(300), wy(200), MouseButton::Left));
    CHECK(app.canvas().get(300, 200) == kBlack);
    CHECK(app.undo_steps() == 2);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), one));
    press_undo(app);
    CHECK(same_pixels(app.canvas(), blank));
}

static void the_window_shows_the_picture_without_the_undone_shape() {
    App app;
    PixelBuffer blank_window;
    choose(app, {Tool::Ellipse, ShapeStyle::Filled});
    app.paint(blank_window);
    drag(app, 100, 100, 400, 300);
    PixelBuffer window;
    app.paint(window);
    CHECK(window.pixels != blank_window.pixels);

    press_undo(app);
    CHECK(app.needs_repaint());
    app.paint(window);
    CHECK(window.pixels == blank_window.pixels);
}

// Three steps to forget: a pencil stroke and a line across it, which can be
// undone, and a second stroke, already undone, which can be redone. The
// pencil is chosen afterwards.
static void stroke_and_line(App& app) {
    drag(app, 50, 50, 350, 350);
    click_tool(app, Tool::Line);
    drag(app, 300, 60, 60, 300);
    click_tool(app, Tool::Pencil);
    drag(app, 60, 50, 360, 350);
    press_undo(app);
    CHECK(app.undo_steps() == 2);
    CHECK(app.redo_steps() == 1);
}

// Drags the corner handle of a canvas to make it another size.
static void resize_canvas(App& app, int width, int height) {
    const int grab_x = wx(app.canvas().width()) + 3;
    const int grab_y = wy(app.canvas().height()) + 3;
    app.handle(Event::mouse_down(grab_x, grab_y, MouseButton::Left));
    app.handle(Event::mouse_move(wx(width) + 3, wy(height) + 3));
    app.handle(Event::mouse_up(wx(width) + 3, wy(height) + 3, MouseButton::Left));
}

static void ctrl_z_brings_back_what_a_shrink_cropped_off() {
    App app;
    app.canvas().resize(200, 150, kWhite);
    fill_with_pattern(app.canvas());
    const Canvas picture = app.canvas();
    PixelBuffer picture_window;
    app.paint(picture_window);

    resize_canvas(app, 120, 60);
    CHECK(app.canvas().width() == 120);
    CHECK(app.canvas().height() == 60);
    CHECK(app.undo_steps() == 1);
    const Canvas cropped = app.canvas();
    PixelBuffer window;
    app.paint(window);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), picture));
    CHECK(app.undo_steps() == 0);
    CHECK(app.redo_steps() == 1);
    CHECK(app.needs_repaint());
    app.paint(window);
    CHECK(window.pixels == picture_window.pixels); // the handle is back at the old corner too

    press_redo(app);
    CHECK(same_pixels(app.canvas(), cropped));
    press_undo(app);
    CHECK(same_pixels(app.canvas(), picture));
}

static void a_resize_in_any_direction_is_undone_and_redone() {
    // Smaller both ways, larger both ways, wider but lower, narrower but higher, and one way only.
    const int sizes[][2] = {{120, 60}, {300, 260}, {300, 60}, {120, 260}, {200, 60}, {120, 150}, {200, 260}, {1, 1}};
    for (const auto& size : sizes) {
        App app;
        app.canvas().resize(200, 150, kWhite);
        fill_with_pattern(app.canvas());
        const Canvas picture = app.canvas();
        click_swatch(app, kBlueSwatch, MouseButton::Right);

        resize_canvas(app, size[0], size[1]);
        CHECK(app.canvas().width() == size[0]);
        CHECK(app.canvas().height() == size[1]);
        const Canvas resized = app.canvas();
        if (size[0] > 200) {
            CHECK(resized.get(size[0] - 1, 0) == kBlue); // new area takes the secondary colour
        }

        // New area comes back in the colour it was given, whatever the secondary colour is by then.
        click_swatch(app, kRedSwatch, MouseButton::Right);
        for (int round = 0; round < 2; ++round) {
            press_undo(app);
            CHECK(same_pixels(app.canvas(), picture));
            press_redo(app);
            CHECK(same_pixels(app.canvas(), resized));
        }
    }
}

static void ctrl_z_goes_back_through_a_resize_to_what_was_drawn_before_it() {
    App app;
    const Canvas blank = app.canvas();
    stroke_and_line(app);
    const Canvas drawn = app.canvas();
    CHECK(app.redo_steps() == 1);

    // A resize is a new step: what was undone before it cannot be redone.
    resize_canvas(app, 300, 200);
    const Canvas cropped = app.canvas();
    CHECK(app.undo_steps() == 3);
    CHECK(app.redo_steps() == 0);
    drag(app, 5, 5, 290, 190);
    click_tool(app, Tool::Rectangle);
    drag(app, 250, 150, 400, 300); // reaches off the smaller canvas
    const Canvas all = app.canvas();
    resize_canvas(app, 500, 400);
    const Canvas grown = app.canvas();
    drag(app, 320, 220, 480, 380); // in the new area
    const Canvas last = app.canvas();
    CHECK(app.undo_steps() == 7);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), grown));
    press_undo(app);
    CHECK(same_pixels(app.canvas(), all));
    press_undo(app);
    press_undo(app);
    CHECK(same_pixels(app.canvas(), cropped));
    press_undo(app);
    CHECK(same_pixels(app.canvas(), drawn));
    press_undo(app);
    press_undo(app);
    CHECK(same_pixels(app.canvas(), blank));
    CHECK(app.undo_steps() == 0);

    for (int step = 0; step < 3; ++step) {
        press_redo(app);
    }
    CHECK(same_pixels(app.canvas(), cropped));
    for (int step = 0; step < 3; ++step) {
        press_redo(app);
    }
    CHECK(same_pixels(app.canvas(), grown));
    press_redo(app);
    CHECK(same_pixels(app.canvas(), last));
    CHECK(app.redo_steps() == 0);
}

static void a_resize_to_the_same_size_is_not_a_step() {
    App app;
    drag(app, 50, 50, 350, 350);
    drag(app, 50, 60, 350, 360);
    press_undo(app);

    // Dragged away and back before letting go.
    app.handle(Event::mouse_down(wx(640) + 3, wy(480) + 3, MouseButton::Left));
    app.handle(Event::mouse_move(wx(300) + 3, wy(200) + 3));
    app.handle(Event::mouse_up(wx(640) + 3, wy(480) + 3, MouseButton::Left));
    CHECK(app.undo_steps() == 1);
    CHECK(app.redo_steps() == 1);
}

static void ctrl_z_waits_while_the_handle_is_dragged() {
    App app;
    drag(app, 50, 50, 350, 350);
    const Canvas drawn = app.canvas();

    app.handle(Event::mouse_down(wx(640) + 3, wy(480) + 3, MouseButton::Left));
    app.handle(Event::mouse_move(wx(300) + 3, wy(200) + 3));
    press_undo(app); // ignored: the button is down
    CHECK(same_pixels(app.canvas(), drawn));
    app.handle(Event::mouse_up(wx(300) + 3, wy(200) + 3, MouseButton::Left));
    CHECK(app.canvas().width() == 300);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), drawn));
}

static void undoing_a_resize_drops_the_selection() {
    App app;
    resize_canvas(app, 700, 520);
    click_tool(app, Tool::Select);
    drag(app, 600, 400, 690, 510); // partly in the new area
    CHECK(app.selection().active());

    press_undo(app);
    CHECK(app.canvas().width() == 640);
    CHECK(!app.selection().active());
    CHECK(app.tool() == Tool::Select);

    // And redoing one does.
    drag(app, 100, 100, 300, 200);
    press_redo(app);
    CHECK(app.canvas().width() == 700);
    CHECK(!app.selection().active());
}

static void undoing_a_stroke_keeps_the_selection() {
    App app;
    drag(app, 50, 50, 350, 350);
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 300, 200);

    press_undo(app);
    CHECK(app.selection().active());
    CHECK(app.selection().left() == 100);
    press_redo(app);
    CHECK(app.selection().active());
}

static void a_resize_that_puts_a_moved_selection_down_makes_two_steps() {
    App app;
    click_tool(app, Tool::Rectangle);
    click_style(app, ShapeStyle::Filled);
    drag(app, 100, 100, 199, 149);
    const Canvas drawn = app.canvas();
    click_tool(app, Tool::Select);
    drag(app, 80, 80, 219, 169);
    drag(app, 100, 100, 500, 380); // moved to the bottom-right
    CHECK(app.selection().floating());
    CHECK(app.undo_steps() == 1);

    // The resize puts the selection down, which ends the move, and then crops.
    resize_canvas(app, 300, 200);
    CHECK(app.undo_steps() == 3);
    press_undo(app);
    CHECK(app.canvas().width() == 640);
    CHECK(app.canvas().height() == 480);
    CHECK(app.canvas().get(500, 400) == kBlack); // the block, where it was put down
    CHECK(app.canvas().get(150, 120) == kWhite); // the hole it left
    CHECK(count(app.canvas(), kBlack) == 100 * 50);
    press_undo(app);
    CHECK(same_pixels(app.canvas(), drawn));
    CHECK(app.undo_steps() == 1);
}

// A 200 x 150 picture with a stroke across it, which is one step, and a
// second stroke that has been undone and can be redone. The select tool is
// chosen.
static void picture_to_move_in(App& app) {
    app.canvas().resize(200, 150, kWhite);
    fill_with_pattern(app.canvas());
    drag(app, 10, 10, 180, 140);
    drag(app, 180, 10, 10, 140);
    press_undo(app);
    click_tool(app, Tool::Select);
    CHECK(app.undo_steps() == 1);
    CHECK(app.redo_steps() == 1);
}

static void ctrl_z_puts_a_moved_selection_back_where_it_was() {
    App app;
    app.canvas().resize(200, 150, kWhite);
    fill_with_pattern(app.canvas());
    const Canvas picture = app.canvas();
    drag(app, 10, 10, 180, 140);
    const Canvas with_stroke = app.canvas();
    click_tool(app, Tool::Select);
    PixelBuffer window_before;
    app.paint(window_before);

    drag(app, 30, 20, 89, 59);   // marks a box: no step
    click(app, wx(50), wy(40));  // takes hold of it and lets go: no step
    CHECK(app.undo_steps() == 1);
    drag(app, 50, 40, 130, 100); // moves it
    CHECK(app.selection().floating());
    CHECK(app.undo_steps() == 1); // not a step until it is put down
    click(app, wx(5), wy(145));
    CHECK(!app.selection().active());
    CHECK(app.undo_steps() == 2);
    const Canvas moved = app.canvas();
    CHECK(moved.get(30, 20) == kWhite);              // the hole
    CHECK(moved.get(110, 80) == picture.get(30, 20)); // the box's corner, 80 right and 60 down
    PixelBuffer window;
    app.paint(window);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), with_stroke));
    CHECK(!app.selection().active());
    CHECK(app.needs_repaint());
    app.paint(window);
    CHECK(window.pixels == window_before.pixels);

    // Then on to what was drawn before the move.
    press_undo(app);
    CHECK(same_pixels(app.canvas(), picture));

    press_redo(app);
    press_redo(app);
    CHECK(same_pixels(app.canvas(), moved));
    CHECK(!app.selection().active());
    CHECK(app.undo_steps() == 2);
    CHECK(app.redo_steps() == 0);
}

static void a_move_of_several_drags_is_one_step() {
    App app;
    picture_to_move_in(app);
    const Canvas before = app.canvas();
    drag(app, 30, 20, 89, 59);
    drag(app, 50, 40, 130, 100);
    drag(app, 130, 100, 60, 45); // back over its own hole
    drag(app, 60, 45, 63, 43);
    click(app, wx(5), wy(145));
    const Canvas moved = app.canvas();
    CHECK(moved.get(43, 23) == before.get(30, 20)); // 13 right and 3 down in all
    CHECK(app.undo_steps() == 2);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), before));
    press_redo(app);
    CHECK(same_pixels(app.canvas(), moved));
}

static void every_way_of_putting_a_moved_selection_down_makes_the_step() {
    // A click outside the box, a new box started outside it, another tool, and the eyedropper.
    for (int way = 0; way < 4; ++way) {
        App app;
        picture_to_move_in(app);
        const Canvas before = app.canvas();
        drag(app, 30, 20, 89, 59);
        drag(app, 50, 40, 130, 100);
        const Canvas held = app.canvas(); // with the hole
        switch (way) {
        case 0:
            click(app, wx(5), wy(145));
            break;
        case 1:
            drag(app, 5, 100, 60, 145);
            CHECK(app.selection().active());
            break;
        case 2:
            click_tool(app, Tool::Pencil);
            break;
        default:
            click_tool(app, Tool::Eyedropper);
            break;
        }
        CHECK(!app.selection().floating());
        CHECK(app.undo_steps() == 2);
        CHECK(app.redo_steps() == 0); // a move is a new step: what was undone before it is gone
        const Canvas moved = app.canvas();
        CHECK(!same_pixels(moved, held));

        press_undo(app);
        CHECK(same_pixels(app.canvas(), before));
        press_redo(app);
        CHECK(same_pixels(app.canvas(), moved));
    }
}

static void ctrl_z_while_the_selection_floats_takes_the_move_back() {
    App app;
    picture_to_move_in(app);
    const Canvas before = app.canvas();
    PixelBuffer window_before;
    app.paint(window_before);
    drag(app, 30, 20, 89, 59);
    drag(app, 50, 40, 130, 100);
    drag(app, 130, 100, 140, 90);
    CHECK(app.selection().floating());
    CHECK(app.undo_steps() == 1);
    PixelBuffer window;
    app.paint(window);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), before)); // the stroke before the move is still there
    CHECK(!app.selection().active());
    CHECK(app.undo_steps() == 1);
    CHECK(app.redo_steps() == 1);
    CHECK(app.needs_repaint());
    app.paint(window);
    CHECK(window.pixels == window_before.pixels);

    // Redo brings the move back, put down where the box was floating.
    press_redo(app);
    CHECK(!app.selection().active());
    CHECK(app.canvas().get(30, 20) == kWhite);
    CHECK(app.canvas().get(120, 70) == before.get(30, 20)); // 90 right and 50 down
    CHECK(app.undo_steps() == 2);
    press_undo(app);
    CHECK(same_pixels(app.canvas(), before));
}

static void ctrl_y_does_nothing_while_the_selection_floats() {
    App app;
    picture_to_move_in(app);
    drag(app, 30, 20, 89, 59);
    drag(app, 50, 40, 130, 100);
    const Canvas held = app.canvas();
    PixelBuffer window;
    app.paint(window);

    press_redo(app); // the undone stroke stays undone
    CHECK(same_pixels(app.canvas(), held));
    CHECK(app.selection().floating());
    CHECK(!app.needs_repaint());

    click(app, wx(5), wy(145));
    const Canvas moved = app.canvas();
    press_redo(app);
    CHECK(same_pixels(app.canvas(), moved));
}

static void a_selection_put_back_where_it_was_lifted_is_not_a_step() {
    App app;
    picture_to_move_in(app);
    const Canvas before = app.canvas();
    drag(app, 30, 20, 89, 59);
    drag(app, 50, 40, 130, 100);
    drag(app, 130, 100, 50, 40);
    CHECK(app.selection().floating());
    CHECK(!same_pixels(app.canvas(), before)); // the hole, under the floating pixels

    // Ctrl+Z ends the move, which changed nothing, and goes no further back.
    press_undo(app);
    CHECK(!app.selection().active());
    CHECK(same_pixels(app.canvas(), before));
    CHECK(app.undo_steps() == 1);
    CHECK(app.redo_steps() == 1);

    // Put down by a click, the same.
    drag(app, 30, 20, 89, 59);
    drag(app, 50, 40, 130, 100);
    drag(app, 130, 100, 50, 40);
    click(app, wx(5), wy(145));
    CHECK(same_pixels(app.canvas(), before));
    CHECK(app.undo_steps() == 1);
    CHECK(app.redo_steps() == 1);
}

static void ctrl_z_waits_while_the_selection_is_dragged() {
    App app;
    picture_to_move_in(app);
    const Canvas before = app.canvas();
    drag(app, 30, 20, 89, 59);
    app.handle(Event::mouse_down(wx(50), wy(40), MouseButton::Left));
    app.handle(Event::mouse_move(wx(130), wy(100)));
    press_undo(app); // ignored: the button is down
    CHECK(app.selection().floating());
    CHECK(app.undo_steps() == 1);
    app.handle(Event::mouse_up(wx(130), wy(100), MouseButton::Left));

    press_undo(app);
    CHECK(same_pixels(app.canvas(), before));
}

static void an_undone_move_brings_back_its_hole_in_the_colour_it_had() {
    App app;
    picture_to_move_in(app);
    const Canvas before = app.canvas();
    click_swatch(app, kTransparentSwatch, MouseButton::Right);
    drag(app, 30, 20, 89, 59);
    drag(app, 50, 40, 130, 100);
    click_swatch(app, kRedSwatch, MouseButton::Right); // too late to change the hole
    click(app, wx(5), wy(145));
    const Canvas moved = app.canvas();
    CHECK(moved.get(30, 20) == kTransparent);

    click_swatch(app, kBlueSwatch, MouseButton::Right);
    press_undo(app);
    CHECK(same_pixels(app.canvas(), before));
    press_redo(app);
    CHECK(same_pixels(app.canvas(), moved));
}

static void a_selection_put_down_over_the_edge_comes_back_whole() {
    App app;
    picture_to_move_in(app);
    const Canvas before = app.canvas();
    drag(app, 30, 20, 89, 59);
    drag(app, 80, 50, 199, 149); // held near its corner, to the canvas's corner
    click(app, wx(5), wy(145));
    const Canvas moved = app.canvas();
    CHECK(moved.get(199, 149) == before.get(80, 50));
    CHECK(count(moved, kWhite) > 60 * 40 - 200); // the hole; most of the box is lost over the edge

    press_undo(app);
    CHECK(same_pixels(app.canvas(), before));
    press_redo(app);
    CHECK(same_pixels(app.canvas(), moved));
}

static void drawing_after_a_move_is_undone_before_it() {
    App app;
    picture_to_move_in(app);
    const Canvas before = app.canvas();
    drag(app, 30, 20, 89, 59);
    drag(app, 50, 40, 130, 100);
    click_tool(app, Tool::Line);
    const Canvas moved = app.canvas();
    drag(app, 20, 100, 190, 30); // through the hole and the landed box
    resize_canvas(app, 120, 90);  // crops part of both
    CHECK(app.undo_steps() == 4);

    press_undo(app);
    press_undo(app);
    CHECK(same_pixels(app.canvas(), moved));
    press_undo(app);
    CHECK(same_pixels(app.canvas(), before));
    press_redo(app);
    press_redo(app);
    press_redo(app);
    CHECK(app.canvas().width() == 120);
    CHECK(app.redo_steps() == 0);
}

static void cutting_a_moved_selection_is_one_step() {
    App app;
    picture_to_move_in(app);
    const Canvas before = app.canvas();
    drag(app, 30, 20, 89, 59);
    drag(app, 50, 40, 130, 100);
    const Canvas holed = app.canvas(); // the hole is made and nothing has landed
    CHECK(app.undo_steps() == 1);

    // The floating pixels are copied and thrown away, and the hole stays.
    app.handle(Event::key_down(Key::X, true));
    CHECK(!app.selection().active());
    CHECK(app.canvas().get(30, 20) == kWhite);
    CHECK(same_pixels(app.canvas(), holed));
    CHECK(app.undo_steps() == 2);
    CHECK(app.redo_steps() == 0);

    // Taken back, the pixels are where they were lifted from, nothing
    // floats, and the copy is still there to paste.
    press_undo(app);
    CHECK(same_pixels(app.canvas(), before));
    CHECK(!app.selection().active());
    CHECK(app.clipboard().width == 60);
    CHECK(app.clipboard().height == 40);
    CHECK(app.clipboard().pixels[0] == before.get(30, 20));
    CHECK(app.undo_steps() == 1);
    press_redo(app);
    CHECK(same_pixels(app.canvas(), holed));
    CHECK(!app.selection().active());

    // And the stroke from before the move is still within reach.
    press_undo(app);
    press_undo(app);
    CHECK(app.undo_steps() == 0);
    CHECK(app.redo_steps() == 2);
    CHECK(app.canvas().get(10, 10) != kBlack);
    press_redo(app);
    press_redo(app);
    CHECK(same_pixels(app.canvas(), holed));
}

static void deleting_a_moved_selection_is_one_step() {
    App app;
    picture_to_move_in(app);
    const Canvas before = app.canvas();
    drag(app, 30, 20, 89, 59);
    drag(app, 50, 40, 130, 100);
    CHECK(app.selection().floating());
    const Canvas holed = app.canvas(); // the hole is made and nothing has landed
    CHECK(holed.get(30, 20) == kWhite);
    CHECK(app.undo_steps() == 1);

    // The floating pixels are thrown away and the hole stays, in the colour it
    // was made with, not the secondary colour of the moment.
    click_swatch(app, kRedSwatch, MouseButton::Right);
    app.handle(Event::key_down(Key::Delete));
    CHECK(!app.selection().active());
    CHECK(same_pixels(app.canvas(), holed));
    CHECK(app.undo_steps() == 2);
    CHECK(app.redo_steps() == 0);

    // Taken back, the pixels are where they were lifted from, and nothing floats.
    press_undo(app);
    CHECK(same_pixels(app.canvas(), before));
    CHECK(!app.selection().active());
    CHECK(app.undo_steps() == 1);
    press_redo(app);
    CHECK(same_pixels(app.canvas(), holed));
    CHECK(!app.selection().active());

    // And the stroke from before the move is still within reach.
    press_undo(app);
    press_undo(app);
    CHECK(app.undo_steps() == 0);
    CHECK(app.redo_steps() == 2);
    CHECK(app.canvas().get(10, 10) != kBlack);
    press_redo(app);
    press_redo(app);
    CHECK(same_pixels(app.canvas(), holed));
}

static void pasting_over_a_moved_selection_puts_it_down_as_a_step() {
    App app;
    picture_to_move_in(app);
    const Canvas before = app.canvas();
    drag(app, 30, 20, 89, 59);
    app.handle(Event::key_down(Key::C, true));
    drag(app, 50, 40, 130, 100);
    CHECK(app.undo_steps() == 1);
    app.handle(Event::key_down(Key::V, true)); // puts the moved pixels down and floats the copy
    CHECK(app.selection().floating());
    CHECK(!app.selection().lifted_off_canvas());
    CHECK(app.undo_steps() == 2);
    CHECK(app.redo_steps() == 0);
    const Canvas moved = app.canvas();
    CHECK(!same_pixels(moved, before));

    // Ctrl+Z throws the pasted block away, wherever it has been dragged to,
    // and the next one takes the move back.
    drag(app, 10, 10, 100, 80);
    press_undo(app);
    CHECK(!app.selection().active());
    CHECK(same_pixels(app.canvas(), moved));
    CHECK(app.undo_steps() == 2);
    press_undo(app);
    CHECK(same_pixels(app.canvas(), before));
    CHECK(app.undo_steps() == 1);
    CHECK(app.redo_steps() == 1);
}

static void ctrl_z_brings_back_what_a_cut_wiped() {
    App app;
    stroke_and_line(app);
    const Canvas before = app.canvas();
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 300, 200);
    CHECK(app.undo_steps() == 2);
    CHECK(app.redo_steps() == 1);

    // The cut is a step like any other: it keeps the steps before it, and
    // discards the stroke that was undone, as drawing does.
    app.handle(Event::key_down(Key::X, true));
    const Canvas wiped = app.canvas();
    CHECK(wiped.get(150, 150) == kWhite);
    CHECK(!same_pixels(wiped, before));
    CHECK(app.undo_steps() == 3);
    CHECK(app.redo_steps() == 0);

    // Taken back: the box is not marked again, and the copy is kept.
    press_undo(app);
    CHECK(same_pixels(app.canvas(), before));
    CHECK(!app.selection().active());
    CHECK(app.clipboard().width == 201);
    CHECK(app.clipboard().height == 101);
    CHECK(app.clipboard().pixels[50 * 201 + 50] == kBlack);
    CHECK(app.undo_steps() == 2);
    CHECK(app.redo_steps() == 1);

    // Then the line and the stroke from before it.
    press_undo(app);
    press_undo(app);
    CHECK(count(app.canvas(), kBlack) == 0);
    CHECK(app.undo_steps() == 0);
    press_undo(app);
    CHECK(count(app.canvas(), kBlack) == 0);

    // And forward again, the cut last.
    press_redo(app);
    press_redo(app);
    CHECK(same_pixels(app.canvas(), before));
    press_redo(app);
    CHECK(same_pixels(app.canvas(), wiped));
    CHECK(!app.selection().active());
    CHECK(app.undo_steps() == 3);
    CHECK(app.redo_steps() == 0);
}

static void drawing_after_a_cut_is_undone_before_it() {
    App app;
    stroke_and_line(app);
    const Canvas before = app.canvas();
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 300, 200);
    app.handle(Event::key_down(Key::X, true));
    const Canvas wiped = app.canvas();

    click_tool(app, Tool::Line);
    drag(app, 80, 150, 320, 150); // across the wiped box
    CHECK(app.undo_steps() == 4);
    press_undo(app);
    CHECK(same_pixels(app.canvas(), wiped));
    press_undo(app);
    CHECK(same_pixels(app.canvas(), before));
}

static void a_cut_that_changes_nothing_is_not_a_step() {
    App app;
    stroke_and_line(app);
    const Canvas before = app.canvas();
    click_tool(app, Tool::Select);
    drag(app, 400, 20, 500, 40); // white, wiped to white
    app.handle(Event::key_down(Key::X, true));
    CHECK(!app.selection().active());
    CHECK(app.clipboard().width == 101);
    CHECK(same_pixels(app.canvas(), before));
    CHECK(app.undo_steps() == 2);
    CHECK(app.redo_steps() == 1);
}

static void cutting_a_pasted_block_is_not_a_step() {
    App app;
    stroke_and_line(app);
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 300, 200);
    app.handle(Event::key_down(Key::C, true));
    app.handle(Event::key_down(Key::V, true));
    const Canvas under = app.canvas();
    // The block was never on the canvas, so throwing it away changes nothing
    // there, and the steps are as they were before the paste.
    app.handle(Event::key_down(Key::X, true));
    CHECK(!app.selection().active());
    CHECK(app.clipboard().width == 201);
    CHECK(same_pixels(app.canvas(), under));
    CHECK(app.undo_steps() == 2);
    CHECK(app.redo_steps() == 1);
}

static void ctrl_z_brings_back_what_delete_wiped() {
    App app;
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    drag(app, 50, 50, 250, 50);
    drag(app, 50, 100, 250, 100);
    drag(app, 50, 150, 250, 150);
    const Canvas strokes = app.canvas();
    click_tool(app, Tool::Select);
    PixelBuffer window_before;
    app.paint(window_before);
    drag(app, 100, 30, 200, 120);
    CHECK(app.undo_steps() == 3);

    app.handle(Event::key_down(Key::Delete));
    const Canvas wiped = app.canvas();
    CHECK(wiped.get(100, 30) == kBlue);
    CHECK(wiped.get(150, 50) == kBlue);
    CHECK(wiped.get(200, 120) == kBlue);
    CHECK(wiped.get(99, 50) == kBlack);
    CHECK(count(wiped, kBlack) == 3 * 201 - 2 * 101);
    CHECK(app.undo_steps() == 4);
    CHECK(app.redo_steps() == 0);

    // The delete is taken back, and the box is not marked again.
    PixelBuffer window;
    app.paint(window);
    press_undo(app);
    CHECK(same_pixels(app.canvas(), strokes));
    CHECK(!app.selection().active());
    CHECK(app.undo_steps() == 3);
    CHECK(app.redo_steps() == 1);
    CHECK(app.needs_repaint());
    app.paint(window);
    CHECK(window.pixels == window_before.pixels);

    // Then the strokes from before it, one at a time.
    press_undo(app);
    CHECK(count(app.canvas(), kBlack) == 2 * 201);
    press_undo(app);
    press_undo(app);
    CHECK(count(app.canvas(), kBlack) == 0);
    CHECK(app.undo_steps() == 0);
    press_undo(app);
    CHECK(count(app.canvas(), kBlack) == 0);

    // And forward again, the delete last.
    press_redo(app);
    press_redo(app);
    press_redo(app);
    CHECK(same_pixels(app.canvas(), strokes));
    press_redo(app);
    CHECK(same_pixels(app.canvas(), wiped));
    CHECK(!app.selection().active());
    CHECK(app.undo_steps() == 4);
    CHECK(app.redo_steps() == 0);
}

static void drawing_after_a_delete_is_undone_before_it() {
    App app;
    stroke_and_line(app);
    const Canvas before = app.canvas();
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 300, 200);
    app.handle(Event::key_down(Key::Delete));
    const Canvas wiped = app.canvas();
    CHECK(wiped.get(150, 150) == kWhite);
    // The delete discards the stroke that was undone, as drawing does.
    CHECK(app.undo_steps() == 3);
    CHECK(app.redo_steps() == 0);
    press_redo(app);
    CHECK(same_pixels(app.canvas(), wiped));

    click_tool(app, Tool::Line);
    drag(app, 80, 150, 320, 150); // across the wiped box
    CHECK(app.undo_steps() == 4);
    press_undo(app);
    CHECK(same_pixels(app.canvas(), wiped));
    press_undo(app);
    CHECK(same_pixels(app.canvas(), before));
}

static void a_delete_that_changes_nothing_is_not_a_step() {
    App app;
    stroke_and_line(app);
    const Canvas before = app.canvas();
    click_tool(app, Tool::Select);
    drag(app, 400, 20, 500, 40); // white, wiped to white
    app.handle(Event::key_down(Key::Delete));
    CHECK(!app.selection().active());
    CHECK(same_pixels(app.canvas(), before));
    CHECK(app.undo_steps() == 2);
    CHECK(app.redo_steps() == 1);
}

static void deleting_a_pasted_block_is_not_a_step() {
    App app;
    stroke_and_line(app);
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 300, 200);
    app.handle(Event::key_down(Key::C, true));
    app.handle(Event::key_down(Key::V, true));
    const Canvas under = app.canvas();
    // The block was never on the canvas, so throwing it away changes nothing
    // there, and the steps are as they were before the paste.
    app.handle(Event::key_down(Key::Delete));
    CHECK(!app.selection().active());
    CHECK(same_pixels(app.canvas(), under));
    CHECK(app.undo_steps() == 2);
    CHECK(app.redo_steps() == 1);
    press_redo(app);
    CHECK(app.undo_steps() == 3);
}

// A stroke, a line and a second stroke, a copy of the box from 100,100 to
// 300,200, which has part of the first stroke in it, and a third stroke that
// is undone.
static void picture_to_paste_in(App& app) {
    stroke_and_line(app);
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 300, 200);
    app.handle(Event::key_down(Key::C, true));
    click_tool(app, Tool::Pencil);
    drag(app, 400, 50, 500, 50);
    drag(app, 400, 60, 500, 60);
    press_undo(app);
    CHECK(app.undo_steps() == 3);
    CHECK(app.redo_steps() == 1);
}

static void a_paste_is_one_step_once_it_is_put_down() {
    App app;
    picture_to_paste_in(app);
    const Canvas before = app.canvas();

    // The pasted block floats over the canvas without changing it, so there
    // is no step yet, and the undone stroke is not discarded yet.
    app.handle(Event::key_down(Key::V, true));
    CHECK(app.selection().floating());
    CHECK(same_pixels(app.canvas(), before));
    CHECK(app.undo_steps() == 3);
    CHECK(app.redo_steps() == 1);

    // Moved and put down, it is one step, however often it was dragged.
    drag(app, 50, 40, 250, 190);
    drag(app, 250, 190, 350, 290);
    CHECK(app.undo_steps() == 3);
    click_tool(app, Tool::Pencil);
    const Canvas pasted = app.canvas();
    CHECK(pasted.get(350, 300) == kBlack); // the stroke at 150,150, in the block at 300,250
    CHECK(before.get(350, 300) == kWhite);
    CHECK(app.undo_steps() == 4);
    CHECK(app.redo_steps() == 0);

    // Taken back, the canvas is as it was before the paste, and nothing is selected.
    PixelBuffer window;
    app.paint(window);
    press_undo(app);
    CHECK(app.needs_repaint());
    CHECK(same_pixels(app.canvas(), before));
    CHECK(!app.selection().active());
    CHECK(app.undo_steps() == 3);
    CHECK(app.redo_steps() == 1);
    press_redo(app);
    CHECK(same_pixels(app.canvas(), pasted));
    CHECK(!app.selection().active());

    // And the steps from before it are still within reach.
    for (int i = 0; i < 4; ++i) {
        press_undo(app);
    }
    CHECK(count(app.canvas(), kBlack) == 0);
    CHECK(app.undo_steps() == 0);
    for (int i = 0; i < 4; ++i) {
        press_redo(app);
    }
    CHECK(same_pixels(app.canvas(), pasted));
    CHECK(app.redo_steps() == 0);
}

static void ctrl_z_throws_a_floating_pasted_block_away() {
    App app;
    picture_to_paste_in(app);
    const Canvas before = app.canvas();
    app.handle(Event::key_down(Key::V, true));
    PixelBuffer window;
    app.paint(window);

    // The block is gone, the canvas and the steps are as they were, and the
    // copy is still there.
    press_undo(app);
    CHECK(app.needs_repaint());
    CHECK(!app.selection().active());
    CHECK(app.tool() == Tool::Select);
    CHECK(same_pixels(app.canvas(), before));
    CHECK(app.undo_steps() == 3);
    CHECK(app.redo_steps() == 1);
    CHECK(app.clipboard().width == 201);

    // Ctrl+Y does not bring the block back: it was not a step. It brings
    // back the stroke that was undone before the paste.
    press_redo(app);
    CHECK(!app.selection().active());
    CHECK(app.undo_steps() == 4);
    CHECK(app.redo_steps() == 0);
    const Canvas with_stroke = app.canvas();
    CHECK(with_stroke.get(450, 60) == kBlack);

    // Pasted again and moved, it is thrown away just the same, and the next
    // Ctrl+Z goes on to the step before.
    app.handle(Event::key_down(Key::V, true));
    drag(app, 50, 40, 350, 290);
    CHECK(app.selection().floating());
    press_undo(app);
    CHECK(!app.selection().active());
    CHECK(same_pixels(app.canvas(), with_stroke));
    CHECK(app.undo_steps() == 4);
    press_undo(app);
    CHECK(same_pixels(app.canvas(), before));
    CHECK(app.undo_steps() == 3);
}

static void ctrl_y_does_nothing_while_a_pasted_block_floats() {
    App app;
    picture_to_paste_in(app);
    const Canvas before = app.canvas();
    app.handle(Event::key_down(Key::V, true));
    PixelBuffer window;
    app.paint(window);
    press_redo(app);
    CHECK(!app.needs_repaint());
    CHECK(app.selection().floating());
    CHECK(same_pixels(app.canvas(), before));
    CHECK(app.undo_steps() == 3);
    CHECK(app.redo_steps() == 1);
}

static void every_way_of_putting_a_pasted_block_down_makes_the_step() {
    // Another tool, a click outside the box, another paste, a new box, and a resize.
    for (int way = 0; way < 5; ++way) {
        App app;
        picture_to_paste_in(app);
        const Canvas before = app.canvas();
        app.handle(Event::key_down(Key::V, true));
        drag(app, 50, 40, 350, 290);
        std::size_t steps = 4;
        switch (way) {
        case 0:
            click_tool(app, Tool::Line);
            break;
        case 1:
            click(app, wx(600), wy(50));
            break;
        case 2:
            app.handle(Event::key_down(Key::V, true));
            CHECK(app.selection().floating());
            break;
        case 3:
            drag(app, 550, 20, 600, 40);
            break;
        default:
            resize_canvas(app, 620, 470);
            steps = 5;
            break;
        }
        CHECK(app.undo_steps() == steps);
        CHECK(app.redo_steps() == 0);
        CHECK(app.layers().layer(0).get(350, 300) == kBlack);
        // The second block, or the box, is thrown away or dropped first.
        if (way == 2) {
            press_undo(app);
            CHECK(app.undo_steps() == steps);
        }
        if (way == 4) {
            press_undo(app);
        }
        press_undo(app);
        CHECK(same_pixels(app.canvas(), before));
        CHECK(app.undo_steps() == 3);
    }
}

static void a_paste_put_down_over_the_edge_is_taken_back() {
    App app;
    picture_to_paste_in(app);
    const Canvas before = app.canvas();
    app.handle(Event::key_down(Key::V, true));
    drag(app, 10, 10, 639, 479); // held near its corner, to the canvas's corner
    click_tool(app, Tool::Pencil);
    const Canvas pasted = app.canvas();
    CHECK(pasted.get(639, 479) == before.get(110, 110));
    CHECK(pasted.get(639, 479) == kBlack);
    CHECK(app.undo_steps() == 4);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), before));
    press_redo(app);
    CHECK(same_pixels(app.canvas(), pasted));
}

static void a_paste_that_changes_nothing_is_not_a_step() {
    App app;
    picture_to_paste_in(app);
    const Canvas before = app.canvas();
    // A copy of the canvas's top-left corner, put down where it is pasted.
    click_tool(app, Tool::Select);
    drag(app, 0, 0, 120, 90);
    app.handle(Event::key_down(Key::C, true));
    app.handle(Event::key_down(Key::V, true));
    CHECK(app.selection().floating());
    click_tool(app, Tool::Pencil);
    CHECK(!app.selection().active());
    CHECK(same_pixels(app.canvas(), before));
    CHECK(app.undo_steps() == 3);
    CHECK(app.redo_steps() == 1);
}

static void a_cut_and_its_paste_are_taken_back_in_turn() {
    App app;
    stroke_and_line(app);
    const Canvas before = app.canvas();
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 300, 200);
    app.handle(Event::key_down(Key::X, true));
    const Canvas wiped = app.canvas();
    app.handle(Event::key_down(Key::V, true));
    CHECK(app.undo_steps() == 3);
    drag(app, 50, 40, 350, 290);
    click(app, wx(600), wy(50));
    const Canvas pasted = app.canvas();
    CHECK(pasted.get(350, 300) == kBlack);
    CHECK(pasted.get(150, 150) == kWhite);
    CHECK(app.undo_steps() == 4);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), wiped));
    press_undo(app);
    CHECK(same_pixels(app.canvas(), before));
    CHECK(app.undo_steps() == 2);
    press_redo(app);
    CHECK(same_pixels(app.canvas(), wiped));
    press_redo(app);
    CHECK(same_pixels(app.canvas(), pasted));
    CHECK(app.redo_steps() == 0);
}

static void an_undo_limit_forgets_the_oldest_steps() {
    // Room for the latest step only.
    App app(App::kDefaultWindowWidth, App::kDefaultWindowHeight, 1);
    drag(app, 50, 50, 250, 50);
    drag(app, 50, 100, 250, 100);
    drag(app, 50, 150, 250, 150);
    CHECK(app.undo_steps() == 1);
    CHECK(count(app.canvas(), kBlack) == 3 * 201);

    // The latest stroke is taken back, and the forgotten ones stay drawn.
    press_undo(app);
    CHECK(count(app.canvas(), kBlack) == 2 * 201);
    CHECK(app.canvas().get(150, 150) == kWhite);
    CHECK(app.undo_steps() == 0);
    CHECK(app.redo_steps() == 1);
    PixelBuffer window;
    app.paint(window);
    press_undo(app);
    CHECK(!app.needs_repaint());
    CHECK(count(app.canvas(), kBlack) == 2 * 201);
    press_redo(app);
    CHECK(count(app.canvas(), kBlack) == 3 * 201);
    CHECK(app.undo_steps() == 1);
}

static void ctrl_z_takes_a_floating_move_back_at_the_undo_limit() {
    App app(App::kDefaultWindowWidth, App::kDefaultWindowHeight, 1);
    drag(app, 50, 50, 250, 50);
    const Canvas before = app.canvas();
    click_tool(app, Tool::Select);
    drag(app, 100, 30, 200, 120);
    drag(app, 150, 60, 350, 260);
    CHECK(app.selection().floating());
    CHECK(app.undo_steps() == 1);

    // Putting the pixels down makes the move a step, which pushes the stroke
    // out: there is one step before and after, and the move is the one
    // taken back.
    press_undo(app);
    CHECK(!app.selection().active());
    CHECK(same_pixels(app.canvas(), before));
    CHECK(app.undo_steps() == 0);
    CHECK(app.redo_steps() == 1);
    press_redo(app);
    CHECK(app.canvas().get(350, 250) == kBlack);
    CHECK(app.canvas().get(150, 50) == kWhite);
}

static void ctrl_y_brings_back_what_ctrl_z_took_back() {
    App app;
    const Canvas blank = app.canvas();
    drag(app, 50, 50, 350, 350);
    const Canvas drawn = app.canvas();
    PixelBuffer drawn_window;
    app.paint(drawn_window);
    CHECK(app.redo_steps() == 0);

    press_undo(app);
    CHECK(app.undo_steps() == 0);
    CHECK(app.redo_steps() == 1);
    PixelBuffer window;
    app.paint(window);

    press_redo(app);
    CHECK(same_pixels(app.canvas(), drawn));
    CHECK(app.undo_steps() == 1);
    CHECK(app.redo_steps() == 0);
    CHECK(app.needs_repaint());
    app.paint(window);
    CHECK(window.pixels == drawn_window.pixels);

    // And it can be taken back again.
    press_undo(app);
    CHECK(same_pixels(app.canvas(), blank));
}

static void ctrl_y_goes_forward_through_shapes_and_strokes_in_turn() {
    for (const ShapeChoice shape : kShapes) {
        App app;
        app.canvas().resize(200, 150, kWhite);
        fill_with_pattern(app.canvas());
        const Canvas picture = app.canvas();
        click_swatch(app, kRedSwatch);
        click_swatch(app, kBlueSwatch, MouseButton::Right);

        drag(app, 10, 10, 180, 140);
        const Canvas with_stroke = app.canvas();
        choose(app, shape);
        drag(app, 170, 20, 30, 120, MouseButton::Right); // across the stroke
        const Canvas with_shape = app.canvas();
        click_tool(app, Tool::Pencil);
        click_swatch(app, kTransparentSwatch);
        drag(app, 100, 5, 100, 145); // a see-through stroke across both
        const Canvas with_all = app.canvas();

        press_undo(app);
        press_undo(app);
        press_undo(app);
        CHECK(same_pixels(app.canvas(), picture));
        CHECK(app.redo_steps() == 3);

        press_redo(app);
        CHECK(same_pixels(app.canvas(), with_stroke));
        press_redo(app);
        CHECK(same_pixels(app.canvas(), with_shape));
        press_redo(app);
        CHECK(same_pixels(app.canvas(), with_all));
        CHECK(app.undo_steps() == 3);
        CHECK(app.redo_steps() == 0);
        press_redo(app);
        CHECK(same_pixels(app.canvas(), with_all));

        // Back and forth part of the way, any number of times.
        for (int round = 0; round < 3; ++round) {
            press_undo(app);
            press_undo(app);
            CHECK(same_pixels(app.canvas(), with_stroke));
            press_redo(app);
            CHECK(same_pixels(app.canvas(), with_shape));
            press_redo(app);
            CHECK(same_pixels(app.canvas(), with_all));
        }

        // The colours are not part of what is redone.
        CHECK(app.primary_colour() == kTransparent);
        CHECK(app.secondary_colour() == kBlue);
    }
}

static void ctrl_y_with_nothing_to_redo_does_nothing() {
    App app;
    const Canvas blank = app.canvas();
    PixelBuffer window;
    app.paint(window);
    press_redo(app);
    CHECK(same_pixels(app.canvas(), blank));
    CHECK(!app.needs_repaint());

    drag(app, 50, 50, 350, 350);
    const Canvas drawn = app.canvas();
    app.paint(window);
    press_redo(app); // nothing was undone
    CHECK(same_pixels(app.canvas(), drawn));
    CHECK(app.undo_steps() == 1);
    CHECK(!app.needs_repaint());

    press_undo(app);
    press_redo(app);
    app.paint(window);
    press_redo(app); // already brought back
    CHECK(same_pixels(app.canvas(), drawn));
    CHECK(!app.needs_repaint());
}

static void y_without_ctrl_does_nothing() {
    App app;
    drag(app, 50, 50, 350, 350);
    press_undo(app);
    const Canvas blank = app.canvas();
    PixelBuffer window;
    app.paint(window);

    app.handle(Event::key_down(Key::Y));
    CHECK(same_pixels(app.canvas(), blank));
    CHECK(app.redo_steps() == 1);
    CHECK(!app.needs_repaint());
}

static void drawing_after_an_undo_discards_the_redo_steps() {
    // With a pencil stroke, then with each shape.
    for (int with = -1; with < 5; ++with) {
        App app;
        drag(app, 10, 10, 100, 10);
        const Canvas one = app.canvas();
        drag(app, 10, 20, 100, 20);
        drag(app, 10, 30, 100, 30);
        press_undo(app);
        press_undo(app);
        CHECK(app.redo_steps() == 2);

        if (with >= 0) {
            choose(app, kShapes[with]);
            CHECK(app.redo_steps() == 2); // choosing a tool draws nothing
        }
        drag(app, 200, 100, 300, 200);
        const Canvas two = app.canvas();
        CHECK(app.undo_steps() == 2);
        CHECK(app.redo_steps() == 0);

        press_redo(app);
        CHECK(same_pixels(app.canvas(), two));
        CHECK(app.canvas().get(50, 20) == kWhite);

        // The new step is the one to undo and redo now.
        press_undo(app);
        CHECK(same_pixels(app.canvas(), one));
        press_redo(app);
        CHECK(same_pixels(app.canvas(), two));
    }
}

static void drawing_that_changes_nothing_keeps_the_redo_steps() {
    App app;
    drag(app, 10, 10, 100, 10);
    drag(app, 10, 20, 100, 20);
    const Canvas two = app.canvas();
    press_undo(app);

    drag(app, 30, 10, 80, 10);                         // black on black
    drag(app, 200, 200, 300, 300, MouseButton::Right); // white on white
    choose(app, {Tool::Rectangle, ShapeStyle::Filled});
    drag(app, 200, 200, 300, 300, MouseButton::Right);
    CHECK(app.undo_steps() == 1);
    CHECK(app.redo_steps() == 1);

    press_redo(app);
    CHECK(same_pixels(app.canvas(), two));
}

static void ctrl_y_waits_while_a_stroke_is_being_drawn() {
    App app;
    drag(app, 10, 10, 100, 10);
    press_undo(app);

    app.handle(Event::mouse_down(wx(10), wy(50), MouseButton::Left));
    app.handle(Event::mouse_move(wx(100), wy(50)));
    press_redo(app); // ignored: the button is down
    CHECK(app.canvas().get(50, 10) == kWhite);
    app.handle(Event::mouse_up(wx(100), wy(50), MouseButton::Left));

    // The stroke is drawn now, so there is nothing to redo.
    CHECK(app.redo_steps() == 0);
    press_redo(app);
    CHECK(app.canvas().get(50, 10) == kWhite);
    CHECK(app.canvas().get(50, 50) == kBlack);
}

static void what_changes_no_pixel_keeps_the_redo_steps() {
    App app;
    drag(app, 50, 50, 350, 350);
    const Canvas drawn = app.canvas();
    press_undo(app);

    click_swatch(app, kRedSwatch);
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    app.handle(Event::window_resized(1000, 700));
    click_tool(app, Tool::Eyedropper);
    click(app, wx(200), wy(200));
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 300, 200);
    app.handle(Event::key_down(Key::C, true));
    click(app, wx(400), wy(400));
    click(app, wx(640) + 3, wy(480) + 3); // the resize handle, let go where it was grabbed
    CHECK(app.redo_steps() == 1);

    press_redo(app);
    CHECK(same_pixels(app.canvas(), drawn)); // in the colour it was drawn in
}

int main() {
    ctrl_z_takes_back_the_last_stroke();
    a_stroke_of_many_moves_is_one_step();
    each_ctrl_z_takes_back_one_stroke_latest_first();
    ctrl_z_with_nothing_to_undo_does_nothing();
    z_without_ctrl_does_nothing();
    ctrl_z_waits_while_a_stroke_is_being_drawn();
    a_stroke_drawn_after_an_undo_is_the_next_one_undone();
    undo_puts_back_exactly_what_was_under_the_stroke();
    a_stroke_cut_off_at_the_canvas_edge_is_taken_back();
    a_stroke_that_changes_nothing_is_not_a_step();
    a_stroke_partly_over_its_own_colour_puts_back_only_what_it_changed();
    what_changes_no_pixel_keeps_the_strokes();
    ctrl_z_goes_back_through_shapes_and_strokes_in_turn();
    shapes_drawn_one_after_another_are_taken_back_one_at_a_time();
    a_shape_reaching_off_the_canvas_is_taken_back();
    a_filled_shape_over_the_whole_canvas_is_taken_back();
    a_shape_that_changes_nothing_is_not_a_step();
    ctrl_z_waits_while_a_shape_is_dragged_out();
    the_window_shows_the_picture_without_the_undone_shape();
    ctrl_y_brings_back_what_ctrl_z_took_back();
    ctrl_y_goes_forward_through_shapes_and_strokes_in_turn();
    ctrl_y_with_nothing_to_redo_does_nothing();
    y_without_ctrl_does_nothing();
    drawing_after_an_undo_discards_the_redo_steps();
    drawing_that_changes_nothing_keeps_the_redo_steps();
    ctrl_y_waits_while_a_stroke_is_being_drawn();
    what_changes_no_pixel_keeps_the_redo_steps();
    ctrl_z_brings_back_what_a_shrink_cropped_off();
    a_resize_in_any_direction_is_undone_and_redone();
    ctrl_z_goes_back_through_a_resize_to_what_was_drawn_before_it();
    a_resize_to_the_same_size_is_not_a_step();
    ctrl_z_waits_while_the_handle_is_dragged();
    undoing_a_resize_drops_the_selection();
    undoing_a_stroke_keeps_the_selection();
    a_resize_that_puts_a_moved_selection_down_makes_two_steps();
    ctrl_z_puts_a_moved_selection_back_where_it_was();
    a_move_of_several_drags_is_one_step();
    every_way_of_putting_a_moved_selection_down_makes_the_step();
    ctrl_z_while_the_selection_floats_takes_the_move_back();
    ctrl_y_does_nothing_while_the_selection_floats();
    a_selection_put_back_where_it_was_lifted_is_not_a_step();
    ctrl_z_waits_while_the_selection_is_dragged();
    an_undone_move_brings_back_its_hole_in_the_colour_it_had();
    a_selection_put_down_over_the_edge_comes_back_whole();
    drawing_after_a_move_is_undone_before_it();
    cutting_a_moved_selection_is_one_step();
    deleting_a_moved_selection_is_one_step();
    pasting_over_a_moved_selection_puts_it_down_as_a_step();
    ctrl_z_brings_back_what_a_cut_wiped();
    drawing_after_a_cut_is_undone_before_it();
    a_cut_that_changes_nothing_is_not_a_step();
    cutting_a_pasted_block_is_not_a_step();
    ctrl_z_brings_back_what_delete_wiped();
    drawing_after_a_delete_is_undone_before_it();
    a_delete_that_changes_nothing_is_not_a_step();
    deleting_a_pasted_block_is_not_a_step();
    a_paste_is_one_step_once_it_is_put_down();
    ctrl_z_throws_a_floating_pasted_block_away();
    ctrl_y_does_nothing_while_a_pasted_block_floats();
    every_way_of_putting_a_pasted_block_down_makes_the_step();
    a_paste_put_down_over_the_edge_is_taken_back();
    a_paste_that_changes_nothing_is_not_a_step();
    a_cut_and_its_paste_are_taken_back_in_turn();
    an_undo_limit_forgets_the_oldest_steps();
    ctrl_z_takes_a_floating_move_back_at_the_undo_limit();
    return check_result();
}
