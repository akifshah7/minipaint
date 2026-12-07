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

static void dragging_shows_the_line_without_drawing_it() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Line);
    CHECK(app.tool() == Tool::Line);
    app.paint(buffer);

    // Only the start so far.
    press(app, 20, 30);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(buffer.at(wx(20), wy(30)) == kBlackPixel);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 1);

    // One jump of 300 pixels: the whole diagonal is shown, and the canvas is still blank.
    move(app, 320, 330);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 301);
    int missing = 0;
    for (int i = 0; i <= 300; ++i) {
        if (buffer.at(wx(20 + i), wy(30 + i)) != kBlackPixel) {
            ++missing;
        }
    }
    CHECK(missing == 0);

    // A mouse that has not moved changes nothing.
    move(app, 320, 330);
    CHECK(!app.needs_repaint());
}

static void preview_follows_the_mouse_and_leaves_no_trail() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Line);
    press(app, 20, 30);
    move(app, 320, 330);
    app.paint(buffer);

    // Swung up to a level line: the diagonal is gone from the window.
    move(app, 320, 30);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 301);
    CHECK(buffer.at(wx(20), wy(30)) == kBlackPixel);
    CHECK(buffer.at(wx(170), wy(30)) == kBlackPixel);
    CHECK(buffer.at(wx(320), wy(30)) == kBlackPixel);
    CHECK(buffer.at(wx(170), wy(180)) == kWhitePixel);
    CHECK(buffer.at(wx(320), wy(330)) == kWhitePixel);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);

    // Shortened back to its start.
    move(app, 20, 30);
    app.paint(buffer);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 1);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);

    // Only the line to where the button is let go ends up on the canvas.
    move(app, 20, 130);
    let_go(app, 20, 130);
    CHECK(app.needs_repaint());
    CHECK(count_colour(app.canvas(), kBlack) == 101);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480 - 101);
    CHECK(app.canvas().get(20, 30) == kBlack);
    CHECK(app.canvas().get(20, 130) == kBlack);
    CHECK(app.tool() == Tool::Line);
}

static void release_draws_exactly_what_the_preview_showed() {
    const int ends[][4] = {
        {100, 100, 100, 100}, // no drag at all
        {10, 20, 600, 20},    // level
        {30, 470, 30, 5},     // upright, bottom to top
        {5, 5, 400, 400},     // exact diagonal
        {600, 10, 12, 300},   // shallow, right to left
        {300, 470, 340, 3},   // steep, bottom to top
        {320, 240, 716, 292}, // off the right edge
        {320, 240, -30, 100}, // under the toolbox
        {320, 240, 200, -6},  // off the top
        {320, 240, 400, 560}, // off the bottom, into the palette strip
        {639, 479, 0, 0},     // corner to corner
    };
    for (const auto& end : ends) {
        App app;
        PixelBuffer blank;
        click_tool(app, Tool::Line);
        app.paint(blank);

        press(app, end[0], end[1]);
        move(app, end[2], end[3]);
        PixelBuffer preview;
        app.paint(preview);
        CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
        // Nothing is shown outside the canvas, however far the line reaches.
        CHECK(count_changed_around_canvas(preview, blank) == 0);

        let_go(app, end[2], end[3]);
        PixelBuffer drawn;
        app.paint(drawn);
        CHECK(drawn.pixels == preview.pixels);

        Canvas expected;
        minipaint::draw_line(expected, end[0], end[1], end[2], end[3], kBlack);
        CHECK(same_pixels(app.canvas(), expected));
        CHECK(count_on_canvas(drawn, kBlackPixel) == count_colour(expected, kBlack));
        CHECK(count_colour(expected, kBlack) > 0);
    }
}

static void right_button_draws_the_line_in_the_secondary_colour() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Line);
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    CHECK(app.secondary_colour() == kBlue);

    press(app, 50, 60, MouseButton::Right);
    move(app, 150, 60);
    app.paint(buffer);
    CHECK(count_on_canvas(buffer, kBluePixel) == 101);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 0);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);

    let_go(app, 150, 60, MouseButton::Right);
    CHECK(count_colour(app.canvas(), kBlue) == 101);
    CHECK(count_colour(app.canvas(), kBlack) == 0);

    // The left button still draws in the primary colour, over the blue where they cross.
    press(app, 100, 10);
    move(app, 100, 110);
    let_go(app, 100, 110);
    CHECK(count_colour(app.canvas(), kBlack) == 101);
    CHECK(count_colour(app.canvas(), kBlue) == 100);
    CHECK(app.canvas().get(100, 60) == kBlack);
    CHECK(app.primary_colour() == kBlack);
    CHECK(app.secondary_colour() == kBlue);
}

static void transparent_line_shows_the_checkerboard_before_and_after() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Line);
    click_swatch(app, kTransparentSwatch);
    CHECK(app.primary_colour() == kTransparent);

    // Row 20 crosses checkerboard squares that start light at x 0, 16, 32 and dark at x 8, 24.
    press(app, 0, 20);
    move(app, 31, 20);
    app.paint(buffer);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(buffer.at(wx(7), wy(20)) == kWhitePixel);
    CHECK(buffer.at(wx(8), wy(20)) == 0xFFC0C0C0);
    CHECK(buffer.at(wx(15), wy(20)) == 0xFFC0C0C0);
    CHECK(buffer.at(wx(16), wy(20)) == kWhitePixel);
    CHECK(buffer.at(wx(31), wy(20)) == 0xFFC0C0C0);
    CHECK(count_on_canvas(buffer, 0xFFC0C0C0) == 16);

    let_go(app, 31, 20);
    PixelBuffer drawn;
    app.paint(drawn);
    CHECK(drawn.pixels == buffer.pixels);
    CHECK(count_colour(app.canvas(), kTransparent) == 32);
    CHECK(app.canvas().get(0, 20) == kTransparent);
    CHECK(app.canvas().get(31, 20) == kTransparent);
}

static void line_belongs_to_the_button_that_started_it() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Line);
    click_swatch(app, kBlueSwatch, MouseButton::Right);

    press(app, 10, 40);
    move(app, 19, 40);
    // Another button going down or up neither ends the line nor starts a second one.
    press(app, 19, 40, MouseButton::Right);
    let_go(app, 19, 40, MouseButton::Right);
    press(app, 19, 40, MouseButton::Middle);
    let_go(app, 19, 40, MouseButton::Middle);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    move(app, 29, 40);
    app.paint(buffer);
    CHECK(count_on_canvas(buffer, kBlackPixel) == 20);
    let_go(app, 29, 40);
    CHECK(count_colour(app.canvas(), kBlack) == 20);
    CHECK(count_colour(app.canvas(), kBlue) == 0);

    // With no button held the mouse shows and draws nothing.
    app.paint(buffer);
    move(app, 300, 300);
    CHECK(!app.needs_repaint());
    CHECK(count_colour(app.canvas(), kBlack) == 20);

    // The middle button never draws.
    press(app, 10, 80, MouseButton::Middle);
    move(app, 50, 80);
    let_go(app, 50, 80, MouseButton::Middle);
    CHECK(!app.needs_repaint());
    CHECK(count_colour(app.canvas(), kBlack) == 20);
}

static void line_starts_only_on_the_canvas() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Line);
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

    // The first and the last canvas pixel can both start a line.
    press(app, 0, 0);
    let_go(app, 0, 0);
    press(app, 639, 479);
    move(app, 630, 479);
    let_go(app, 630, 479);
    CHECK(app.canvas().get(0, 0) == kBlack);
    CHECK(app.canvas().get(639, 479) == kBlack);
    CHECK(count_colour(app.canvas(), kBlack) == 11);
}

static void line_dragged_over_the_toolbox_and_palette_presses_nothing() {
    App app;
    click_tool(app, Tool::Line);
    const int button_x = Toolbox::kButtonLeft + 14;
    const int button_y = Toolbox::button_top(Tool::Pencil) + 14;
    app.handle(Event::mouse_down(wx(100), button_y, MouseButton::Left));
    app.handle(Event::mouse_move(button_x, button_y));
    app.handle(Event::mouse_up(button_x, button_y, MouseButton::Left));
    CHECK(app.tool() == Tool::Line);
    // Only the part of the line on the canvas is drawn: canvas x 0..100.
    CHECK(count_colour(app.canvas(), kBlack) == 101);

    const int swatch_x = Palette::swatch_left(kBlueSwatch) + 5;
    const int swatch_y = app.palette_top() + Palette::kSwatchTop + 5;
    app.handle(Event::mouse_down(swatch_x, wy(400), MouseButton::Left));
    app.handle(Event::mouse_move(swatch_x, swatch_y));
    app.handle(Event::mouse_up(swatch_x, swatch_y, MouseButton::Left));
    CHECK(app.primary_colour() == kBlack);
    // Canvas rows 400..479 of that column.
    CHECK(count_colour(app.canvas(), kBlack) == 101 + 80);
}

static void preview_stays_inside_a_window_smaller_than_the_canvas() {
    App app;
    click_tool(app, Tool::Line);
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
    CHECK(buffer.at(wx(10), wy(10)) == kBlackPixel);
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
    // The line drops 22 rows before it reaches the palette strip, and never gets to the window's right edge.
    CHECK(changed > 22);
    CHECK(changed < 60);
    CHECK(changed_off_canvas == 0);

    // The whole line is drawn all the same.
    let_go(app, 600, 400);
    CHECK(count_colour(app.canvas(), kBlack) == 591);
    CHECK(app.canvas().get(600, 400) == kBlack);

    // A window with no room for the canvas at all.
    press(app, 10, 10);
    app.handle(Event::window_resized(30, 20));
    move(app, 20, 15);
    app.paint(buffer);
    CHECK(buffer.pixels.size() == 30u * 20u);
    let_go(app, 20, 15);
}

static void line_can_be_drawn_on_a_resized_canvas() {
    App app;
    click_tool(app, Tool::Line);
    // The corner handle, dragged 60 right and 40 down.
    press(app, 643, 483);
    move(app, 703, 523);
    let_go(app, 703, 523);
    CHECK(app.canvas().width() == 700);
    CHECK(app.canvas().height() == 520);
    CHECK(app.tool() == Tool::Line);

    press(app, 600, 500);
    move(app, 690, 500);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(buffer.at(wx(690), wy(500)) == kBlackPixel);
    CHECK(count_colour(app.canvas(), kBlack) == 0);
    let_go(app, 690, 500);
    CHECK(count_colour(app.canvas(), kBlack) == 91);
}

static void eyedropper_hands_back_to_the_line_tool() {
    App app;
    click_tool(app, Tool::Line);
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    press(app, 50, 50, MouseButton::Right);
    move(app, 150, 50);
    let_go(app, 150, 50, MouseButton::Right);

    click_tool(app, Tool::Eyedropper);
    CHECK(app.tool() == Tool::Eyedropper);
    click(app, wx(100), wy(50));
    CHECK(app.primary_colour() == kBlue);
    CHECK(app.tool() == Tool::Line);

    // The pencil is still a pencil after the line tool has been used.
    click_tool(app, Tool::Pencil);
    press(app, 10, 200);
    move(app, 60, 200);
    move(app, 60, 250);
    let_go(app, 60, 250);
    CHECK(count_colour(app.canvas(), kBlue) == 101 + 101);
}

int main() {
    dragging_shows_the_line_without_drawing_it();
    preview_follows_the_mouse_and_leaves_no_trail();
    release_draws_exactly_what_the_preview_showed();
    right_button_draws_the_line_in_the_secondary_colour();
    transparent_line_shows_the_checkerboard_before_and_after();
    line_belongs_to_the_button_that_started_it();
    line_starts_only_on_the_canvas();
    line_dragged_over_the_toolbox_and_palette_presses_nothing();
    preview_stays_inside_a_window_smaller_than_the_canvas();
    line_can_be_drawn_on_a_resized_canvas();
    eyedropper_hands_back_to_the_line_tool();
    return check_result();
}
