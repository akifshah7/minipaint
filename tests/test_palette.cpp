#include "check.h"
#include "ui/app.h"
#include "ui/palette.h"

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

static const Colour kRed{255, 0, 0, 255};
static const Colour kBlue{0, 0, 255, 255};
static const int kRedSwatch = 5;
static const int kBlueSwatch = 13;
static const int kTransparentSwatch = 16;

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

// Window position of the middle of a swatch, for an app of the default size.
static int swatch_x(int index) { return Palette::swatch_left(index) + Palette::kSwatchSize / 2; }
static int swatch_y(const App& app) { return app.palette_top() + Palette::kSwatchTop + Palette::kSwatchSize / 2; }

static void click(App& app, int x, int y, MouseButton button) {
    app.handle(Event::mouse_down(x, y, button));
    app.handle(Event::mouse_up(x, y, button));
}

static void click_swatch(App& app, int index, MouseButton button = MouseButton::Left) {
    click(app, swatch_x(index), swatch_y(app), button);
}

// A drag between two canvas positions in one jump.
static void drag(App& app, int x0, int y0, int x1, int y1, MouseButton button = MouseButton::Left) {
    app.handle(Event::mouse_down(x0 + App::kCanvasLeft, y0 + App::kCanvasTop, button));
    app.handle(Event::mouse_move(x1 + App::kCanvasLeft, y1 + App::kCanvasTop));
    app.handle(Event::mouse_up(x1 + App::kCanvasLeft, y1 + App::kCanvasTop, button));
}

static void swatch_colours_are_all_different() {
    CHECK(Palette::kSwatchCount == 17);
    CHECK(Palette::colour(0) == kBlack);
    CHECK(Palette::colour(1) == kWhite);
    CHECK(Palette::colour(kRedSwatch) == kRed);
    CHECK(Palette::colour(kBlueSwatch) == kBlue);
    CHECK(Palette::colour(kTransparentSwatch) == kTransparent);

    int same = 0;
    int see_through = 0;
    for (int i = 0; i < Palette::kSwatchCount; ++i) {
        if (Palette::colour(i).a != 255) {
            ++see_through;
        }
        for (int j = i + 1; j < Palette::kSwatchCount; ++j) {
            if (Palette::colour(i) == Palette::colour(j)) {
                ++same;
            }
        }
    }
    CHECK(same == 0);
    CHECK(see_through == 1);
}

static void swatches_are_found_under_the_mouse() {
    const int top = Palette::kSwatchTop;
    const int bottom = top + Palette::kSwatchSize - 1;
    for (int i = 0; i < Palette::kSwatchCount; ++i) {
        const int left = Palette::swatch_left(i);
        const int right = left + Palette::kSwatchSize - 1;
        CHECK(Palette::swatch_at(left, top) == i);
        CHECK(Palette::swatch_at(right, bottom) == i);
        CHECK(Palette::swatch_at(left, top - 1) == -1);
        CHECK(Palette::swatch_at(right, bottom + 1) == -1);
        CHECK(Palette::swatch_at(right + 1, top) == -1);  // the gap to the next one
    }
    CHECK(Palette::swatch_at(Palette::swatch_left(0) - 1, top) == -1);
    CHECK(Palette::swatch_at(Palette::kPrimaryLeft + 5, Palette::kPrimaryTop + 5) == -1);      // the current-colour boxes
    CHECK(Palette::swatch_at(Palette::kSecondaryLeft + 15, Palette::kSecondaryTop + 15) == -1);
    CHECK(Palette::swatch_at(Palette::swatch_left(Palette::kSwatchCount), top) == -1);
    CHECK(Palette::swatch_at(100000, top) == -1);
    CHECK(Palette::swatch_at(-5, top) == -1);
    CHECK(Palette::swatch_at(Palette::swatch_left(3), -1) == -1);
}

static void strip_is_painted_along_the_bottom_of_the_window() {
    App app;
    PixelBuffer buffer;
    app.paint(buffer);
    const int top = app.palette_top();
    CHECK(top == 560);

    CHECK(buffer.at(700, top - 1) == App::kWorkspacePixel);
    CHECK(buffer.at(0, top) == Palette::kBackgroundPixel);
    CHECK(buffer.at(799, 599) == Palette::kBackgroundPixel);

    for (int i = 0; i < Palette::kSwatchCount - 1; ++i) {
        const Colour c = Palette::colour(i);
        const std::uint32_t expected = 0xFF000000u | (c.r << 16) | (c.g << 8) | c.b;
        const int left = Palette::swatch_left(i);
        const int box_top = top + Palette::kSwatchTop;
        CHECK(buffer.at(swatch_x(i), swatch_y(app)) == expected);
        CHECK(buffer.at(left, box_top) == Palette::kFramePixel);
        CHECK(buffer.at(left + 1, box_top + 1) == expected);
        CHECK(buffer.at(left + 22, box_top + 22) == expected);
        CHECK(buffer.at(left + 23, box_top + 23) == Palette::kFramePixel);
        CHECK(buffer.at(left + 24, box_top) == Palette::kBackgroundPixel);
    }

    // The transparent swatch shows the checkerboard.
    const int left = Palette::swatch_left(kTransparentSwatch) + 1;
    const int box_top = top + Palette::kSwatchTop + 1;
    CHECK(buffer.at(left, box_top) == 0xFFFFFFFF);
    CHECK(buffer.at(left + 8, box_top) == 0xFFC0C0C0);
    CHECK(buffer.at(left, box_top + 8) == 0xFFC0C0C0);
    CHECK(buffer.at(left + 8, box_top + 8) == 0xFFFFFFFF);
}

static void strip_follows_the_window_and_is_cut_off_safely() {
    App app;
    PixelBuffer buffer;
    app.handle(Event::window_resized(1000, 700));
    app.paint(buffer);
    CHECK(app.palette_top() == 660);
    CHECK(buffer.at(swatch_x(kRedSwatch), swatch_y(app)) == 0xFFFF0000);
    CHECK(buffer.at(999, 660) == Palette::kBackgroundPixel);

    // Too small for the whole strip in either direction.
    app.handle(Event::window_resized(60, 20));
    app.paint(buffer);
    CHECK(buffer.pixels.size() == 60u * 20u);
    CHECK(app.palette_top() == -20);
    CHECK(buffer.at(0, 0) == Palette::kBackgroundPixel);
    CHECK(buffer.at(59, 5) == 0xFF000000);  // inside the black swatch
    CHECK(buffer.at(59, 19) == Palette::kBackgroundPixel);
}

static void clicked_colour_is_what_the_pencil_draws_with() {
    App app;
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(app.primary_colour() == kBlack);

    click_swatch(app, kRedSwatch);
    CHECK(app.primary_colour() == kRed);
    CHECK(app.needs_repaint());
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);

    drag(app, 20, 30, 320, 330);
    CHECK(count_colour(app.canvas(), kRed) == 301);
    CHECK(count_colour(app.canvas(), kBlack) == 0);

    click_swatch(app, kBlueSwatch);
    drag(app, 20, 400, 119, 400);
    CHECK(count_colour(app.canvas(), kBlue) == 100);
    CHECK(count_colour(app.canvas(), kRed) == 301);

    app.paint(buffer);
    CHECK(buffer.at(170 + App::kCanvasLeft, 180 + App::kCanvasTop) == 0xFFFF0000);
    CHECK(buffer.at(60 + App::kCanvasLeft, 400 + App::kCanvasTop) == 0xFF0000FF);
}

static void current_colour_boxes_show_both_colours() {
    App app;
    PixelBuffer buffer;
    const int top = app.palette_top();
    const int size = Palette::kCurrentSize;
    // A point only the primary box covers, one where it lies over the secondary
    // box, and one only the secondary box covers.
    const int primary_x = Palette::kPrimaryLeft + 3;
    const int primary_y = top + Palette::kPrimaryTop + 3;
    const int overlap_x = Palette::kSecondaryLeft + 3;
    const int overlap_y = top + Palette::kSecondaryTop + 3;
    const int secondary_x = Palette::kSecondaryLeft + size - 4;
    const int secondary_y = top + Palette::kSecondaryTop + size - 4;

    app.paint(buffer);
    CHECK(buffer.at(primary_x, primary_y) == 0xFF000000);
    CHECK(buffer.at(overlap_x, overlap_y) == 0xFF000000);
    CHECK(buffer.at(secondary_x, secondary_y) == 0xFFFFFFFF);

    // Each box has a frame, and the primary's frame is in front too.
    CHECK(buffer.at(Palette::kPrimaryLeft, top + Palette::kPrimaryTop) == Palette::kFramePixel);
    CHECK(buffer.at(Palette::kPrimaryLeft + size - 1, top + Palette::kPrimaryTop + size - 1) == Palette::kFramePixel);
    CHECK(buffer.at(Palette::kSecondaryLeft + size - 1, top + Palette::kSecondaryTop + size - 1) ==
          Palette::kFramePixel);
    CHECK(buffer.at(Palette::kSecondaryLeft + size, top + Palette::kSecondaryTop + size) == Palette::kBackgroundPixel);

    click_swatch(app, kRedSwatch);
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    app.paint(buffer);
    CHECK(buffer.at(primary_x, primary_y) == 0xFFFF0000);
    CHECK(buffer.at(overlap_x, overlap_y) == 0xFFFF0000);
    CHECK(buffer.at(secondary_x, secondary_y) == 0xFF0000FF);

    // Clicking the boxes themselves changes nothing.
    click(app, primary_x, primary_y, MouseButton::Left);
    click(app, primary_x, primary_y, MouseButton::Right);
    click(app, secondary_x, secondary_y, MouseButton::Left);
    click(app, secondary_x, secondary_y, MouseButton::Right);
    CHECK(app.primary_colour() == kRed);
    CHECK(app.secondary_colour() == kBlue);
    CHECK(!app.needs_repaint());
}

static void right_click_sets_the_secondary_colour() {
    App app;
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(app.primary_colour() == kBlack);
    CHECK(app.secondary_colour() == kWhite);

    click_swatch(app, kBlueSwatch, MouseButton::Right);
    CHECK(app.secondary_colour() == kBlue);
    CHECK(app.primary_colour() == kBlack);
    CHECK(app.needs_repaint());

    click_swatch(app, kRedSwatch);
    CHECK(app.primary_colour() == kRed);
    CHECK(app.secondary_colour() == kBlue);

    // Both may be the same colour.
    click_swatch(app, kRedSwatch, MouseButton::Right);
    CHECK(app.primary_colour() == kRed);
    CHECK(app.secondary_colour() == kRed);

    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
}

static void each_button_draws_with_its_own_colour() {
    App app;
    PixelBuffer buffer;
    click_swatch(app, kRedSwatch);
    click_swatch(app, kBlueSwatch, MouseButton::Right);

    drag(app, 20, 30, 320, 330);
    drag(app, 20, 400, 119, 400, MouseButton::Right);
    CHECK(count_colour(app.canvas(), kRed) == 301);
    CHECK(count_colour(app.canvas(), kBlue) == 100);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480 - 401);

    app.paint(buffer);
    CHECK(buffer.at(170 + App::kCanvasLeft, 180 + App::kCanvasTop) == 0xFFFF0000);
    CHECK(buffer.at(60 + App::kCanvasLeft, 400 + App::kCanvasTop) == 0xFF0000FF);

    // A right-button stroke across the red line replaces the pixel where they meet.
    drag(app, 170, 100, 170, 300, MouseButton::Right);
    CHECK(app.canvas().get(170, 180) == kBlue);
    CHECK(count_colour(app.canvas(), kRed) == 300);
    CHECK(count_colour(app.canvas(), kBlue) == 301);
}

static void right_button_starts_out_drawing_white() {
    App app;
    drag(app, 10, 10, 109, 10);
    CHECK(count_colour(app.canvas(), kBlack) == 100);
    drag(app, 50, 5, 50, 15, MouseButton::Right);
    CHECK(app.canvas().get(50, 10) == kWhite);
    CHECK(count_colour(app.canvas(), kBlack) == 99);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480 - 99);
}

static void stroke_belongs_to_the_button_that_started_it() {
    App app;
    PixelBuffer buffer;
    click_swatch(app, kRedSwatch);
    click_swatch(app, kBlueSwatch, MouseButton::Right);

    app.handle(Event::mouse_down(10 + App::kCanvasLeft, 50 + App::kCanvasTop, MouseButton::Right));
    app.handle(Event::mouse_move(19 + App::kCanvasLeft, 50 + App::kCanvasTop));
    // The left button going down and up changes nothing while the right-button stroke is on,
    // on the canvas or on a swatch.
    click(app, 19 + App::kCanvasLeft, 50 + App::kCanvasTop, MouseButton::Left);
    click_swatch(app, 7);
    app.handle(Event::mouse_move(29 + App::kCanvasLeft, 50 + App::kCanvasTop));
    app.handle(Event::mouse_up(29 + App::kCanvasLeft, 50 + App::kCanvasTop, MouseButton::Right));
    CHECK(app.primary_colour() == kRed);
    CHECK(app.secondary_colour() == kBlue);
    CHECK(count_colour(app.canvas(), kBlue) == 20);
    CHECK(count_colour(app.canvas(), kRed) == 0);
    for (int x = 10; x <= 29; ++x) {
        CHECK(app.canvas().get(x, 50) == kBlue);
    }

    app.paint(buffer);
    app.handle(Event::mouse_move(300, 300));
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480 - 20);
    CHECK(!app.needs_repaint());
}

static void transparent_swatch_draws_see_through_pixels() {
    App app;
    PixelBuffer buffer;
    click_swatch(app, kTransparentSwatch);
    CHECK(app.primary_colour() == kTransparent);
    drag(app, 0, 0, 15, 0);
    CHECK(count_colour(app.canvas(), kTransparent) == 16);

    app.paint(buffer);
    CHECK(buffer.at(App::kCanvasLeft + 0, App::kCanvasTop) == 0xFFFFFFFF);
    CHECK(buffer.at(App::kCanvasLeft + 8, App::kCanvasTop) == 0xFFC0C0C0);
}

static void clicks_that_miss_or_repeat_change_nothing() {
    App app;
    PixelBuffer buffer;
    app.paint(buffer);

    click_swatch(app, kRedSwatch, MouseButton::Middle);
    app.handle(Event::mouse_move(swatch_x(kRedSwatch), swatch_y(app)));
    // The gap between two swatches, and the strip above the swatches.
    click(app, Palette::swatch_left(kRedSwatch) - 2, swatch_y(app), MouseButton::Left);
    click(app, Palette::swatch_left(kRedSwatch) - 2, swatch_y(app), MouseButton::Right);
    click(app, swatch_x(kRedSwatch), app.palette_top() + 2, MouseButton::Left);
    click(app, swatch_x(kRedSwatch), app.palette_top() + 2, MouseButton::Right);
    // Black is already the primary colour and white the secondary.
    click_swatch(app, 0);
    click_swatch(app, 1, MouseButton::Right);

    CHECK(app.primary_colour() == kBlack);
    CHECK(app.secondary_colour() == kWhite);
    CHECK(!app.needs_repaint());
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
}

static void strip_and_canvas_do_not_take_each_others_clicks() {
    // A short window: the palette strip lies over canvas rows 252 and below.
    App app(800, 300);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(app.palette_top() == 260);
    CHECK(buffer.at(300, 259) == 0xFFFFFFFF);
    CHECK(buffer.at(700, 260) == Palette::kBackgroundPixel);

    // A press on the strip never starts a stroke on the canvas underneath.
    app.handle(Event::mouse_down(700, 270, MouseButton::Left));
    app.handle(Event::mouse_move(300, 100));
    app.handle(Event::mouse_up(300, 100, MouseButton::Left));
    click_swatch(app, kRedSwatch);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(app.primary_colour() == kRed);

    // A stroke that starts on the canvas keeps going over the strip and picks no colour there.
    app.handle(Event::mouse_down(swatch_x(kBlueSwatch), 100, MouseButton::Left));
    app.handle(Event::mouse_move(swatch_x(kBlueSwatch), swatch_y(app)));
    app.handle(Event::mouse_up(swatch_x(kBlueSwatch), swatch_y(app), MouseButton::Left));
    CHECK(app.primary_colour() == kRed);
    CHECK(count_colour(app.canvas(), kRed) == swatch_y(app) - 100 + 1);

    app.paint(buffer);
    CHECK(buffer.at(swatch_x(kBlueSwatch), 259) == 0xFFFF0000);
    CHECK(buffer.at(swatch_x(kBlueSwatch), swatch_y(app)) == 0xFF0000FF);
}

int main() {
    swatch_colours_are_all_different();
    swatches_are_found_under_the_mouse();
    strip_is_painted_along_the_bottom_of_the_window();
    strip_follows_the_window_and_is_cut_off_safely();
    clicked_colour_is_what_the_pencil_draws_with();
    current_colour_boxes_show_both_colours();
    right_click_sets_the_secondary_colour();
    each_button_draws_with_its_own_colour();
    right_button_starts_out_drawing_white();
    stroke_belongs_to_the_button_that_started_it();
    transparent_swatch_draws_see_through_pixels();
    clicks_that_miss_or_repeat_change_nothing();
    strip_and_canvas_do_not_take_each_others_clicks();
    return check_result();
}
