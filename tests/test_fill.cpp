#include <cstdint>
#include <utility>
#include <vector>

#include "check.h"
#include "core/draw.h"
#include "ui/app.h"
#include "ui/palette.h"
#include "ui/toolbox.h"

using minipaint::App;
using minipaint::Canvas;
using minipaint::Colour;
using minipaint::Event;
using minipaint::flood_fill;
using minipaint::kBlack;
using minipaint::Key;
using minipaint::kTransparent;
using minipaint::kWhite;
using minipaint::MouseButton;
using minipaint::Palette;
using minipaint::PixelBuffer;
using minipaint::ShapeStyle;
using minipaint::Step;
using minipaint::Tool;
using minipaint::Toolbox;

static const Colour kRed{255, 0, 0, 255};
static const Colour kBlue{0, 0, 255, 255};
static const int kRedSwatch = 5;
static const int kBlueSwatch = 13;
static const int kTransparentSwatch = 16;

static const std::uint32_t kWhitePixel = 0xFFFFFFFF;
static const std::uint32_t kRedPixel = 0xFFFF0000;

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

// The one-pixel outline of a box, set straight on the canvas.
static void outline(Canvas& canvas, int left, int top, int right, int bottom, Colour colour) {
    minipaint::walk_rectangle(left, top, right, bottom, [&](int x, int y) { canvas.set(x, y, colour); });
}

// The fill done the slow, obvious way: one pixel at a time, each handing on
// to its four neighbours.
static void fill_pixel_by_pixel(Canvas& canvas, int x, int y, Colour colour) {
    if (!canvas.contains(x, y)) {
        return;
    }
    const Colour old = canvas.get(x, y);
    if (old == colour) {
        return;
    }
    std::vector<std::pair<int, int>> waiting{{x, y}};
    canvas.set(x, y, colour);
    while (!waiting.empty()) {
        const std::pair<int, int> at = waiting.back();
        waiting.pop_back();
        const int next[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
        for (const auto& step : next) {
            const int nx = at.first + step[0];
            const int ny = at.second + step[1];
            if (canvas.contains(nx, ny) && canvas.get(nx, ny) == old) {
                canvas.set(nx, ny, colour);
                waiting.push_back({nx, ny});
            }
        }
    }
}

// Numbers that look random and are the same on every run.
struct Dice {
    std::uint32_t state;
    int below(int limit) {
        state = state * 1664525u + 1013904223u;
        return static_cast<int>((state >> 8) % static_cast<std::uint32_t>(limit));
    }
};

static void a_blank_canvas_is_filled_whole() {
    Canvas canvas(37, 23);
    const Step filled = flood_fill(canvas, 11, 7, kRed);
    CHECK(!filled.empty());
    CHECK(count_colour(canvas, kRed) == 37 * 23);

    // From a corner, and on canvases with a single row, column or pixel.
    Canvas from_corner(37, 23);
    flood_fill(from_corner, 36, 22, kRed);
    CHECK(count_colour(from_corner, kRed) == 37 * 23);
    Canvas row(50, 1);
    flood_fill(row, 20, 0, kRed);
    CHECK(count_colour(row, kRed) == 50);
    Canvas column(1, 50);
    flood_fill(column, 0, 49, kRed);
    CHECK(count_colour(column, kRed) == 50);
    Canvas dot(1, 1);
    flood_fill(dot, 0, 0, kRed);
    CHECK(dot.get(0, 0) == kRed);
}

static void the_fill_stops_at_another_colour() {
    Canvas canvas(60, 40);
    outline(canvas, 10, 10, 30, 25, kBlack);
    const int on_outline = 2 * 21 + 2 * 14;
    const int inside = 19 * 14;

    // Inside the box: only what the outline encloses.
    Canvas in = canvas;
    flood_fill(in, 20, 20, kRed);
    CHECK(count_colour(in, kRed) == inside);
    CHECK(count_colour(in, kBlack) == on_outline);
    CHECK(count_colour(in, kWhite) == 60 * 40 - inside - on_outline);
    CHECK(in.get(11, 11) == kRed);
    CHECK(in.get(29, 24) == kRed);
    CHECK(in.get(9, 9) == kWhite);

    // Outside it: everything but the box.
    Canvas out = canvas;
    flood_fill(out, 0, 0, kRed);
    CHECK(count_colour(out, kRed) == 60 * 40 - inside - on_outline);
    CHECK(count_colour(out, kWhite) == inside);
    CHECK(count_colour(out, kBlack) == on_outline);

    // On the outline: the outline, which is one area, and nothing else.
    Canvas on = canvas;
    flood_fill(on, 10, 17, kRed);
    CHECK(count_colour(on, kRed) == on_outline);
    CHECK(count_colour(on, kWhite) == 60 * 40 - on_outline);
}

static void the_fill_gets_out_through_a_gap_of_one_pixel() {
    Canvas canvas(60, 40);
    outline(canvas, 10, 10, 30, 25, kBlack);
    canvas.set(30, 18, kWhite);
    flood_fill(canvas, 20, 20, kRed);
    CHECK(count_colour(canvas, kWhite) == 0);
    CHECK(count_colour(canvas, kBlack) == 2 * 21 + 2 * 14 - 1);
    CHECK(canvas.get(30, 18) == kRed);
    CHECK(canvas.get(59, 0) == kRed);
}

static void corners_do_not_connect() {
    // A diagonal one pixel wide cuts the canvas in two.
    Canvas canvas(20, 20);
    for (int i = 0; i < 20; ++i) {
        canvas.set(i, i, kBlack);
    }
    flood_fill(canvas, 19, 0, kRed);
    CHECK(count_colour(canvas, kRed) == 190);
    CHECK(count_colour(canvas, kWhite) == 190);
    CHECK(canvas.get(1, 0) == kRed);
    CHECK(canvas.get(0, 1) == kWhite);

    // And the diagonal itself is twenty areas of one pixel each.
    flood_fill(canvas, 5, 5, kBlue);
    CHECK(count_colour(canvas, kBlue) == 1);
    CHECK(count_colour(canvas, kBlack) == 19);

    // A checkerboard: every square is alone.
    Canvas board(8, 8);
    for (int y = 0; y < 8; ++y) {
        for (int x = y % 2; x < 8; x += 2) {
            board.set(x, y, kBlack);
        }
    }
    flood_fill(board, 3, 4, kRed);
    CHECK(count_colour(board, kRed) == 1);
    CHECK(count_colour(board, kWhite) == 31);
    CHECK(count_colour(board, kBlack) == 32);
}

static void all_four_channels_are_compared() {
    // Five columns that differ from white in one channel each, by one.
    Canvas canvas(12, 4);
    const Colour nearly[4] = {{254, 255, 255, 255}, {255, 254, 255, 255}, {255, 255, 254, 255}, {255, 255, 255, 254}};
    for (int i = 0; i < 4; ++i) {
        for (int y = 0; y < 4; ++y) {
            canvas.set(2 + 2 * i, y, nearly[i]);
        }
    }
    flood_fill(canvas, 0, 0, kRed);
    CHECK(count_colour(canvas, kRed) == 2 * 4);
    // Between two of them.
    flood_fill(canvas, 7, 2, kRed);
    CHECK(count_colour(canvas, kRed) == 3 * 4);
    // One of them is its own area.
    flood_fill(canvas, 8, 3, kBlue);
    CHECK(count_colour(canvas, kBlue) == 4);
    CHECK(canvas.get(6, 0) == nearly[2]);

    // Fully transparent is a colour like any other, to fill and to fill with.
    Canvas clear(10, 10);
    outline(clear, 2, 2, 7, 7, kTransparent);
    flood_fill(clear, 4, 4, kTransparent);
    CHECK(count_colour(clear, kTransparent) == 36);
    flood_fill(clear, 2, 2, kBlue);
    CHECK(count_colour(clear, kBlue) == 36);
    CHECK(count_colour(clear, kWhite) == 64);
}

static void filling_with_the_colour_already_there_does_nothing() {
    Canvas canvas(30, 20);
    outline(canvas, 5, 5, 20, 15, kBlack);
    const Canvas before = canvas;
    CHECK(flood_fill(canvas, 1, 1, kWhite).empty());
    CHECK(flood_fill(canvas, 5, 5, kBlack).empty());
    CHECK(same_pixels(canvas, before));
}

static void a_fill_outside_the_canvas_does_nothing() {
    Canvas canvas(30, 20);
    const Canvas before = canvas;
    CHECK(flood_fill(canvas, -1, 5, kRed).empty());
    CHECK(flood_fill(canvas, 5, -1, kRed).empty());
    CHECK(flood_fill(canvas, 30, 5, kRed).empty());
    CHECK(flood_fill(canvas, 5, 20, kRed).empty());
    CHECK(flood_fill(canvas, -100000, 100000, kRed).empty());
    CHECK(same_pixels(canvas, before));
}

static void the_step_takes_the_fill_back_and_does_it_again() {
    Canvas canvas(60, 40);
    outline(canvas, 10, 10, 30, 25, kBlack);
    outline(canvas, 15, 15, 50, 35, kBlue);
    const Canvas before = canvas;

    Step filled = flood_fill(canvas, 40, 30, kRed);
    const Canvas after = canvas;
    CHECK(!same_pixels(after, before));
    CHECK(count_colour(after, kWhite) + count_colour(after, kRed) == count_colour(before, kWhite));

    filled.undo(canvas);
    CHECK(same_pixels(canvas, before));
    filled.redo(canvas);
    CHECK(same_pixels(canvas, after));
    filled.undo(canvas);
    CHECK(same_pixels(canvas, before));
}

// Shapes the fill has to turn back in: it goes down one tooth and must come
// up the next, and round a spiral it changes direction at every corner.
static void the_fill_finds_its_way_round_corners() {
    // A comb: teeth hang from the top and stand on the bottom, in turn, so
    // the white between them is one winding path.
    Canvas comb(41, 21);
    for (int x = 2; x < 41; x += 4) {
        for (int y = 0; y < 18; ++y) {
            comb.set(x, y, kBlack);
        }
    }
    for (int x = 4; x < 41; x += 4) {
        for (int y = 3; y < 21; ++y) {
            comb.set(x, y, kBlack);
        }
    }
    const int white = count_colour(comb, kWhite);
    for (const auto& start : {std::pair<int, int>{0, 0}, {40, 0}, {19, 10}, {3, 19}}) {
        Canvas canvas = comb;
        Canvas expected = comb;
        flood_fill(canvas, start.first, start.second, kRed);
        fill_pixel_by_pixel(expected, start.first, start.second, kRed);
        CHECK(same_pixels(canvas, expected));
        CHECK(count_colour(canvas, kRed) == white);
    }

    // A square spiral, one pixel wide with one pixel between its turns.
    Canvas spiral(31, 31);
    int left = 0;
    int top = 0;
    int right = 30;
    int bottom = 30;
    while (left < right && top < bottom) {
        for (int x = left; x <= right; ++x) spiral.set(x, top, kBlack);
        for (int y = top; y <= bottom; ++y) spiral.set(right, y, kBlack);
        for (int x = left + 2; x <= right; ++x) spiral.set(x, bottom, kBlack);
        for (int y = top + 2; y <= bottom; ++y) spiral.set(left + 2, y, kBlack);
        left += 2;
        top += 2;
        right -= 2;
        bottom -= 2;
    }
    for (const auto& start : {std::pair<int, int>{0, 1}, {15, 15}, {0, 0}, {30, 30}, {1, 30}}) {
        Canvas canvas = spiral;
        Canvas expected = spiral;
        flood_fill(canvas, start.first, start.second, kRed);
        fill_pixel_by_pixel(expected, start.first, start.second, kRed);
        CHECK(same_pixels(canvas, expected));
        CHECK(count_colour(canvas, kRed) > 0);
    }
}

// Canvases of scattered pixels in two to four colours, sparse to dense, each
// filled from a random place and compared with the fill done pixel by pixel.
static void the_fill_matches_one_done_pixel_by_pixel() {
    const Colour colours[4] = {kWhite, kBlack, kBlue, {255, 255, 255, 128}};
    Dice dice{2026};
    int filled_some = 0;
    int filled_most = 0;
    for (int round = 0; round < 3000; ++round) {
        const int width = 1 + dice.below(round % 3 == 0 ? 6 : 48);
        const int height = 1 + dice.below(round % 5 == 0 ? 6 : 32);
        const int colour_count = 2 + dice.below(3);
        // Out of 100 pixels, how many are not the first colour.
        const int other = 3 + dice.below(60);
        Canvas picture(width, height);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                picture.set(x, y, dice.below(100) < other ? colours[1 + dice.below(colour_count - 1)] : colours[0]);
            }
        }
        const int x = dice.below(width);
        const int y = dice.below(height);
        const Colour colour = dice.below(8) == 0 ? colours[dice.below(4)] : kRed;

        Canvas canvas = picture;
        Canvas expected = picture;
        Step filled = flood_fill(canvas, x, y, colour);
        fill_pixel_by_pixel(expected, x, y, colour);
        const bool same = same_pixels(canvas, expected);
        CHECK(same);
        CHECK(filled.empty() == same_pixels(canvas, picture));
        filled.undo(canvas);
        CHECK(same_pixels(canvas, picture));
        filled.redo(canvas);
        CHECK(same_pixels(canvas, expected));
        if (!same) {
            break;
        }
        const int changed = count_colour(expected, kRed);
        filled_some += changed > 1;
        filled_most += 2 * changed > width * height;
    }
    // The rounds were not all trivial.
    CHECK(filled_some > 1500);
    CHECK(filled_most > 300);
}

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

static void click_canvas(App& app, int x, int y, MouseButton button = MouseButton::Left) {
    click(app, wx(x), wy(y), button);
}

// A drag between two canvas positions in one jump.
static void drag(App& app, int x0, int y0, int x1, int y1, MouseButton button = MouseButton::Left) {
    app.handle(Event::mouse_down(wx(x0), wy(y0), button));
    app.handle(Event::mouse_move(wx(x1), wy(y1)));
    app.handle(Event::mouse_up(wx(x1), wy(y1), button));
}

static void press_undo(App& app) { app.handle(Event::key_down(Key::Z, true)); }
static void press_redo(App& app) { app.handle(Event::key_down(Key::Y, true)); }

// A black rectangle outline with corners at canvas 100,100 and 299,249, drawn with the rectangle tool.
static void draw_box(App& app) {
    click_tool(app, Tool::Rectangle);
    drag(app, 100, 100, 299, 249);
}
static const int kBoxOutline = 2 * 200 + 2 * 148;
static const int kBoxInside = 198 * 148;

static void the_bucket_is_the_last_tool_button() {
    App app;
    PixelBuffer buffer;
    CHECK(Toolbox::tool(Toolbox::kToolCount - 1) == Tool::Fill);
    CHECK(!Toolbox::has_styles(Tool::Fill));
    click_tool(app, Tool::Fill);
    CHECK(app.tool() == Tool::Fill);
    CHECK(app.needs_repaint());

    // Its button has the white face, and there are no style buttons under it.
    app.paint(buffer);
    const int top = Toolbox::button_top(Tool::Fill);
    CHECK(buffer.at(Toolbox::kButtonLeft + 1, top + 1) == Toolbox::kSelectedFacePixel);
    CHECK(buffer.at(Toolbox::kButtonLeft + 1, Toolbox::button_top(Tool::Pencil) + 1) == Toolbox::kFacePixel);
    CHECK(buffer.at(Toolbox::kButtonLeft, Toolbox::kDividerTop) == Toolbox::kBackgroundPixel);
    CHECK(buffer.at(Toolbox::kButtonLeft, Toolbox::kFirstStyleTop) == Toolbox::kBackgroundPixel);

    // Choosing it changes nothing in the picture.
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(app.undo_steps() == 0);
}

static void a_click_fills_the_area_under_the_mouse() {
    App app;
    PixelBuffer buffer;
    draw_box(app);
    click_swatch(app, kRedSwatch);
    click_tool(app, Tool::Fill);
    app.paint(buffer);
    CHECK(!app.needs_repaint());

    click_canvas(app, 200, 170);
    CHECK(app.needs_repaint());
    CHECK(count_colour(app.canvas(), kRed) == kBoxInside);
    CHECK(count_colour(app.canvas(), kBlack) == kBoxOutline);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480 - kBoxInside - kBoxOutline);
    CHECK(app.canvas().get(101, 101) == kRed);
    CHECK(app.canvas().get(298, 248) == kRed);
    CHECK(app.tool() == Tool::Fill);

    app.paint(buffer);
    CHECK(buffer.at(wx(200), wy(170)) == kRedPixel);
    CHECK(buffer.at(wx(101), wy(248)) == kRedPixel);
    CHECK(buffer.at(wx(50), wy(50)) == kWhitePixel);

    // The outline is an area too.
    click_swatch(app, kBlueSwatch);
    click_canvas(app, 100, 170);
    CHECK(count_colour(app.canvas(), kBlue) == kBoxOutline);
    CHECK(count_colour(app.canvas(), kBlack) == 0);
    CHECK(count_colour(app.canvas(), kRed) == kBoxInside);
}

static void the_right_button_fills_with_the_secondary_colour() {
    App app;
    draw_box(app);
    click_swatch(app, kRedSwatch);
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    click_tool(app, Tool::Fill);
    click_canvas(app, 200, 170, MouseButton::Right);
    CHECK(count_colour(app.canvas(), kBlue) == kBoxInside);
    click_canvas(app, 10, 10);
    CHECK(count_colour(app.canvas(), kRed) == 640 * 480 - kBoxInside - kBoxOutline);
    CHECK(count_colour(app.canvas(), kWhite) == 0);

    // The middle button does nothing.
    const Canvas before = app.canvas();
    click_canvas(app, 200, 170, MouseButton::Middle);
    CHECK(same_pixels(app.canvas(), before));
}

static void the_fill_is_done_when_the_button_goes_down() {
    App app;
    PixelBuffer buffer;
    draw_box(app);
    click_swatch(app, kRedSwatch);
    click_tool(app, Tool::Fill);
    const std::size_t steps = app.undo_steps();

    app.handle(Event::mouse_down(wx(200), wy(170), MouseButton::Left));
    CHECK(count_colour(app.canvas(), kRed) == kBoxInside);
    CHECK(app.undo_steps() == steps + 1);
    const Canvas filled = app.canvas();
    app.paint(buffer);

    // Dragging out of the box and letting go there fills nothing more, and
    // the other button waits until this one is up.
    app.handle(Event::mouse_move(wx(50), wy(50)));
    app.handle(Event::mouse_down(wx(50), wy(50), MouseButton::Right));
    app.handle(Event::mouse_up(wx(50), wy(50), MouseButton::Right));
    app.handle(Event::mouse_up(wx(50), wy(50), MouseButton::Left));
    CHECK(same_pixels(app.canvas(), filled));
    CHECK(app.undo_steps() == steps + 1);
    CHECK(!app.needs_repaint());

    // After that the next click fills again.
    click_canvas(app, 50, 50);
    CHECK(count_colour(app.canvas(), kWhite) == 0);
    CHECK(app.undo_steps() == steps + 2);
}

static void a_fill_is_one_undo_step() {
    App app;
    draw_box(app);
    const Canvas box = app.canvas();
    click_swatch(app, kRedSwatch);
    click_tool(app, Tool::Fill);
    click_canvas(app, 200, 170);
    const Canvas inside = app.canvas();
    click_swatch(app, kBlueSwatch);
    click_canvas(app, 10, 10);
    const Canvas both = app.canvas();
    CHECK(app.undo_steps() == 3);

    press_undo(app);
    CHECK(same_pixels(app.canvas(), inside));
    press_undo(app);
    CHECK(same_pixels(app.canvas(), box));
    CHECK(app.undo_steps() == 1);
    CHECK(app.redo_steps() == 2);
    press_redo(app);
    CHECK(same_pixels(app.canvas(), inside));
    press_redo(app);
    CHECK(same_pixels(app.canvas(), both));
    CHECK(app.redo_steps() == 0);

    // A new fill after an undo discards what could be redone.
    press_undo(app);
    click_canvas(app, 400, 400);
    CHECK(app.redo_steps() == 0);
    CHECK(app.undo_steps() == 3);
    press_undo(app);
    press_undo(app);
    press_undo(app);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
}

static void a_fill_that_changes_nothing_is_not_a_step() {
    App app;
    PixelBuffer buffer;
    draw_box(app);
    click_tool(app, Tool::Fill);
    click_canvas(app, 200, 170);
    press_undo(app);
    CHECK(app.undo_steps() == 1);
    CHECK(app.redo_steps() == 1);
    app.paint(buffer);
    const Canvas before = app.canvas();

    // Black on the black outline, and white on white with the right button.
    click_canvas(app, 100, 100);
    click_canvas(app, 200, 170, MouseButton::Right);
    CHECK(same_pixels(app.canvas(), before));
    CHECK(app.undo_steps() == 1);
    CHECK(app.redo_steps() == 1);
    CHECK(!app.needs_repaint());
}

static void a_click_beside_the_canvas_fills_nothing() {
    App app;
    click_swatch(app, kRedSwatch);
    click_tool(app, Tool::Fill);
    click_canvas(app, 640, 100);
    click_canvas(app, 100, 480);
    click_canvas(app, -3, 100);
    click(app, wx(700), wy(100));
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(app.undo_steps() == 0);

    // The last pixel of the canvas is on it.
    click_canvas(app, 639, 479);
    CHECK(count_colour(app.canvas(), kRed) == 640 * 480);
}

static void a_transparent_fill_shows_the_checkerboard() {
    App app;
    PixelBuffer buffer;
    draw_box(app);
    click_swatch(app, kTransparentSwatch);
    click_tool(app, Tool::Fill);
    click_canvas(app, 200, 170);
    CHECK(count_colour(app.canvas(), kTransparent) == kBoxInside);
    app.paint(buffer);
    CHECK(buffer.at(wx(200), wy(170)) == minipaint::shown_pixel(kTransparent, 200, 170));
    CHECK(buffer.at(wx(208), wy(170)) == minipaint::shown_pixel(kTransparent, 208, 170));
    CHECK(buffer.at(wx(200), wy(170)) != buffer.at(wx(208), wy(170)));

    // And the transparent area can be filled again.
    click_swatch(app, kRedSwatch);
    click_canvas(app, 250, 200);
    CHECK(count_colour(app.canvas(), kRed) == kBoxInside);
    CHECK(count_colour(app.canvas(), kTransparent) == 0);
}

static void the_eyedropper_hands_back_to_the_bucket() {
    App app;
    click_swatch(app, kBlueSwatch);
    draw_box(app);
    click_swatch(app, kRedSwatch);
    click_tool(app, Tool::Fill);
    click_tool(app, Tool::Eyedropper);
    click_canvas(app, 100, 100);
    CHECK(app.primary_colour() == kBlue);
    CHECK(app.tool() == Tool::Fill);
    click_canvas(app, 200, 170);
    CHECK(count_colour(app.canvas(), kBlue) == kBoxInside + kBoxOutline);
}

static void choosing_the_bucket_puts_a_moved_selection_down_first() {
    App app;
    draw_box(app);
    // Move the box's top-left corner piece away; it floats until the bucket is chosen.
    click_tool(app, Tool::Select);
    drag(app, 90, 90, 139, 139);
    drag(app, 100, 100, 400, 300);
    CHECK(app.selection().floating());
    click_swatch(app, kRedSwatch);
    click_tool(app, Tool::Fill);
    CHECK(!app.selection().active());
    CHECK(app.canvas().get(410, 300) == kBlack);
    CHECK(app.canvas().get(110, 100) == kWhite);

    // The box now has a gap where its corner was, so a fill inside gets out,
    // and it stops at the corner piece where that was put down.
    click_canvas(app, 200, 170);
    CHECK(app.canvas().get(200, 170) == kRed);
    CHECK(app.canvas().get(10, 10) == kRed);
    CHECK(app.canvas().get(110, 100) == kRed);
    CHECK(app.canvas().get(410, 300) == kBlack);
    CHECK(count_colour(app.canvas(), kWhite) == 0);
    CHECK(count_colour(app.canvas(), kBlack) == kBoxOutline);
}

int main() {
    a_blank_canvas_is_filled_whole();
    the_fill_stops_at_another_colour();
    the_fill_gets_out_through_a_gap_of_one_pixel();
    corners_do_not_connect();
    all_four_channels_are_compared();
    filling_with_the_colour_already_there_does_nothing();
    a_fill_outside_the_canvas_does_nothing();
    the_step_takes_the_fill_back_and_does_it_again();
    the_fill_finds_its_way_round_corners();
    the_fill_matches_one_done_pixel_by_pixel();
    the_bucket_is_the_last_tool_button();
    a_click_fills_the_area_under_the_mouse();
    the_right_button_fills_with_the_secondary_colour();
    the_fill_is_done_when_the_button_goes_down();
    a_fill_is_one_undo_step();
    a_fill_that_changes_nothing_is_not_a_step();
    a_click_beside_the_canvas_fills_nothing();
    a_transparent_fill_shows_the_checkerboard();
    the_eyedropper_hands_back_to_the_bucket();
    choosing_the_bucket_puts_a_moved_selection_down_first();
    return check_result();
}
