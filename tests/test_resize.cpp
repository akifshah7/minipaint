#include "check.h"
#include "ui/app.h"
#include "ui/palette.h"
#include "ui/resize.h"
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
using minipaint::ResizeHandle;
using minipaint::Tool;
using minipaint::Toolbox;

static const Colour kBlue{0, 0, 255, 255};
static const int kBlueSwatch = 13;
static const int kTransparentSwatch = 16;
static const std::uint32_t kWhitePixel = 0xFFFFFFFF;
static const std::uint32_t kBlackPixel = 0xFF000000;
static const std::uint32_t kGrey = App::kWorkspacePixel;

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

// Window position of a canvas pixel.
static int wx(int canvas_x) { return canvas_x + App::kCanvasLeft; }
static int wy(int canvas_y) { return canvas_y + App::kCanvasTop; }

// A spot on the resize handle of a canvas of the given size.
static int handle_x(int canvas_width) { return wx(canvas_width) + 3; }
static int handle_y(int canvas_height) { return wy(canvas_height) + 3; }

static void click(App& app, int x, int y, MouseButton button = MouseButton::Left) {
    app.handle(Event::mouse_down(x, y, button));
    app.handle(Event::mouse_up(x, y, button));
}

static void click_swatch(App& app, int index, MouseButton button = MouseButton::Left) {
    click(app, Palette::swatch_left(index) + Palette::kSwatchSize / 2,
          app.palette_top() + Palette::kSwatchTop + Palette::kSwatchSize / 2, button);
}

// A pencil drag between two canvas positions in one jump.
static void draw(App& app, int x0, int y0, int x1, int y1, MouseButton button = MouseButton::Left) {
    app.handle(Event::mouse_down(wx(x0), wy(y0), button));
    app.handle(Event::mouse_move(wx(x1), wy(y1)));
    app.handle(Event::mouse_up(wx(x1), wy(y1), button));
}

// Drags the resize handle until the canvas is the given size.
static void resize_to(App& app, int width, int height) {
    const int from_width = app.canvas().width();
    const int from_height = app.canvas().height();
    app.handle(Event::mouse_down(handle_x(from_width), handle_y(from_height), MouseButton::Left));
    app.handle(Event::mouse_move(handle_x(width), handle_y(height)));
    app.handle(Event::mouse_up(handle_x(width), handle_y(height), MouseButton::Left));
}

// True when the handle is painted in full with its top-left pixel at the given window position.
static bool handle_is_painted_at(const PixelBuffer& buffer, int left, int top) {
    for (int y = 0; y < ResizeHandle::kSize; ++y) {
        for (int x = 0; x < ResizeHandle::kSize; ++x) {
            const bool frame = x == 0 || y == 0 || x == ResizeHandle::kSize - 1 || y == ResizeHandle::kSize - 1;
            if (buffer.at(left + x, top + y) != (frame ? ResizeHandle::kFramePixel : ResizeHandle::kFacePixel)) {
                return false;
            }
        }
    }
    return true;
}

static void handle_sits_just_outside_the_bottom_right_corner() {
    App app;
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(ResizeHandle::kSize == 8);
    CHECK(handle_is_painted_at(buffer, wx(640), wy(480)));
    // It covers no canvas pixel and nothing else is near it.
    CHECK(buffer.at(wx(639), wy(479)) == kWhitePixel);
    CHECK(buffer.at(wx(639), wy(480)) == kGrey);
    CHECK(buffer.at(wx(640), wy(479)) == kGrey);
    CHECK(buffer.at(wx(648), wy(480)) == kGrey);
    CHECK(buffer.at(wx(640), wy(488)) == kGrey);

    CHECK(ResizeHandle::contains(100, 200, 100, 200));
    CHECK(ResizeHandle::contains(100, 200, 107, 207));
    CHECK(!ResizeHandle::contains(100, 200, 99, 200));
    CHECK(!ResizeHandle::contains(100, 200, 100, 199));
    CHECK(!ResizeHandle::contains(100, 200, 108, 200));
    CHECK(!ResizeHandle::contains(100, 200, 100, 208));
}

static void dragging_the_handle_out_makes_the_canvas_bigger() {
    App app;
    PixelBuffer buffer;
    draw(app, 10, 10, 630, 470);
    const int black = count_colour(app.canvas(), kBlack);
    CHECK(black == 621);

    resize_to(app, 700, 520);
    CHECK(app.canvas().width() == 700);
    CHECK(app.canvas().height() == 520);
    CHECK(!app.resizing());
    CHECK(app.needs_repaint());

    // The picture is kept, and all the new area is white.
    CHECK(count_colour(app.canvas(), kBlack) == black);
    CHECK(app.canvas().get(10, 10) == kBlack);
    CHECK(app.canvas().get(630, 470) == kBlack);
    CHECK(count_colour(app.canvas(), kWhite) == 700 * 520 - black);

    // The window shows the bigger canvas with the handle at its new corner.
    app.paint(buffer);
    int wrong = 0;
    for (int y = 0; y < app.palette_top(); ++y) {
        for (int x = Toolbox::kWidth; x < buffer.width; ++x) {
            const bool on_canvas = x >= wx(0) && x < wx(700) && y >= wy(0) && y < wy(520);
            const bool on_handle = x >= wx(700) && x < wx(708) && y >= wy(520) && y < wy(528);
            if (on_handle) {
                continue;
            }
            const std::uint32_t pixel = buffer.at(x, y);
            if (on_canvas ? (pixel != kWhitePixel && pixel != kBlackPixel) : pixel != kGrey) {
                ++wrong;
            }
        }
    }
    CHECK(wrong == 0);
    CHECK(handle_is_painted_at(buffer, wx(700), wy(520)));

    // The new area can be drawn on.
    draw(app, 650, 490, 690, 510);
    CHECK(count_colour(app.canvas(), kBlack) == black + 41);
    CHECK(app.canvas().get(690, 510) == kBlack);
}

static void canvas_keeps_its_size_until_the_button_is_released() {
    App app;
    PixelBuffer blank;
    PixelBuffer buffer;
    app.paint(blank);

    app.handle(Event::mouse_down(handle_x(640), handle_y(480), MouseButton::Left));
    CHECK(app.resizing());
    CHECK(app.resize_width() == 640);
    CHECK(app.resize_height() == 480);
    CHECK(app.needs_repaint());
    app.paint(buffer);

    app.handle(Event::mouse_move(handle_x(700), handle_y(520)));
    CHECK(app.resizing());
    CHECK(app.resize_width() == 700);
    CHECK(app.resize_height() == 520);
    CHECK(app.canvas().width() == 640);
    CHECK(app.canvas().height() == 480);
    CHECK(app.needs_repaint());

    // Meanwhile a dotted outline shows the size to come, and nothing else changes.
    app.paint(buffer);
    int off_outline_changed = 0;
    int outline_wrong = 0;
    int outline_black = 0;
    int outline_white = 0;
    for (int y = 0; y < buffer.height; ++y) {
        for (int x = 0; x < buffer.width; ++x) {
            const bool inside = x >= wx(0) && x <= wx(699) && y >= wy(0) && y <= wy(519);
            const bool on_outline = inside && (x == wx(0) || x == wx(699) || y == wy(0) || y == wy(519));
            if (!on_outline) {
                if (buffer.at(x, y) != blank.at(x, y)) {
                    ++off_outline_changed;
                }
                continue;
            }
            if (buffer.at(x, y) != ResizeHandle::outline_pixel(x, y)) {
                ++outline_wrong;
            }
            if (buffer.at(x, y) == kBlackPixel) {
                ++outline_black;
            } else if (buffer.at(x, y) == kWhitePixel) {
                ++outline_white;
            }
        }
    }
    CHECK(off_outline_changed == 0);
    CHECK(outline_wrong == 0);
    // Dots of both colours, in roughly equal numbers, along 2436 outline pixels.
    CHECK(outline_black + outline_white == 2 * 700 + 2 * 520 - 4);
    CHECK(outline_black > 1000);
    CHECK(outline_white > 1000);

    // A move that changes nothing asks for no repaint.
    app.handle(Event::mouse_move(handle_x(700), handle_y(520)));
    CHECK(!app.needs_repaint());

    app.handle(Event::mouse_up(handle_x(700), handle_y(520), MouseButton::Left));
    CHECK(!app.resizing());
    CHECK(app.canvas().width() == 700);
    CHECK(app.canvas().height() == 520);

    // The outline is gone once the drag ends.
    app.paint(buffer);
    CHECK(buffer.at(wx(699), wy(100)) == kWhitePixel);
    CHECK(buffer.at(wx(350), wy(519)) == kWhitePixel);
    CHECK(buffer.at(wx(351), wy(519)) == kWhitePixel);
    CHECK(buffer.at(wx(0), wy(100)) == kWhitePixel);
    CHECK(buffer.at(wx(0), wy(101)) == kWhitePixel);
}

static void handle_can_be_grabbed_anywhere_on_it_without_a_jump() {
    const int grabs[][2] = {{0, 0}, {7, 7}, {0, 7}, {5, 2}};
    for (const auto& grab : grabs) {
        App app;
        // Pressed and released on the same spot: the size must not change.
        click(app, wx(640) + grab[0], wy(480) + grab[1]);
        CHECK(app.canvas().width() == 640);
        CHECK(app.canvas().height() == 480);

        // Moved by 25 across and 13 up: so does the corner.
        app.handle(Event::mouse_down(wx(640) + grab[0], wy(480) + grab[1], MouseButton::Left));
        app.handle(Event::mouse_up(wx(640) + grab[0] + 25, wy(480) + grab[1] - 13, MouseButton::Left));
        CHECK(app.canvas().width() == 665);
        CHECK(app.canvas().height() == 467);
    }

    // One pixel off the handle on each side is not a grab.
    App app;
    const int misses[][2] = {{-1, 3}, {3, -1}, {8, 3}, {3, 8}};
    for (const auto& miss : misses) {
        app.handle(Event::mouse_down(wx(640) + miss[0], wy(480) + miss[1], MouseButton::Left));
        CHECK(!app.resizing());
        app.handle(Event::mouse_move(wx(300), wy(300)));
        app.handle(Event::mouse_up(wx(300), wy(300), MouseButton::Left));
    }
    CHECK(app.canvas().width() == 640);
    CHECK(app.canvas().height() == 480);
}

static void dragging_the_handle_in_crops_the_picture() {
    App app;
    draw(app, 10, 10, 109, 10);
    draw(app, 400, 300, 499, 300);
    CHECK(count_colour(app.canvas(), kBlack) == 200);

    resize_to(app, 300, 200);
    CHECK(app.canvas().width() == 300);
    CHECK(app.canvas().height() == 200);
    CHECK(count_colour(app.canvas(), kBlack) == 100);
    CHECK(app.canvas().get(60, 10) == kBlack);

    // Cropped pixels are gone for good: growing again brings in plain new area.
    resize_to(app, 640, 480);
    CHECK(app.canvas().width() == 640);
    CHECK(app.canvas().height() == 480);
    CHECK(count_colour(app.canvas(), kBlack) == 100);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480 - 100);

    // Wider and shorter in one drag.
    resize_to(app, 700, 100);
    CHECK(app.canvas().width() == 700);
    CHECK(app.canvas().height() == 100);
    CHECK(count_colour(app.canvas(), kBlack) == 100);
}

static void new_area_takes_the_secondary_colour() {
    App app;
    PixelBuffer buffer;
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    resize_to(app, 700, 520);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(count_colour(app.canvas(), kBlue) == 700 * 520 - 640 * 480);
    CHECK(app.canvas().get(639, 479) == kWhite);
    CHECK(app.canvas().get(640, 0) == kBlue);
    CHECK(app.canvas().get(0, 480) == kBlue);
    CHECK(app.canvas().get(699, 519) == kBlue);

    // With the transparent swatch as secondary, the new area is see-through.
    click_swatch(app, kTransparentSwatch, MouseButton::Right);
    resize_to(app, 720, 520);
    CHECK(count_colour(app.canvas(), kTransparent) == 20 * 520);
    app.paint(buffer);
    CHECK(buffer.at(wx(700), wy(0)) == 0xFFC0C0C0);  // canvas 700,0 is on a dark checkerboard square
    CHECK(buffer.at(wx(704), wy(0)) == 0xFFFFFFFF);
}

static void drag_stops_at_the_size_limits() {
    App app;
    draw(app, 0, 0, 0, 0);

    app.handle(Event::mouse_down(handle_x(640), handle_y(480), MouseButton::Left));
    app.handle(Event::mouse_move(1000000, handle_y(480)));
    CHECK(app.resize_width() == 8192);
    CHECK(app.resize_height() == 480);
    app.handle(Event::mouse_move(1000000, 1000000));
    CHECK(app.resize_width() == 8192);
    CHECK(app.resize_height() == 8192);
    app.handle(Event::mouse_move(-500, -500));
    CHECK(app.resize_width() == 1);
    CHECK(app.resize_height() == 1);
    app.handle(Event::mouse_up(1000000, handle_y(10), MouseButton::Left));
    CHECK(app.canvas().width() == 8192);
    CHECK(app.canvas().height() == 10);
    CHECK(app.canvas().get(0, 0) == kBlack);
    CHECK(app.canvas().get(8191, 9) == kWhite);

    // The window shows what fits of it, and the handle is out of sight.
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(buffer.pixels.size() == 800u * 600u);
    CHECK(buffer.at(799, wy(9)) == kWhitePixel);
    CHECK(buffer.at(799, wy(10)) == kGrey);
}

static void drag_to_the_smallest_canvas() {
    App app;
    PixelBuffer buffer;
    resize_to(app, -40, -40);
    CHECK(app.canvas().width() == 1);
    CHECK(app.canvas().height() == 1);
    app.paint(buffer);
    CHECK(buffer.at(wx(0), wy(0)) == kWhitePixel);
    CHECK(handle_is_painted_at(buffer, wx(1), wy(1)));

    // It can still be grabbed and dragged back out.
    resize_to(app, 50, 40);
    CHECK(app.canvas().width() == 50);
    CHECK(app.canvas().height() == 40);
}

static void only_a_left_press_on_the_handle_resizes() {
    App app;
    PixelBuffer buffer;
    app.paint(buffer);

    const MouseButton others[] = {MouseButton::Right, MouseButton::Middle};
    for (const MouseButton button : others) {
        app.handle(Event::mouse_down(handle_x(640), handle_y(480), button));
        CHECK(!app.resizing());
        app.handle(Event::mouse_move(handle_x(700), handle_y(520)));
        app.handle(Event::mouse_up(handle_x(700), handle_y(520), button));
    }
    CHECK(app.canvas().width() == 640);
    CHECK(app.canvas().height() == 480);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(!app.needs_repaint());

    // During a resize the other buttons do nothing, and neither do the toolbox and the palette.
    app.handle(Event::mouse_down(handle_x(640), handle_y(480), MouseButton::Left));
    click(app, handle_x(700), handle_y(520), MouseButton::Right);
    click(app, wx(100), wy(100), MouseButton::Right);
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    CHECK(app.resizing());
    app.handle(Event::mouse_up(handle_x(660), handle_y(500), MouseButton::Left));
    CHECK(app.canvas().width() == 660);
    CHECK(app.canvas().height() == 500);
    CHECK(app.secondary_colour() == kWhite);
    CHECK(count_colour(app.canvas(), kWhite) == 660 * 500);
}

static void handle_and_tools_do_not_take_each_others_presses() {
    App app;

    // A press on the handle draws nothing, whichever tool is current.
    click(app, handle_x(640), handle_y(480));
    click(app, Toolbox::kButtonLeft + 14, Toolbox::button_top(Tool::Eyedropper) + 14);
    CHECK(app.tool() == Tool::Eyedropper);
    resize_to(app, 650, 480);
    CHECK(app.tool() == Tool::Eyedropper);
    CHECK(app.primary_colour() == kBlack);
    CHECK(app.canvas().width() == 650);
    CHECK(count_colour(app.canvas(), kWhite) == 650 * 480);
    click(app, Toolbox::kButtonLeft + 14, Toolbox::button_top(Tool::Pencil) + 14);

    // A stroke that passes over the handle goes on as a stroke.
    app.handle(Event::mouse_down(wx(600), wy(470), MouseButton::Left));
    app.handle(Event::mouse_move(handle_x(650), handle_y(480)));
    CHECK(!app.resizing());
    app.handle(Event::mouse_up(handle_x(650), handle_y(480), MouseButton::Left));
    CHECK(app.canvas().width() == 650);
    CHECK(app.canvas().height() == 480);
    CHECK(count_colour(app.canvas(), kBlack) > 0);
}

static void handle_under_the_palette_cannot_be_grabbed() {
    // A short window: the palette strip covers the canvas's bottom edge and the handle.
    App app(800, 300);
    PixelBuffer buffer;
    app.paint(buffer);
    app.handle(Event::mouse_down(handle_x(640), handle_y(480), MouseButton::Left));
    CHECK(!app.resizing());
    app.handle(Event::mouse_up(handle_x(700), handle_y(520), MouseButton::Left));
    CHECK(app.canvas().width() == 640);
    CHECK(app.canvas().height() == 480);
    CHECK(buffer.at(handle_x(640), 299) == Palette::kBackgroundPixel);
}

int main() {
    handle_sits_just_outside_the_bottom_right_corner();
    dragging_the_handle_out_makes_the_canvas_bigger();
    canvas_keeps_its_size_until_the_button_is_released();
    handle_can_be_grabbed_anywhere_on_it_without_a_jump();
    dragging_the_handle_in_crops_the_picture();
    new_area_takes_the_secondary_colour();
    drag_stops_at_the_size_limits();
    drag_to_the_smallest_canvas();
    only_a_left_press_on_the_handle_resizes();
    handle_and_tools_do_not_take_each_others_presses();
    handle_under_the_palette_cannot_be_grabbed();
    return check_result();
}
