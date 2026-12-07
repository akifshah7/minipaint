#include "check.h"
#include "core/draw.h"
#include "ui/app.h"
#include "ui/palette.h"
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
using minipaint::ShapeStyle;
using minipaint::Tool;
using minipaint::Toolbox;

static const Colour kBlue{0, 0, 255, 255};
static const int kBlueSwatch = 13;
static const int kTransparentSwatch = 16;

static const std::uint32_t kBlackPixel = 0xFF000000;
static const std::uint32_t kWhitePixel = 0xFFFFFFFF;
static const std::uint32_t kBluePixel = 0xFF0000FF;

static int count_colour(const Canvas& canvas, Colour colour) {
    int count = 0;
    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            if (canvas.get(x, y) == colour) {
                ++count;
            }
        }
    }
    return count;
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

// Window position of a canvas pixel.
static int wx(int canvas_x) { return canvas_x + App::kCanvasLeft; }
static int wy(int canvas_y) { return canvas_y + App::kCanvasTop; }

// How many of the window pixels showing the canvas have the given colour, at the starting sizes.
static int count_on_canvas(const PixelBuffer& buffer, std::uint32_t pixel) {
    int count = 0;
    for (int y = wy(0); y < wy(480); ++y) {
        for (int x = wx(0); x < wx(640); ++x) {
            if (buffer.at(x, y) == pixel) {
                ++count;
            }
        }
    }
    return count;
}

// How many window pixels beside the canvas differ between two paints, at the starting sizes.
static int count_changed_around_canvas(const PixelBuffer& buffer, const PixelBuffer& before) {
    int count = 0;
    for (int y = 0; y < buffer.height; ++y) {
        for (int x = 0; x < buffer.width; ++x) {
            const bool on_canvas = x >= wx(0) && x < wx(640) && y >= wy(0) && y < wy(480);
            if (!on_canvas && buffer.at(x, y) != before.at(x, y)) {
                ++count;
            }
        }
    }
    return count;
}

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

// The mouse goes down, moves and comes up, all in canvas coordinates.
static void press(App& app, int x, int y, MouseButton button = MouseButton::Left) {
    app.handle(Event::mouse_down(wx(x), wy(y), button));
}
static void move(App& app, int x, int y) {
    app.handle(Event::mouse_move(wx(x), wy(y)));
}
static void let_go(App& app, int x, int y, MouseButton button = MouseButton::Left) {
    app.handle(Event::mouse_up(wx(x), wy(y), button));
}

// True when the canvas's black pixels are exactly the one-pixel outline of the given box.
static bool is_black_outline(const Canvas& canvas, int left, int top, int right, int bottom) {
    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            const bool inside = x >= left && x <= right && y >= top && y <= bottom;
            const bool on_edge = inside && (x == left || x == right || y == top || y == bottom);
            if ((canvas.get(x, y) == kBlack) != on_edge) {
                return false;
            }
        }
    }
    return true;
}

// True when the canvas's black pixels are exactly the given box, edges and inside.
static bool is_black_block(const Canvas& canvas, int left, int top, int right, int bottom) {
    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            const bool inside = x >= left && x <= right && y >= top && y <= bottom;
            if ((canvas.get(x, y) == kBlack) != inside) {
                return false;
            }
        }
    }
    return true;
}

static void dragging_shows_the_outline_without_drawing_it() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Rectangle);
    CHECK(app.tool() == Tool::Rectangle);
    app.paint(buffer);

    // Only the first corner so far.
    press(app, 20, 30);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(buffer.at(wx(20), wy(30)) == kBlackPixel);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 1);

    // A box 101 wide and 61 high: its outline is shown, and the canvas is still blank.
    move(app, 120, 90);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 2 * 101 + 2 * 59);
    int missing = 0;
    for (int x = 20; x <= 120; ++x) {
        missing += buffer.at(wx(x), wy(30)) != kBlackPixel;
        missing += buffer.at(wx(x), wy(90)) != kBlackPixel;
    }
    for (int y = 30; y <= 90; ++y) {
        missing += buffer.at(wx(20), wy(y)) != kBlackPixel;
        missing += buffer.at(wx(120), wy(y)) != kBlackPixel;
    }
    CHECK(missing == 0);
    // Outline only: just inside and just outside are untouched.
    CHECK(buffer.at(wx(21), wy(31)) == kWhitePixel);
    CHECK(buffer.at(wx(70), wy(60)) == kWhitePixel);
    CHECK(buffer.at(wx(119), wy(89)) == kWhitePixel);
    CHECK(buffer.at(wx(121), wy(91)) == kWhitePixel);

    // A mouse that has not moved changes nothing.
    move(app, 120, 90);
    CHECK(!app.needs_repaint());
}

static void preview_follows_the_mouse_and_leaves_no_trail() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Rectangle);
    press(app, 20, 30);
    move(app, 120, 90);
    app.paint(buffer);

    // Pulled in to a smaller box: the bigger outline is gone from the window.
    move(app, 60, 50);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 2 * 41 + 2 * 19);
    CHECK(buffer.at(wx(20), wy(30)) == kBlackPixel);
    CHECK(buffer.at(wx(60), wy(50)) == kBlackPixel);
    CHECK(buffer.at(wx(120), wy(90)) == kWhitePixel);
    CHECK(buffer.at(wx(120), wy(30)) == kWhitePixel);
    CHECK(buffer.at(wx(20), wy(90)) == kWhitePixel);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);

    // Across the first corner to the other side of it, up and to the left.
    move(app, 5, 10);
    app.paint(buffer);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 2 * 16 + 2 * 19);
    CHECK(buffer.at(wx(5), wy(10)) == kBlackPixel);
    CHECK(buffer.at(wx(20), wy(30)) == kBlackPixel);
    CHECK(buffer.at(wx(60), wy(50)) == kWhitePixel);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);

    // Only the box up to where the button is let go ends up on the canvas.
    let_go(app, 5, 10);
    CHECK(app.needs_repaint());
    CHECK(is_black_outline(app.canvas(), 5, 10, 20, 30));
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480 - 70);
    CHECK(app.tool() == Tool::Rectangle);
}

static void release_draws_exactly_what_the_preview_showed() {
    const int corners[][4] = {
        {100, 100, 100, 100}, // no drag at all
        {10, 20, 600, 20},    // one row
        {30, 470, 30, 5},     // one column, bottom to top
        {5, 5, 400, 400},     // down and right
        {600, 10, 12, 300},   // down and left
        {300, 470, 340, 3},   // up and right
        {500, 400, 100, 50},  // up and left
        {320, 240, 716, 292}, // off the right edge
        {320, 240, -30, 100}, // under the toolbox
        {320, 240, 200, -6},  // off the top
        {320, 240, 400, 560}, // off the bottom, into the palette strip
        {320, 240, 716, 560}, // off the corner, past the resize handle
        {639, 479, 0, 0},     // the whole canvas
    };
    const ShapeStyle styles[] = {ShapeStyle::Outline, ShapeStyle::Filled};
    for (const ShapeStyle style : styles) {
        for (const auto& c : corners) {
            App app;
            PixelBuffer blank;
            click_tool(app, Tool::Rectangle);
            click_style(app, style);
            CHECK(app.shape_style() == style);
            app.paint(blank);

            press(app, c[0], c[1]);
            move(app, c[2], c[3]);
            PixelBuffer preview;
            app.paint(preview);
            CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
            // Nothing is shown outside the canvas, however far the box reaches.
            CHECK(count_changed_around_canvas(preview, blank) == 0);

            let_go(app, c[2], c[3]);
            PixelBuffer drawn;
            app.paint(drawn);
            CHECK(drawn.pixels == preview.pixels);

            Canvas expected;
            const auto set_black = [&](int x, int y) { expected.set(x, y, kBlack); };
            if (style == ShapeStyle::Filled) {
                minipaint::walk_filled_rectangle(c[0], c[1], c[2], c[3], set_black);
            } else {
                minipaint::walk_rectangle(c[0], c[1], c[2], c[3], set_black);
            }
            CHECK(same_pixels(app.canvas(), expected));
            CHECK(count_on_canvas(drawn, kBlackPixel) == count_colour(expected, kBlack));
            CHECK(count_colour(expected, kBlack) > 0);
        }
    }
}

static void filled_style_shows_a_solid_block_without_drawing_it() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Rectangle);
    click_style(app, ShapeStyle::Filled);
    app.paint(buffer);

    press(app, 20, 30);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 1);

    // A box 101 wide and 61 high: all of it is shown, and the canvas is still blank.
    move(app, 120, 90);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 101 * 61);
    CHECK(buffer.at(wx(20), wy(30)) == kBlackPixel);
    CHECK(buffer.at(wx(120), wy(90)) == kBlackPixel);
    CHECK(buffer.at(wx(70), wy(60)) == kBlackPixel);
    CHECK(buffer.at(wx(19), wy(30)) == kWhitePixel);
    CHECK(buffer.at(wx(121), wy(91)) == kWhitePixel);

    move(app, 120, 90);
    CHECK(!app.needs_repaint());

    // Pulled in to a smaller box, then across the first corner: no trail is left.
    move(app, 60, 50);
    app.paint(buffer);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 41 * 21);
    CHECK(buffer.at(wx(70), wy(60)) == kWhitePixel);
    move(app, 5, 10);
    app.paint(buffer);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 16 * 21);
    CHECK(buffer.at(wx(40), wy(40)) == kWhitePixel);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);

    // Only the box up to where the button is let go ends up on the canvas.
    let_go(app, 5, 10);
    CHECK(app.needs_repaint());
    CHECK(is_black_block(app.canvas(), 5, 10, 20, 30));
    CHECK(app.tool() == Tool::Rectangle);
    CHECK(app.shape_style() == ShapeStyle::Filled);
}

static void filled_rectangle_covers_what_is_inside_it() {
    App app;
    // A pencil stroke along row 100, then a filled box drawn across it.
    press(app, 50, 100);
    move(app, 250, 100);
    let_go(app, 250, 100);
    click_tool(app, Tool::Rectangle);
    click_style(app, ShapeStyle::Filled);
    click_swatch(app, kBlueSwatch);
    press(app, 100, 50);
    move(app, 200, 150);

    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(buffer.at(wx(99), wy(100)) == kBlackPixel);
    CHECK(buffer.at(wx(150), wy(100)) == kBluePixel);
    CHECK(buffer.at(wx(201), wy(100)) == kBlackPixel);
    CHECK(count_colour(app.canvas(), kBlack) == 201);

    let_go(app, 200, 150);
    CHECK(count_colour(app.canvas(), kBlue) == 101 * 101);
    // The stroke keeps only what lies beside the box.
    CHECK(count_colour(app.canvas(), kBlack) == 100);
    CHECK(app.canvas().get(99, 100) == kBlack);
    CHECK(app.canvas().get(150, 100) == kBlue);
    CHECK(app.canvas().get(201, 100) == kBlack);
}

static void filled_rectangle_uses_the_colour_of_its_button() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Rectangle);
    click_style(app, ShapeStyle::Filled);
    click_swatch(app, kBlueSwatch, MouseButton::Right);

    press(app, 50, 60, MouseButton::Right);
    move(app, 150, 110);
    app.paint(buffer);
    CHECK(count_on_canvas(buffer, kBluePixel) == 101 * 51);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 0);
    let_go(app, 150, 110, MouseButton::Right);
    CHECK(count_colour(app.canvas(), kBlue) == 101 * 51);

    // The left button fills in the primary colour, over the blue where they overlap.
    press(app, 100, 10);
    move(app, 200, 85);
    let_go(app, 200, 85);
    CHECK(count_colour(app.canvas(), kBlack) == 101 * 76);
    CHECK(count_colour(app.canvas(), kBlue) == 101 * 51 - 51 * 26);
    CHECK(app.primary_colour() == kBlack);
    CHECK(app.secondary_colour() == kBlue);
}

static void transparent_filled_rectangle_shows_the_checkerboard_before_and_after() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Rectangle);
    click_style(app, ShapeStyle::Filled);
    click_swatch(app, kTransparentSwatch);

    // Two checkerboard squares each way: half of the block shows grey, half white.
    press(app, 0, 16);
    move(app, 15, 31);
    app.paint(buffer);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(count_on_canvas(buffer, 0xFFC0C0C0) == 2 * 8 * 8);
    CHECK(buffer.at(wx(0), wy(16)) == kWhitePixel);
    CHECK(buffer.at(wx(8), wy(16)) == 0xFFC0C0C0);
    CHECK(buffer.at(wx(0), wy(24)) == 0xFFC0C0C0);
    CHECK(buffer.at(wx(8), wy(24)) == kWhitePixel);

    let_go(app, 15, 31);
    PixelBuffer drawn;
    app.paint(drawn);
    CHECK(drawn.pixels == buffer.pixels);
    CHECK(count_colour(app.canvas(), kTransparent) == 16 * 16);
}

static void filled_preview_stays_inside_a_window_smaller_than_the_canvas() {
    App app;
    click_tool(app, Tool::Rectangle);
    click_style(app, ShapeStyle::Filled);
    // The palette strip now starts at row 40 and covers the canvas below it.
    app.handle(Event::window_resized(100, 80));
    PixelBuffer blank;
    app.paint(blank);

    press(app, 10, 10);
    move(app, 600, 400);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(buffer.pixels.size() == 100u * 80u);
    int changed = 0;
    int changed_off_canvas = 0;
    for (int y = 0; y < buffer.height; ++y) {
        for (int x = 0; x < buffer.width; ++x) {
            if (buffer.at(x, y) != blank.at(x, y)) {
                ++changed;
                if (x < wx(0) || y < wy(0) || y >= app.palette_top()) {
                    ++changed_off_canvas;
                }
            }
        }
    }
    // The window shows canvas columns 0..55 and rows 0..31; the block covers them from 10,10 on.
    CHECK(changed == 46 * 22);
    CHECK(changed_off_canvas == 0);

    // The whole block is drawn all the same.
    let_go(app, 600, 400);
    CHECK(is_black_block(app.canvas(), 10, 10, 600, 400));

    // A window with no room for the canvas at all.
    press(app, 20, 20);
    app.handle(Event::window_resized(30, 20));
    move(app, 30, 25);
    app.paint(buffer);
    CHECK(buffer.pixels.size() == 30u * 20u);
    let_go(app, 30, 25);
}

static void style_can_be_switched_back_and_does_not_change_mid_drag() {
    App app;
    click_tool(app, Tool::Rectangle);
    click_style(app, ShapeStyle::Filled);
    press(app, 10, 10);
    move(app, 30, 30);
    let_go(app, 30, 30);
    CHECK(is_black_block(app.canvas(), 10, 10, 30, 30));

    click_style(app, ShapeStyle::Outline);
    press(app, 110, 10);
    move(app, 130, 30);
    let_go(app, 130, 30);
    CHECK(count_colour(app.canvas(), kBlack) == 21 * 21 + 80);
    CHECK(app.canvas().get(120, 20) == kWhite);

    // A drag that wanders over the style buttons presses none of them.
    const int style_x = Toolbox::kButtonLeft + 14;
    const int style_y = Toolbox::style_top(ShapeStyle::Filled) + 14;
    app.handle(Event::mouse_down(wx(100), style_y, MouseButton::Left));
    app.handle(Event::mouse_move(style_x, style_y));
    app.handle(Event::mouse_up(style_x, style_y, MouseButton::Left));
    CHECK(app.shape_style() == ShapeStyle::Outline);

    // The line tool is not affected by the style.
    click_style(app, ShapeStyle::Filled);
    click_tool(app, Tool::Line);
    press(app, 210, 210);
    move(app, 230, 230);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(buffer.at(wx(230), wy(210)) == kWhitePixel);
    CHECK(buffer.at(wx(220), wy(220)) == kBlackPixel);
    let_go(app, 230, 230);
    CHECK(app.canvas().get(230, 210) == kWhite);
    CHECK(app.canvas().get(225, 215) == kWhite);
}

static void rectangle_leaves_what_is_inside_it_alone() {
    App app;
    // A pencil stroke along row 100, then a box drawn across it.
    press(app, 50, 100);
    move(app, 250, 100);
    let_go(app, 250, 100);
    click_tool(app, Tool::Rectangle);
    click_swatch(app, kBlueSwatch);
    press(app, 100, 50);
    move(app, 200, 150);

    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(buffer.at(wx(100), wy(100)) == kBluePixel);
    CHECK(buffer.at(wx(150), wy(100)) == kBlackPixel);
    CHECK(buffer.at(wx(200), wy(100)) == kBluePixel);
    CHECK(count_colour(app.canvas(), kBlack) == 201);

    let_go(app, 200, 150);
    CHECK(count_colour(app.canvas(), kBlue) == 400);
    // The stroke lost only the two pixels where the box's sides cross it.
    CHECK(count_colour(app.canvas(), kBlack) == 199);
    CHECK(app.canvas().get(101, 100) == kBlack);
    CHECK(app.canvas().get(150, 100) == kBlack);
    CHECK(app.canvas().get(150, 99) == kWhite);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480 - 400 - 199);
}

static void right_button_draws_the_rectangle_in_the_secondary_colour() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Rectangle);
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    CHECK(app.secondary_colour() == kBlue);

    press(app, 50, 60, MouseButton::Right);
    move(app, 150, 110);
    app.paint(buffer);
    CHECK(count_on_canvas(buffer, kBluePixel) == 300);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 0);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);

    let_go(app, 150, 110, MouseButton::Right);
    CHECK(count_colour(app.canvas(), kBlue) == 300);
    CHECK(count_colour(app.canvas(), kBlack) == 0);

    // The left button still draws in the primary colour, over the blue where the outlines cross.
    press(app, 100, 10);
    move(app, 200, 85);
    let_go(app, 200, 85);
    CHECK(count_colour(app.canvas(), kBlack) == 2 * 101 + 2 * 74);
    CHECK(count_colour(app.canvas(), kBlue) == 298);
    CHECK(app.canvas().get(100, 60) == kBlack);
    CHECK(app.canvas().get(150, 85) == kBlack);
    CHECK(app.primary_colour() == kBlack);
    CHECK(app.secondary_colour() == kBlue);
}

static void transparent_rectangle_shows_the_checkerboard_before_and_after() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Rectangle);
    click_swatch(app, kTransparentSwatch);
    CHECK(app.primary_colour() == kTransparent);

    // The top side, on row 16, crosses checkerboard squares that are light at x 0 and 16 and dark
    // at x 8 and 24.
    press(app, 0, 16);
    move(app, 31, 31);
    app.paint(buffer);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(buffer.at(wx(7), wy(16)) == kWhitePixel);
    CHECK(buffer.at(wx(8), wy(16)) == 0xFFC0C0C0);
    CHECK(buffer.at(wx(15), wy(16)) == 0xFFC0C0C0);
    CHECK(buffer.at(wx(16), wy(16)) == kWhitePixel);
    // Inside the box the white canvas still shows.
    CHECK(buffer.at(wx(10), wy(20)) == kWhitePixel);

    let_go(app, 31, 31);
    PixelBuffer drawn;
    app.paint(drawn);
    CHECK(drawn.pixels == buffer.pixels);
    CHECK(count_colour(app.canvas(), kTransparent) == 2 * 32 + 2 * 14);
    CHECK(app.canvas().get(0, 16) == kTransparent);
    CHECK(app.canvas().get(31, 31) == kTransparent);
    CHECK(app.canvas().get(10, 20) == kWhite);
}

static void rectangle_belongs_to_the_button_that_started_it() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Rectangle);
    click_swatch(app, kBlueSwatch, MouseButton::Right);

    press(app, 10, 40);
    move(app, 19, 49);
    // Another button going down or up neither ends the box nor starts a second one.
    press(app, 19, 49, MouseButton::Right);
    let_go(app, 19, 49, MouseButton::Right);
    press(app, 19, 49, MouseButton::Middle);
    let_go(app, 19, 49, MouseButton::Middle);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    move(app, 29, 59);
    app.paint(buffer);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 76);
    let_go(app, 29, 59);
    CHECK(is_black_outline(app.canvas(), 10, 40, 29, 59));
    CHECK(count_colour(app.canvas(), kBlue) == 0);

    // With no button held the mouse shows and draws nothing.
    app.paint(buffer);
    move(app, 300, 300);
    CHECK(!app.needs_repaint());

    // The middle button never draws.
    press(app, 10, 80, MouseButton::Middle);
    move(app, 50, 120);
    let_go(app, 50, 120, MouseButton::Middle);
    CHECK(!app.needs_repaint());
    CHECK(count_colour(app.canvas(), kBlack) == 76);
}

static void rectangle_starts_only_on_the_canvas() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Rectangle);
    app.paint(buffer);

    // Pressed on the grey workspace, then dragged across the canvas: nothing.
    app.handle(Event::mouse_down(700, 300, MouseButton::Left));
    move(app, 100, 100);
    CHECK(!app.needs_repaint());
    let_go(app, 100, 100);
    press(app, -1, 0);
    let_go(app, -1, 0);
    CHECK(!app.needs_repaint());
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);

    // Pressed on the last canvas pixel and dragged off past the corner: one pixel is all that fits.
    press(app, 639, 479);
    move(app, 700, 520);
    let_go(app, 700, 520);
    CHECK(app.canvas().get(639, 479) == kBlack);
    CHECK(count_colour(app.canvas(), kBlack) == 1);
    CHECK(app.canvas().width() == 640);
    CHECK(app.canvas().height() == 480);
}

static void preview_stays_inside_a_window_smaller_than_the_canvas() {
    App app;
    click_tool(app, Tool::Rectangle);
    // The palette strip now starts at row 40 and covers the canvas below it.
    app.handle(Event::window_resized(100, 80));
    PixelBuffer blank;
    app.paint(blank);
    CHECK(blank.pixels.size() == 100u * 80u);

    press(app, 10, 10);
    move(app, 600, 400);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(buffer.pixels.size() == 100u * 80u);
    int changed = 0;
    int changed_off_canvas = 0;
    for (int y = 0; y < buffer.height; ++y) {
        for (int x = 0; x < buffer.width; ++x) {
            if (buffer.at(x, y) != blank.at(x, y)) {
                ++changed;
                if (x < wx(0) || y < wy(0) || y >= app.palette_top()) {
                    ++changed_off_canvas;
                }
            }
        }
    }
    // The window shows canvas columns 0..55 and rows 0..31: 46 pixels of the top side
    // and 21 more of the left side.
    CHECK(changed == 46 + 21);
    CHECK(changed_off_canvas == 0);
    CHECK(buffer.at(wx(10), wy(10)) == kBlackPixel);
    CHECK(buffer.at(wx(55), wy(10)) == kBlackPixel);
    CHECK(buffer.at(wx(10), wy(31)) == kBlackPixel);

    // The whole outline is drawn all the same.
    let_go(app, 600, 400);
    CHECK(is_black_outline(app.canvas(), 10, 10, 600, 400));

    // A window with no room for the canvas at all.
    press(app, 20, 20);
    app.handle(Event::window_resized(30, 20));
    move(app, 30, 25);
    app.paint(buffer);
    CHECK(buffer.pixels.size() == 30u * 20u);
    let_go(app, 30, 25);
}

static void line_and_rectangle_tools_each_draw_their_own_shape() {
    App app;
    click_tool(app, Tool::Rectangle);
    press(app, 10, 10);
    move(app, 30, 30);
    let_go(app, 30, 30);
    CHECK(is_black_outline(app.canvas(), 10, 10, 30, 30));

    click_tool(app, Tool::Line);
    press(app, 110, 10);
    move(app, 130, 30);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(buffer.at(wx(120), wy(20)) == kBlackPixel);
    CHECK(buffer.at(wx(130), wy(10)) == kWhitePixel);
    let_go(app, 130, 30);
    CHECK(count_colour(app.canvas(), kBlack) == 80 + 21);
    CHECK(app.canvas().get(120, 20) == kBlack);

    click_tool(app, Tool::Rectangle);
    press(app, 210, 10);
    move(app, 230, 30);
    app.paint(buffer);
    CHECK(buffer.at(wx(220), wy(20)) == kWhitePixel);
    CHECK(buffer.at(wx(230), wy(10)) == kBlackPixel);
    let_go(app, 230, 30);
    CHECK(count_colour(app.canvas(), kBlack) == 80 + 21 + 80);
}

static void eyedropper_hands_back_to_the_rectangle_tool() {
    App app;
    click_tool(app, Tool::Rectangle);
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    press(app, 50, 50, MouseButton::Right);
    move(app, 150, 100);
    let_go(app, 150, 100, MouseButton::Right);

    click_tool(app, Tool::Eyedropper);
    CHECK(app.tool() == Tool::Eyedropper);
    click(app, wx(100), wy(50));
    CHECK(app.primary_colour() == kBlue);
    CHECK(app.tool() == Tool::Rectangle);

    // The pencil is still a pencil after the rectangle tool has been used.
    click_tool(app, Tool::Pencil);
    press(app, 10, 200);
    move(app, 60, 200);
    move(app, 60, 250);
    let_go(app, 60, 250);
    CHECK(count_colour(app.canvas(), kBlue) == 300 + 101);
}

int main() {
    dragging_shows_the_outline_without_drawing_it();
    preview_follows_the_mouse_and_leaves_no_trail();
    release_draws_exactly_what_the_preview_showed();
    rectangle_leaves_what_is_inside_it_alone();
    right_button_draws_the_rectangle_in_the_secondary_colour();
    transparent_rectangle_shows_the_checkerboard_before_and_after();
    rectangle_belongs_to_the_button_that_started_it();
    rectangle_starts_only_on_the_canvas();
    preview_stays_inside_a_window_smaller_than_the_canvas();
    line_and_rectangle_tools_each_draw_their_own_shape();
    eyedropper_hands_back_to_the_rectangle_tool();
    filled_style_shows_a_solid_block_without_drawing_it();
    filled_rectangle_covers_what_is_inside_it();
    filled_rectangle_uses_the_colour_of_its_button();
    transparent_filled_rectangle_shows_the_checkerboard_before_and_after();
    filled_preview_stays_inside_a_window_smaller_than_the_canvas();
    style_can_be_switched_back_and_does_not_change_mid_drag();
    return check_result();
}
