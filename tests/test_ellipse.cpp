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

// A blank canvas with the ellipse that fits between two corners drawn on it in black.
static Canvas ellipse_on_blank(int x0, int y0, int x1, int y1) {
    Canvas canvas;
    minipaint::walk_ellipse(x0, y0, x1, y1, [&](int x, int y) { canvas.set(x, y, kBlack); });
    return canvas;
}

// True when the window shows black exactly where the canvas given is black, on the
// canvas at its starting size.
static bool shows_black_where(const PixelBuffer& buffer, const Canvas& expected) {
    for (int y = 0; y < 480; ++y) {
        for (int x = 0; x < 640; ++x) {
            if ((buffer.at(wx(x), wy(y)) == kBlackPixel) != (expected.get(x, y) == kBlack)) {
                return false;
            }
        }
    }
    return true;
}

static void dragging_shows_the_ellipse_without_drawing_it() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Ellipse);
    CHECK(app.tool() == Tool::Ellipse);
    app.paint(buffer);

    // Only the first corner of the box so far.
    press(app, 20, 30);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(buffer.at(wx(20), wy(30)) == kBlackPixel);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 1);

    // A box 101 wide and 61 high: the ellipse that fits it is shown, and the canvas is still blank.
    move(app, 120, 90);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(shows_black_where(buffer, ellipse_on_blank(20, 30, 120, 90)));
    // It touches the middle of each side of the box.
    CHECK(buffer.at(wx(70), wy(30)) == kBlackPixel);
    CHECK(buffer.at(wx(70), wy(90)) == kBlackPixel);
    CHECK(buffer.at(wx(20), wy(60)) == kBlackPixel);
    CHECK(buffer.at(wx(120), wy(60)) == kBlackPixel);
    // The box itself is not shown, and neither is anything inside the ellipse.
    CHECK(buffer.at(wx(20), wy(30)) == kWhitePixel);
    CHECK(buffer.at(wx(120), wy(90)) == kWhitePixel);
    CHECK(buffer.at(wx(120), wy(30)) == kWhitePixel);
    CHECK(buffer.at(wx(70), wy(60)) == kWhitePixel);
    CHECK(buffer.at(wx(70), wy(31)) == kWhitePixel);
    CHECK(buffer.at(wx(21), wy(60)) == kWhitePixel);
    // Once round a box this size, with no pixel thicker than it need be.
    CHECK(count_on_canvas(buffer, kBlackPixel) > 2 * 100);
    CHECK(count_on_canvas(buffer, kBlackPixel) < 2 * 100 + 2 * 60);

    // A mouse that has not moved changes nothing.
    move(app, 120, 90);
    CHECK(!app.needs_repaint());
}

static void preview_follows_the_mouse_and_leaves_no_trail() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Ellipse);
    press(app, 20, 30);
    move(app, 120, 90);
    app.paint(buffer);

    // Pulled in to a smaller box: the bigger ellipse is gone from the window.
    move(app, 60, 50);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(shows_black_where(buffer, ellipse_on_blank(20, 30, 60, 50)));
    CHECK(buffer.at(wx(40), wy(30)) == kBlackPixel);
    CHECK(buffer.at(wx(60), wy(40)) == kBlackPixel);
    CHECK(buffer.at(wx(120), wy(60)) == kWhitePixel);
    CHECK(buffer.at(wx(70), wy(90)) == kWhitePixel);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);

    // Across the first corner to the other side of it, up and to the left.
    move(app, 4, 10);
    app.paint(buffer);
    CHECK(shows_black_where(buffer, ellipse_on_blank(20, 30, 4, 10)));
    CHECK(buffer.at(wx(12), wy(10)) == kBlackPixel);
    CHECK(buffer.at(wx(4), wy(20)) == kBlackPixel);
    CHECK(buffer.at(wx(20), wy(20)) == kBlackPixel);
    CHECK(buffer.at(wx(40), wy(30)) == kWhitePixel);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);

    // Only the ellipse up to where the button is let go ends up on the canvas.
    let_go(app, 4, 10);
    CHECK(app.needs_repaint());
    CHECK(same_pixels(app.canvas(), ellipse_on_blank(20, 30, 4, 10)));
    CHECK(app.tool() == Tool::Ellipse);
}

static void release_draws_exactly_what_the_preview_showed() {
    const int corners[][4] = {
        {100, 100, 100, 100}, // no drag at all
        {10, 20, 600, 20},    // one row
        {30, 470, 30, 5},     // one column, bottom to top
        {10, 20, 600, 21},    // two rows
        {5, 5, 400, 400},     // down and right: a circle
        {600, 10, 12, 300},   // down and left
        {300, 470, 340, 3},   // up and right, tall and narrow
        {500, 400, 100, 50},  // up and left
        {320, 240, 716, 292}, // off the right edge
        {320, 240, -30, 100}, // under the toolbox
        {320, 240, 200, -6},  // off the top
        {320, 240, 400, 560}, // off the bottom, into the palette strip
        {320, 240, 716, 560}, // off the corner, past the resize handle
        {639, 479, 0, 0},     // the whole canvas
    };
    for (const auto& c : corners) {
        App app;
        PixelBuffer blank;
        click_tool(app, Tool::Ellipse);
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

        const Canvas expected = ellipse_on_blank(c[0], c[1], c[2], c[3]);
        CHECK(same_pixels(app.canvas(), expected));
        CHECK(count_on_canvas(drawn, kBlackPixel) == count_colour(expected, kBlack));
        CHECK(count_colour(expected, kBlack) > 0);
    }
}

static void ellipse_leaves_what_is_inside_it_alone() {
    App app;
    // A pencil stroke along row 100, then an ellipse drawn across it.
    press(app, 50, 100);
    move(app, 250, 100);
    let_go(app, 250, 100);
    click_tool(app, Tool::Ellipse);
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
    // The stroke lost only the two pixels where the ellipse crosses it.
    CHECK(count_colour(app.canvas(), kBlack) == 199);
    CHECK(app.canvas().get(100, 100) == kBlue);
    CHECK(app.canvas().get(200, 100) == kBlue);
    CHECK(app.canvas().get(101, 100) == kBlack);
    CHECK(app.canvas().get(150, 100) == kBlack);
    CHECK(app.canvas().get(150, 99) == kWhite);
    CHECK(app.canvas().get(150, 50) == kBlue);
    CHECK(app.canvas().get(150, 150) == kBlue);
    const int blue = count_colour(app.canvas(), kBlue);
    CHECK(blue == count_colour(ellipse_on_blank(100, 50, 200, 150), kBlack));
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480 - blue - 199);
}

static void right_button_draws_the_ellipse_in_the_secondary_colour() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Ellipse);
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    CHECK(app.secondary_colour() == kBlue);
    const int pixels = count_colour(ellipse_on_blank(50, 60, 150, 110), kBlack);

    press(app, 50, 60, MouseButton::Right);
    move(app, 150, 110);
    app.paint(buffer);
    CHECK(count_on_canvas(buffer, kBluePixel) == pixels);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 0);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);

    let_go(app, 150, 110, MouseButton::Right);
    CHECK(count_colour(app.canvas(), kBlue) == pixels);
    CHECK(count_colour(app.canvas(), kBlack) == 0);

    // The left button still draws in the primary colour.
    press(app, 300, 60);
    move(app, 400, 110);
    let_go(app, 400, 110);
    CHECK(count_colour(app.canvas(), kBlack) == pixels);
    CHECK(count_colour(app.canvas(), kBlue) == pixels);
    CHECK(app.primary_colour() == kBlack);
    CHECK(app.secondary_colour() == kBlue);
}

static void transparent_ellipse_shows_the_checkerboard_before_and_after() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Ellipse);
    click_swatch(app, kTransparentSwatch);
    CHECK(app.primary_colour() == kTransparent);

    // The ellipse's leftmost pixels are in a dark checkerboard square. Its two topmost
    // in the middle are either side of the line between a dark square and a light one.
    press(app, 0, 16);
    move(app, 31, 47);
    app.paint(buffer);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(buffer.at(wx(0), wy(31)) == 0xFFC0C0C0);
    CHECK(buffer.at(wx(15), wy(16)) == 0xFFC0C0C0);
    CHECK(buffer.at(wx(16), wy(16)) == kWhitePixel);
    // Inside the ellipse the white canvas still shows.
    CHECK(buffer.at(wx(15), wy(31)) == kWhitePixel);
    CHECK(count_on_canvas(buffer, 0xFFC0C0C0) > 0);

    let_go(app, 31, 47);
    PixelBuffer drawn;
    app.paint(drawn);
    CHECK(drawn.pixels == buffer.pixels);
    CHECK(count_colour(app.canvas(), kTransparent) == count_colour(ellipse_on_blank(0, 16, 31, 47), kBlack));
    CHECK(app.canvas().get(0, 31) == kTransparent);
    CHECK(app.canvas().get(15, 16) == kTransparent);
    CHECK(app.canvas().get(16, 16) == kTransparent);
    CHECK(app.canvas().get(15, 31) == kWhite);
}

static void ellipse_belongs_to_the_button_that_started_it() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Ellipse);
    click_swatch(app, kBlueSwatch, MouseButton::Right);

    press(app, 10, 40);
    move(app, 19, 49);
    // Another button going down or up neither ends the ellipse nor starts a second one.
    press(app, 19, 49, MouseButton::Right);
    let_go(app, 19, 49, MouseButton::Right);
    press(app, 19, 49, MouseButton::Middle);
    let_go(app, 19, 49, MouseButton::Middle);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    move(app, 29, 59);
    app.paint(buffer);
    CHECK(shows_black_where(buffer, ellipse_on_blank(10, 40, 29, 59)));
    let_go(app, 29, 59);
    CHECK(same_pixels(app.canvas(), ellipse_on_blank(10, 40, 29, 59)));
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
    CHECK(same_pixels(app.canvas(), ellipse_on_blank(10, 40, 29, 59)));
}

static void ellipse_starts_only_on_the_canvas() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Ellipse);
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

    // Pressed on the canvas and dragged off past its corner: only the part on the canvas
    // is drawn, and the canvas keeps its size.
    press(app, 540, 380);
    move(app, 739, 579);
    let_go(app, 739, 579);
    CHECK(same_pixels(app.canvas(), ellipse_on_blank(540, 380, 739, 579)));
    CHECK(app.canvas().get(540, 479) == kBlack);
    CHECK(app.canvas().get(639, 380) == kBlack);
    CHECK(app.canvas().get(639, 479) == kWhite);
    CHECK(app.canvas().width() == 640);
    CHECK(app.canvas().height() == 480);
}

static void preview_stays_inside_a_window_smaller_than_the_canvas() {
    App app;
    click_tool(app, Tool::Ellipse);
    // The palette strip now starts at row 40 and covers the canvas below it.
    app.handle(Event::window_resized(100, 80));
    PixelBuffer blank;
    app.paint(blank);
    CHECK(blank.pixels.size() == 100u * 80u);

    press(app, 10, 10);
    move(app, 100, 53);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(buffer.pixels.size() == 100u * 80u);
    // The window shows canvas columns 0..55 and rows 0..31: the upper left of the ellipse.
    const Canvas expected = ellipse_on_blank(10, 10, 100, 53);
    int wrong = 0;
    int shown = 0;
    for (int y = 0; y < buffer.height; ++y) {
        for (int x = 0; x < buffer.width; ++x) {
            const bool visible_canvas = x >= wx(0) && y >= wy(0) && y < app.palette_top();
            const bool on_ellipse = visible_canvas && expected.get(x - wx(0), y - wy(0)) == kBlack;
            wrong += buffer.at(x, y) != (on_ellipse ? kBlackPixel : blank.at(x, y));
            shown += on_ellipse;
        }
    }
    CHECK(wrong == 0);
    CHECK(shown > 40);
    CHECK(buffer.at(wx(55), wy(10)) == kBlackPixel);
    CHECK(buffer.at(wx(10), wy(31)) == kBlackPixel);

    // The whole ellipse is drawn all the same.
    let_go(app, 100, 53);
    CHECK(same_pixels(app.canvas(), expected));

    // A window with no room for the canvas at all.
    press(app, 20, 20);
    app.handle(Event::window_resized(30, 20));
    move(app, 30, 25);
    app.paint(buffer);
    CHECK(buffer.pixels.size() == 30u * 20u);
    let_go(app, 30, 25);
}

// A blank canvas with the filled ellipse that fits between two corners drawn on it in black.
static Canvas filled_ellipse_on_blank(int x0, int y0, int x1, int y1) {
    Canvas canvas;
    minipaint::walk_filled_ellipse(x0, y0, x1, y1, [&](int x, int y) { canvas.set(x, y, kBlack); });
    return canvas;
}

static void filled_style_shows_a_solid_ellipse_without_drawing_it() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Ellipse);
    click_style(app, ShapeStyle::Filled);
    CHECK(app.shape_style() == ShapeStyle::Filled);
    app.paint(buffer);

    press(app, 20, 30);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 1);

    // A box 101 wide and 61 high: the whole ellipse is shown, and the canvas is still blank.
    move(app, 120, 90);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(shows_black_where(buffer, filled_ellipse_on_blank(20, 30, 120, 90)));
    // The middle of each side, and the middle of the ellipse.
    CHECK(buffer.at(wx(70), wy(30)) == kBlackPixel);
    CHECK(buffer.at(wx(70), wy(90)) == kBlackPixel);
    CHECK(buffer.at(wx(20), wy(60)) == kBlackPixel);
    CHECK(buffer.at(wx(120), wy(60)) == kBlackPixel);
    CHECK(buffer.at(wx(70), wy(60)) == kBlackPixel);
    CHECK(buffer.at(wx(70), wy(31)) == kBlackPixel);
    // The corners of the box stay clear.
    CHECK(buffer.at(wx(20), wy(30)) == kWhitePixel);
    CHECK(buffer.at(wx(120), wy(90)) == kWhitePixel);
    // About pi/4 of the box, which is 6161 pixels.
    CHECK(count_on_canvas(buffer, kBlackPixel) > 4700);
    CHECK(count_on_canvas(buffer, kBlackPixel) < 4950);

    move(app, 120, 90);
    CHECK(!app.needs_repaint());

    // Pulled in to a smaller box, then across the first corner: no trail is left.
    move(app, 60, 50);
    app.paint(buffer);
    CHECK(shows_black_where(buffer, filled_ellipse_on_blank(20, 30, 60, 50)));
    CHECK(buffer.at(wx(70), wy(60)) == kWhitePixel);
    move(app, 4, 10);
    app.paint(buffer);
    CHECK(shows_black_where(buffer, filled_ellipse_on_blank(20, 30, 4, 10)));
    CHECK(buffer.at(wx(40), wy(40)) == kWhitePixel);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);

    // Only the ellipse up to where the button is let go ends up on the canvas.
    let_go(app, 4, 10);
    CHECK(app.needs_repaint());
    CHECK(same_pixels(app.canvas(), filled_ellipse_on_blank(20, 30, 4, 10)));
    CHECK(app.canvas().get(12, 20) == kBlack);
    CHECK(app.tool() == Tool::Ellipse);
    CHECK(app.shape_style() == ShapeStyle::Filled);
}

static void filled_ellipse_has_the_same_edge_as_the_outline() {
    // The outline in blue over the filled ellipse in black covers its whole rim:
    // no black pixel is left with white next to it.
    App app;
    click_tool(app, Tool::Ellipse);
    click_style(app, ShapeStyle::Filled);
    press(app, 100, 50);
    move(app, 263, 141);
    let_go(app, 263, 141);
    const int filled = count_colour(app.canvas(), kBlack);

    click_style(app, ShapeStyle::Outline);
    click_swatch(app, kBlueSwatch);
    press(app, 263, 141);
    move(app, 100, 50);
    let_go(app, 100, 50);
    const int outline = count_colour(app.canvas(), kBlue);
    CHECK(outline > 0);
    CHECK(count_colour(app.canvas(), kBlack) == filled - outline);

    int bare = 0;
    for (int y = 40; y < 152; ++y) {
        for (int x = 90; x < 274; ++x) {
            if (app.canvas().get(x, y) != kBlack) {
                continue;
            }
            bare += app.canvas().get(x - 1, y) == kWhite || app.canvas().get(x + 1, y) == kWhite ||
                    app.canvas().get(x, y - 1) == kWhite || app.canvas().get(x, y + 1) == kWhite;
        }
    }
    CHECK(bare == 0);
}

static void filled_ellipse_covers_what_is_inside_it() {
    App app;
    // A pencil stroke along row 100, then a filled ellipse drawn across it.
    press(app, 50, 100);
    move(app, 250, 100);
    let_go(app, 250, 100);
    click_tool(app, Tool::Ellipse);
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
    // The stroke keeps only what lies beside the ellipse.
    CHECK(count_colour(app.canvas(), kBlack) == 100);
    CHECK(app.canvas().get(99, 100) == kBlack);
    CHECK(app.canvas().get(150, 100) == kBlue);
    CHECK(app.canvas().get(201, 100) == kBlack);
    CHECK(count_colour(app.canvas(), kBlue) == count_colour(filled_ellipse_on_blank(100, 50, 200, 150), kBlack));
    // The corners of the box are not part of it.
    CHECK(app.canvas().get(100, 50) == kWhite);
    CHECK(app.canvas().get(200, 150) == kWhite);
}

static void filled_ellipse_is_drawn_exactly_as_previewed() {
    const int corners[][4] = {
        {100, 100, 100, 100}, // no drag at all
        {10, 20, 600, 20},    // one row
        {30, 470, 30, 5},     // one column, bottom to top
        {5, 5, 400, 400},     // down and right: a disc
        {600, 10, 12, 300},   // down and left
        {300, 470, 340, 3},   // up and right, tall and narrow
        {320, 240, 716, 292}, // off the right edge
        {320, 240, -30, 100}, // under the toolbox
        {320, 240, 200, -6},  // off the top
        {320, 240, 716, 560}, // off the corner, past the resize handle
        {639, 479, 0, 0},     // the whole canvas
    };
    for (const auto& c : corners) {
        App app;
        PixelBuffer blank;
        click_tool(app, Tool::Ellipse);
        click_style(app, ShapeStyle::Filled);
        app.paint(blank);

        press(app, c[0], c[1], MouseButton::Left);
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

        const Canvas expected = filled_ellipse_on_blank(c[0], c[1], c[2], c[3]);
        CHECK(same_pixels(app.canvas(), expected));
        CHECK(count_on_canvas(drawn, kBlackPixel) == count_colour(expected, kBlack));
        CHECK(count_colour(expected, kBlack) > 0);
    }
}

static void filled_ellipse_uses_the_colour_of_its_button() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Ellipse);
    click_style(app, ShapeStyle::Filled);
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    const int pixels = count_colour(filled_ellipse_on_blank(50, 60, 150, 110), kBlack);

    press(app, 50, 60, MouseButton::Right);
    move(app, 150, 110);
    app.paint(buffer);
    CHECK(count_on_canvas(buffer, kBluePixel) == pixels);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 0);
    let_go(app, 150, 110, MouseButton::Right);
    CHECK(count_colour(app.canvas(), kBlue) == pixels);

    // The left button fills in the primary colour.
    press(app, 300, 60);
    move(app, 400, 110);
    let_go(app, 400, 110);
    CHECK(count_colour(app.canvas(), kBlack) == pixels);
    CHECK(count_colour(app.canvas(), kBlue) == pixels);
    CHECK(app.primary_colour() == kBlack);
    CHECK(app.secondary_colour() == kBlue);
}

static void transparent_filled_ellipse_shows_the_checkerboard_before_and_after() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Ellipse);
    click_style(app, ShapeStyle::Filled);
    click_swatch(app, kTransparentSwatch);

    press(app, 0, 16);
    move(app, 31, 47);
    app.paint(buffer);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    // The middle of the ellipse is where four checkerboard squares meet.
    CHECK(buffer.at(wx(15), wy(31)) == kWhitePixel);
    CHECK(buffer.at(wx(16), wy(31)) == 0xFFC0C0C0);
    CHECK(buffer.at(wx(15), wy(32)) == 0xFFC0C0C0);
    CHECK(buffer.at(wx(16), wy(32)) == kWhitePixel);

    let_go(app, 31, 47);
    PixelBuffer drawn;
    app.paint(drawn);
    CHECK(drawn.pixels == buffer.pixels);
    CHECK(count_colour(app.canvas(), kTransparent) == count_colour(filled_ellipse_on_blank(0, 16, 31, 47), kBlack));
    CHECK(app.canvas().get(15, 31) == kTransparent);
    CHECK(app.canvas().get(0, 16) == kWhite);
}

static void filled_preview_stays_inside_a_window_smaller_than_the_canvas() {
    App app;
    click_tool(app, Tool::Ellipse);
    click_style(app, ShapeStyle::Filled);
    // The palette strip now starts at row 40 and covers the canvas below it.
    app.handle(Event::window_resized(100, 80));
    PixelBuffer blank;
    app.paint(blank);

    press(app, 10, 10);
    move(app, 100, 53);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(buffer.pixels.size() == 100u * 80u);
    // The window shows canvas columns 0..55 and rows 0..31: the upper left of the ellipse.
    const Canvas expected = filled_ellipse_on_blank(10, 10, 100, 53);
    int wrong = 0;
    int shown = 0;
    for (int y = 0; y < buffer.height; ++y) {
        for (int x = 0; x < buffer.width; ++x) {
            const bool visible_canvas = x >= wx(0) && y >= wy(0) && y < app.palette_top();
            const bool on_ellipse = visible_canvas && expected.get(x - wx(0), y - wy(0)) == kBlack;
            wrong += buffer.at(x, y) != (on_ellipse ? kBlackPixel : blank.at(x, y));
            shown += on_ellipse;
        }
    }
    CHECK(wrong == 0);
    CHECK(shown > 400);

    // The whole ellipse is drawn all the same.
    let_go(app, 100, 53);
    CHECK(same_pixels(app.canvas(), expected));

    // A window with no room for the canvas at all.
    press(app, 20, 20);
    app.handle(Event::window_resized(30, 20));
    move(app, 30, 25);
    app.paint(buffer);
    CHECK(buffer.pixels.size() == 30u * 20u);
    let_go(app, 30, 25);
}

static void rectangle_and_ellipse_share_one_style() {
    App app;
    click_tool(app, Tool::Rectangle);
    click_style(app, ShapeStyle::Filled);
    click_tool(app, Tool::Ellipse);
    CHECK(app.shape_style() == ShapeStyle::Filled);

    // Set to filled with the rectangle tool, the ellipse is filled too.
    press(app, 110, 10);
    move(app, 150, 40);
    let_go(app, 150, 40);
    CHECK(same_pixels(app.canvas(), filled_ellipse_on_blank(110, 10, 150, 40)));
    CHECK(app.canvas().get(130, 25) == kBlack);

    // Set back to outline with the ellipse tool, the rectangle is an outline too.
    click_style(app, ShapeStyle::Outline);
    CHECK(app.shape_style() == ShapeStyle::Outline);
    press(app, 310, 10);
    move(app, 350, 40);
    let_go(app, 350, 40);
    CHECK(app.canvas().get(330, 10) == kBlack);
    CHECK(app.canvas().get(330, 25) == kWhite);

    click_tool(app, Tool::Rectangle);
    CHECK(app.shape_style() == ShapeStyle::Outline);
    press(app, 210, 10);
    move(app, 250, 40);
    let_go(app, 250, 40);
    CHECK(app.canvas().get(210, 10) == kBlack);
    CHECK(app.canvas().get(230, 25) == kWhite);

    // A drag that wanders over the style buttons presses none of them.
    click_tool(app, Tool::Ellipse);
    const int style_x = Toolbox::kButtonLeft + 14;
    const int style_y = Toolbox::style_top(ShapeStyle::Filled) + 14;
    app.handle(Event::mouse_down(wx(100), style_y, MouseButton::Left));
    app.handle(Event::mouse_move(style_x, style_y));
    app.handle(Event::mouse_up(style_x, style_y, MouseButton::Left));
    CHECK(app.shape_style() == ShapeStyle::Outline);
}

static void eyedropper_hands_back_to_the_ellipse_tool() {
    App app;
    click_tool(app, Tool::Ellipse);
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    press(app, 50, 50, MouseButton::Right);
    move(app, 150, 100);
    let_go(app, 150, 100, MouseButton::Right);
    const int pixels = count_colour(app.canvas(), kBlue);

    click_tool(app, Tool::Eyedropper);
    CHECK(app.tool() == Tool::Eyedropper);
    click(app, wx(100), wy(50));
    CHECK(app.primary_colour() == kBlue);
    CHECK(app.tool() == Tool::Ellipse);

    // The pencil is still a pencil after the ellipse tool has been used.
    click_tool(app, Tool::Pencil);
    press(app, 10, 200);
    move(app, 60, 200);
    move(app, 60, 250);
    let_go(app, 60, 250);
    CHECK(count_colour(app.canvas(), kBlue) == pixels + 101);
}

int main() {
    dragging_shows_the_ellipse_without_drawing_it();
    preview_follows_the_mouse_and_leaves_no_trail();
    release_draws_exactly_what_the_preview_showed();
    ellipse_leaves_what_is_inside_it_alone();
    right_button_draws_the_ellipse_in_the_secondary_colour();
    transparent_ellipse_shows_the_checkerboard_before_and_after();
    ellipse_belongs_to_the_button_that_started_it();
    ellipse_starts_only_on_the_canvas();
    preview_stays_inside_a_window_smaller_than_the_canvas();
    filled_style_shows_a_solid_ellipse_without_drawing_it();
    filled_ellipse_has_the_same_edge_as_the_outline();
    filled_ellipse_covers_what_is_inside_it();
    filled_ellipse_is_drawn_exactly_as_previewed();
    filled_ellipse_uses_the_colour_of_its_button();
    transparent_filled_ellipse_shows_the_checkerboard_before_and_after();
    filled_preview_stays_inside_a_window_smaller_than_the_canvas();
    rectangle_and_ellipse_share_one_style();
    eyedropper_hands_back_to_the_ellipse_tool();
    return check_result();
}
