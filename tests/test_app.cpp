#include "check.h"
#include "ui/app.h"

using minipaint::App;
using minipaint::Colour;
using minipaint::Event;
using minipaint::MouseButton;
using minipaint::PixelBuffer;

static const std::uint32_t kWhitePixel = 0xFFFFFFFF;
static const std::uint32_t kGrey = App::kWorkspacePixel;

static void first_paint_shows_a_blank_white_canvas() {
    App app;
    PixelBuffer buffer;
    app.paint(buffer);

    CHECK(buffer.width == 800);
    CHECK(buffer.height == 600);
    CHECK(buffer.pixels.size() == 800u * 600u);

    // The canvas covers x 44..683 and y 8..487. Right of the toolbox and above the palette strip, which
    // takes the bottom 40 rows, everything else is workspace grey, apart from the 8-pixel resize handle
    // at the canvas's bottom-right corner.
    CHECK(app.palette_top() == 560);
    int wrong = 0;
    for (int y = 0; y < app.palette_top(); ++y) {
        for (int x = minipaint::Toolbox::kWidth; x < buffer.width; ++x) {
            const bool on_canvas = x >= 44 && x < 684 && y >= 8 && y < 488;
            const bool on_handle = x >= 684 && x < 692 && y >= 488 && y < 496;
            if (!on_handle && buffer.at(x, y) != (on_canvas ? kWhitePixel : kGrey)) {
                ++wrong;
            }
        }
    }
    CHECK(wrong == 0);
}

static void repaint_is_needed_only_after_a_change() {
    App app;
    PixelBuffer buffer;
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(!app.needs_repaint());

    app.handle(Event::window_resized(800, 600));
    CHECK(!app.needs_repaint());

    app.handle(Event::window_resized(1000, 700));
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(!app.needs_repaint());
    CHECK(buffer.width == 1000);
    CHECK(buffer.height == 700);
    CHECK(buffer.pixels.size() == 1000u * 700u);
    CHECK(buffer.at(683, 487) == kWhitePixel);
    CHECK(buffer.at(684, 487) == kGrey);
    CHECK(buffer.at(999, 659) == kGrey);
    CHECK(buffer.at(999, 660) == minipaint::Palette::kBackgroundPixel);
}

static void window_smaller_than_the_canvas_is_clipped() {
    App app;
    PixelBuffer buffer;
    app.handle(Event::window_resized(100, 50));
    app.paint(buffer);
    CHECK(buffer.width == 100);
    CHECK(buffer.height == 50);
    CHECK(buffer.pixels.size() == 100u * 50u);
    CHECK(buffer.at(40, 0) == kGrey);
    CHECK(buffer.at(44, 8) == kWhitePixel);
    CHECK(buffer.at(99, 9) == kWhitePixel);
    CHECK(buffer.at(99, 10) == minipaint::Palette::kBackgroundPixel);

    app.handle(Event::window_resized(0, -3));
    app.paint(buffer);
    CHECK(buffer.width == 1);
    CHECK(buffer.height == 1);
    CHECK(buffer.pixels.size() == 1u);
}

static void canvas_is_blended_over_a_checkerboard() {
    App app;
    PixelBuffer buffer;
    const Colour clear{0, 0, 0, 0};
    const Colour red{255, 0, 0, 255};
    const Colour half_black{0, 0, 0, 128};

    // Canvas pixels 0..7 are on a light cell, 8..15 on a dark one.
    app.canvas().set(0, 0, clear);
    app.canvas().set(8, 0, clear);
    app.canvas().set(0, 8, clear);
    app.canvas().set(8, 8, clear);
    app.canvas().set(1, 0, red);
    app.canvas().set(2, 0, half_black);
    app.canvas().set(9, 0, half_black);
    app.paint(buffer);

    const int left = App::kCanvasLeft;
    const int top = App::kCanvasTop;
    CHECK(buffer.at(left + 0, top + 0) == 0xFFFFFFFF);
    CHECK(buffer.at(left + 8, top + 0) == 0xFFC0C0C0);
    CHECK(buffer.at(left + 0, top + 8) == 0xFFC0C0C0);
    CHECK(buffer.at(left + 8, top + 8) == 0xFFFFFFFF);
    CHECK(buffer.at(left + 1, top + 0) == 0xFFFF0000);
    CHECK(buffer.at(left + 2, top + 0) == 0xFF7F7F7F);
    CHECK(buffer.at(left + 9, top + 0) == 0xFF606060);
}

static int count_colour(const App& app, Colour colour) {
    int count = 0;
    for (int y = 0; y < app.canvas().height(); ++y) {
        for (int x = 0; x < app.canvas().width(); ++x) {
            if (app.canvas().get(x, y) == colour) {
                ++count;
            }
        }
    }
    return count;
}

static int count_black(const App& app) { return count_colour(app, minipaint::kBlack); }
static int count_white(const App& app) { return count_colour(app, minipaint::kWhite); }

// Window position of a canvas pixel.
static int wx(int canvas_x) { return canvas_x + App::kCanvasLeft; }
static int wy(int canvas_y) { return canvas_y + App::kCanvasTop; }

static void fast_left_drag_leaves_an_unbroken_black_line() {
    App app;
    PixelBuffer buffer;
    app.paint(buffer);

    app.handle(Event::mouse_down(wx(20), wy(30), MouseButton::Left));
    CHECK(app.needs_repaint());
    CHECK(count_black(app) == 1);
    app.paint(buffer);

    // One jump of 300 pixels: every pixel of the diagonal in between must be set.
    app.handle(Event::mouse_move(wx(320), wy(330)));
    CHECK(app.needs_repaint());
    app.handle(Event::mouse_up(wx(320), wy(330), MouseButton::Left));
    CHECK(count_black(app) == 301);
    int missing = 0;
    for (int i = 0; i <= 300; ++i) {
        if (app.canvas().get(20 + i, 30 + i) != minipaint::kBlack) {
            ++missing;
        }
    }
    CHECK(missing == 0);

    app.paint(buffer);
    CHECK(buffer.at(wx(20), wy(30)) == 0xFF000000);
    CHECK(buffer.at(wx(170), wy(180)) == 0xFF000000);
    CHECK(buffer.at(wx(320), wy(330)) == 0xFF000000);
    CHECK(buffer.at(wx(171), wy(180)) == kWhitePixel);
}

static void mouse_draws_only_while_its_button_is_held() {
    App app;
    PixelBuffer buffer;
    app.paint(buffer);

    app.handle(Event::mouse_move(wx(10), wy(10)));
    app.handle(Event::mouse_move(wx(200), wy(100)));
    CHECK(count_black(app) == 0);
    CHECK(!app.needs_repaint());

    app.handle(Event::mouse_down(wx(10), wy(20), MouseButton::Middle));
    app.handle(Event::mouse_move(wx(50), wy(20)));
    app.handle(Event::mouse_up(wx(50), wy(20), MouseButton::Middle));
    CHECK(count_black(app) == 0);
    CHECK(count_white(app) == 640 * 480);
    CHECK(!app.needs_repaint());

    app.handle(Event::mouse_down(wx(10), wy(40), MouseButton::Left));
    app.handle(Event::mouse_move(wx(19), wy(40)));
    // Another button going down or up must not end the stroke.
    app.handle(Event::mouse_down(wx(19), wy(40), MouseButton::Right));
    app.handle(Event::mouse_up(wx(19), wy(40), MouseButton::Right));
    app.handle(Event::mouse_down(wx(19), wy(40), MouseButton::Middle));
    app.handle(Event::mouse_up(wx(19), wy(40), MouseButton::Middle));
    app.handle(Event::mouse_move(wx(29), wy(40)));
    app.handle(Event::mouse_up(wx(29), wy(40), MouseButton::Left));
    CHECK(count_black(app) == 20);

    app.paint(buffer);
    app.handle(Event::mouse_move(wx(300), wy(300)));
    CHECK(count_black(app) == 20);
    CHECK(!app.needs_repaint());
}

static void strokes_start_only_on_the_canvas_but_may_leave_it() {
    App app;
    PixelBuffer buffer;
    app.paint(buffer);

    // Pressed on the grey workspace, then dragged across the canvas: nothing.
    app.handle(Event::mouse_down(700, 300, MouseButton::Left));
    app.handle(Event::mouse_move(wx(100), wy(100)));
    app.handle(Event::mouse_up(wx(100), wy(100), MouseButton::Left));
    app.handle(Event::mouse_down(wx(0) - 1, wy(0), MouseButton::Left));
    app.handle(Event::mouse_up(wx(0) - 1, wy(0), MouseButton::Left));
    CHECK(count_black(app) == 0);
    CHECK(!app.needs_repaint());

    // Pressed on the canvas, dragged off its right edge and back in lower down.
    app.handle(Event::mouse_down(wx(630), wy(50), MouseButton::Left));
    app.handle(Event::mouse_move(wx(660), wy(50)));
    app.handle(Event::mouse_move(wx(660), wy(60)));
    app.handle(Event::mouse_move(wx(630), wy(60)));
    app.handle(Event::mouse_up(wx(630), wy(60), MouseButton::Left));
    CHECK(count_black(app) == 20);
    CHECK(app.canvas().get(639, 50) == minipaint::kBlack);
    CHECK(app.canvas().get(639, 60) == minipaint::kBlack);
    CHECK(app.canvas().get(639, 55) == minipaint::kWhite);

    // The first and the last canvas pixel can both be drawn on.
    app.handle(Event::mouse_down(wx(0), wy(0), MouseButton::Left));
    app.handle(Event::mouse_up(wx(0), wy(0), MouseButton::Left));
    app.handle(Event::mouse_down(wx(639), wy(479), MouseButton::Left));
    app.handle(Event::mouse_up(wx(639), wy(479), MouseButton::Left));
    CHECK(app.canvas().get(0, 0) == minipaint::kBlack);
    CHECK(app.canvas().get(639, 479) == minipaint::kBlack);
    CHECK(count_black(app) == 22);
}

static void stroke_leaving_the_canvas_shows_nothing_outside_it() {
    App app;
    PixelBuffer blank;
    app.paint(blank);

    // From the middle of the canvas to 76 pixels right of it, then on past each of the other edges.
    app.handle(Event::mouse_down(wx(320), wy(240), MouseButton::Left));
    app.handle(Event::mouse_move(wx(716), wy(292)));
    CHECK(count_black(app) == 320);
    CHECK(app.canvas().get(639, 282) == minipaint::kBlack);
    app.handle(Event::mouse_move(wx(300), wy(520)));
    app.handle(Event::mouse_move(wx(-5), wy(100)));
    app.handle(Event::mouse_move(wx(200), wy(-6)));
    app.handle(Event::mouse_up(wx(200), wy(-6), MouseButton::Left));
    CHECK(count_black(app) > 320);

    // Outside the canvas the window looks exactly as it did when blank.
    PixelBuffer buffer;
    app.paint(buffer);
    int changed_outside = 0;
    int black_inside = 0;
    for (int y = 0; y < buffer.height; ++y) {
        for (int x = 0; x < buffer.width; ++x) {
            const bool on_canvas = x >= wx(0) && x < wx(640) && y >= wy(0) && y < wy(480);
            if (!on_canvas && buffer.at(x, y) != blank.at(x, y)) {
                ++changed_outside;
            }
            if (on_canvas && buffer.at(x, y) == 0xFF000000) {
                ++black_inside;
            }
        }
    }
    CHECK(changed_outside == 0);
    CHECK(black_inside == count_black(app));
}

int main() {
    stroke_leaving_the_canvas_shows_nothing_outside_it();
    fast_left_drag_leaves_an_unbroken_black_line();
    mouse_draws_only_while_its_button_is_held();
    strokes_start_only_on_the_canvas_but_may_leave_it();
    first_paint_shows_a_blank_white_canvas();
    repaint_is_needed_only_after_a_change();
    window_smaller_than_the_canvas_is_clipped();
    canvas_is_blended_over_a_checkerboard();
    return check_result();
}
