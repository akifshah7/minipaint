#include "check.h"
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

static const Colour kRed{255, 0, 0, 255};
static const Colour kBlue{0, 0, 255, 255};
static const int kRedSwatch = 5;
static const int kBlueSwatch = 13;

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

static void click(App& app, int x, int y, MouseButton button = MouseButton::Left) {
    app.handle(Event::mouse_down(x, y, button));
    app.handle(Event::mouse_up(x, y, button));
}

static void click_tool(App& app, Tool tool, MouseButton button = MouseButton::Left) {
    click(app, Toolbox::kButtonLeft + Toolbox::kButtonSize / 2, Toolbox::button_top(tool) + Toolbox::kButtonSize / 2,
          button);
}

static void click_style(App& app, ShapeStyle style, MouseButton button = MouseButton::Left) {
    click(app, Toolbox::kButtonLeft + Toolbox::kButtonSize / 2, Toolbox::style_top(style) + Toolbox::kButtonSize / 2,
          button);
}

static void click_swatch(App& app, int index, MouseButton button = MouseButton::Left) {
    click(app, Palette::swatch_left(index) + Palette::kSwatchSize / 2,
          app.palette_top() + Palette::kSwatchTop + Palette::kSwatchSize / 2, button);
}

// Window position of a canvas pixel.
static int wx(int canvas_x) { return canvas_x + App::kCanvasLeft; }
static int wy(int canvas_y) { return canvas_y + App::kCanvasTop; }

static void click_canvas(App& app, int x, int y, MouseButton button = MouseButton::Left) {
    click(app, wx(x), wy(y), button);
}

// A drag between two canvas positions in one jump.
static void drag(App& app, int x0, int y0, int x1, int y1, MouseButton button = MouseButton::Left) {
    app.handle(Event::mouse_down(wx(x0), wy(y0), button));
    app.handle(Event::mouse_move(wx(x1), wy(y1)));
    app.handle(Event::mouse_up(wx(x1), wy(y1), button));
}

static void buttons_are_found_under_the_mouse() {
    const int left = Toolbox::kButtonLeft;
    const int right = left + Toolbox::kButtonSize - 1;
    const int height = 560;
    for (int i = 0; i < Toolbox::kToolCount; ++i) {
        const int top = Toolbox::button_top(Toolbox::tool(i));
        const int bottom = top + Toolbox::kButtonSize - 1;
        CHECK(Toolbox::button_at(left, top, height) == i);
        CHECK(Toolbox::button_at(right, bottom, height) == i);
        CHECK(Toolbox::button_at(left - 1, top, height) == -1);
        CHECK(Toolbox::button_at(right + 1, top, height) == -1);
        CHECK(Toolbox::button_at(left, top - 1, height) == -1);
        CHECK(Toolbox::button_at(left, bottom + 1, height) == -1);

        // A button is only there when the column is tall enough for all of it.
        CHECK(Toolbox::button_at(left, top, bottom + 1) == i);
        CHECK(Toolbox::button_at(left, top, bottom) == -1);
    }
    CHECK(Toolbox::tool(0) == Tool::Pencil);
    CHECK(Toolbox::tool(1) == Tool::Eyedropper);
    CHECK(Toolbox::tool(2) == Tool::Line);
    CHECK(Toolbox::tool(3) == Tool::Rectangle);
    CHECK(Toolbox::tool(4) == Tool::Ellipse);
    CHECK(Toolbox::tool(5) == Tool::Select);
    CHECK(Toolbox::tool(6) == Tool::Fill);
    CHECK(Toolbox::kToolCount == 7);
    CHECK(Toolbox::button_at(left, Toolbox::kFirstButtonTop + Toolbox::kToolCount * Toolbox::kButtonPitch, height) == -1);
    CHECK(Toolbox::button_at(left, 100000, 200000) == -1);
    CHECK(Toolbox::button_at(-3, -3, height) == -1);
}

static int ink_count(Tool tool) {
    int count = 0;
    for (int y = 0; y < Toolbox::kIconSize; ++y) {
        for (int x = 0; x < Toolbox::kIconSize; ++x) {
            if (Toolbox::icon_has_ink(tool, x, y)) {
                ++count;
            }
        }
    }
    return count;
}

static void each_tool_has_its_own_icon() {
    for (int i = 0; i < Toolbox::kToolCount; ++i) {
        CHECK(ink_count(Toolbox::tool(i)) > 20);
        CHECK(ink_count(Toolbox::tool(i)) < 200);
        for (int j = i + 1; j < Toolbox::kToolCount; ++j) {
            int different = 0;
            for (int y = 0; y < Toolbox::kIconSize; ++y) {
                for (int x = 0; x < Toolbox::kIconSize; ++x) {
                    if (Toolbox::icon_has_ink(Toolbox::tool(i), x, y) !=
                        Toolbox::icon_has_ink(Toolbox::tool(j), x, y)) {
                        ++different;
                    }
                }
            }
            CHECK(different > 10);
        }
    }

    CHECK(!Toolbox::icon_has_ink(Tool::Pencil, -1, 0));
    CHECK(!Toolbox::icon_has_ink(Tool::Pencil, 0, Toolbox::kIconSize));
}

// True when the tool's button is painted in full: frame, face of the given colour, and icon.
static bool button_is_painted(const PixelBuffer& buffer, Tool tool, std::uint32_t face) {
    const int left = Toolbox::kButtonLeft;
    const int top = Toolbox::button_top(tool);
    const int size = Toolbox::kButtonSize;
    const int inset = (size - Toolbox::kIconSize) / 2;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            std::uint32_t expected = face;
            if (x == 0 || y == 0 || x == size - 1 || y == size - 1) {
                expected = Toolbox::kFramePixel;
            } else if (Toolbox::icon_has_ink(tool, x - inset, y - inset)) {
                expected = Toolbox::kIconPixel;
            }
            if (buffer.at(left + x, top + y) != expected) {
                return false;
            }
        }
    }
    return true;
}

static void toolbox_is_painted_down_the_left_edge() {
    App app;
    PixelBuffer buffer;
    app.paint(buffer);

    CHECK(buffer.at(0, 0) == Toolbox::kBackgroundPixel);
    CHECK(buffer.at(Toolbox::kWidth - 1, app.palette_top() - 1) == Toolbox::kBackgroundPixel);
    CHECK(buffer.at(Toolbox::kWidth, 0) == App::kWorkspacePixel);
    CHECK(buffer.at(Toolbox::kWidth, app.palette_top() - 1) == App::kWorkspacePixel);
    CHECK(App::kCanvasLeft == Toolbox::kWidth + 8);

    // The pencil is the tool at the start, so its button has the white face.
    CHECK(app.tool() == Tool::Pencil);
    CHECK(button_is_painted(buffer, Tool::Pencil, Toolbox::kSelectedFacePixel));
    CHECK(button_is_painted(buffer, Tool::Eyedropper, Toolbox::kFacePixel));
    CHECK(button_is_painted(buffer, Tool::Line, Toolbox::kFacePixel));
    CHECK(button_is_painted(buffer, Tool::Rectangle, Toolbox::kFacePixel));
    CHECK(button_is_painted(buffer, Tool::Ellipse, Toolbox::kFacePixel));
    CHECK(Toolbox::kSelectedFacePixel != Toolbox::kFacePixel);
}

static void left_click_on_a_button_selects_its_tool() {
    App app;
    PixelBuffer buffer;
    app.paint(buffer);

    click_tool(app, Tool::Eyedropper, MouseButton::Right);
    click_tool(app, Tool::Eyedropper, MouseButton::Middle);
    click_tool(app, Tool::Pencil);
    // Beside and between the buttons.
    click(app, 1, Toolbox::button_top(Tool::Eyedropper) + 5);
    click(app, Toolbox::kButtonLeft + 5, Toolbox::button_top(Tool::Eyedropper) - 2);
    click(app, Toolbox::kButtonLeft + 5, 300);
    CHECK(app.tool() == Tool::Pencil);
    CHECK(!app.needs_repaint());

    click_tool(app, Tool::Eyedropper);
    CHECK(app.tool() == Tool::Eyedropper);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(button_is_painted(buffer, Tool::Pencil, Toolbox::kFacePixel));
    CHECK(button_is_painted(buffer, Tool::Eyedropper, Toolbox::kSelectedFacePixel));
    CHECK(button_is_painted(buffer, Tool::Line, Toolbox::kFacePixel));

    click_tool(app, Tool::Eyedropper);
    CHECK(!app.needs_repaint());

    click_tool(app, Tool::Line);
    CHECK(app.tool() == Tool::Line);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(button_is_painted(buffer, Tool::Pencil, Toolbox::kFacePixel));
    CHECK(button_is_painted(buffer, Tool::Eyedropper, Toolbox::kFacePixel));
    CHECK(button_is_painted(buffer, Tool::Line, Toolbox::kSelectedFacePixel));
    CHECK(button_is_painted(buffer, Tool::Rectangle, Toolbox::kFacePixel));

    click_tool(app, Tool::Rectangle);
    CHECK(app.tool() == Tool::Rectangle);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(button_is_painted(buffer, Tool::Line, Toolbox::kFacePixel));
    CHECK(button_is_painted(buffer, Tool::Rectangle, Toolbox::kSelectedFacePixel));
    CHECK(button_is_painted(buffer, Tool::Ellipse, Toolbox::kFacePixel));

    click_tool(app, Tool::Ellipse);
    CHECK(app.tool() == Tool::Ellipse);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(button_is_painted(buffer, Tool::Rectangle, Toolbox::kFacePixel));
    CHECK(button_is_painted(buffer, Tool::Ellipse, Toolbox::kSelectedFacePixel));

    click_tool(app, Tool::Pencil);
    CHECK(app.tool() == Tool::Pencil);
    CHECK(app.needs_repaint());

    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    CHECK(app.primary_colour() == kBlack);
    CHECK(app.secondary_colour() == kWhite);
}

// True when the style's button is painted in full: frame, face of the given colour, and icon.
static bool style_button_is_painted(const PixelBuffer& buffer, ShapeStyle style, std::uint32_t face) {
    const int left = Toolbox::kButtonLeft;
    const int top = Toolbox::style_top(style);
    const int size = Toolbox::kButtonSize;
    const int inset = (size - Toolbox::kIconSize) / 2;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            std::uint32_t expected = face;
            if (x == 0 || y == 0 || x == size - 1 || y == size - 1) {
                expected = Toolbox::kFramePixel;
            } else if (Toolbox::style_icon_has_ink(style, x - inset, y - inset)) {
                expected = Toolbox::kIconPixel;
            }
            if (buffer.at(left + x, top + y) != expected) {
                return false;
            }
        }
    }
    return true;
}

// True when everything in the toolbox column between the tool buttons and
// the layer button's dividing line, where the style buttons go, is plain
// background.
static bool nothing_where_the_styles_go(const PixelBuffer& buffer, int height) {
    const int tools_end = Toolbox::button_top(Toolbox::tool(Toolbox::kToolCount - 1)) + Toolbox::kButtonSize;
    for (int y = tools_end; y < height && y < Toolbox::kLayerDividerTop; ++y) {
        for (int x = 0; x < Toolbox::kWidth; ++x) {
            if (buffer.at(x, y) != Toolbox::kBackgroundPixel) {
                return false;
            }
        }
    }
    return true;
}

static void style_buttons_are_found_under_the_mouse() {
    const int left = Toolbox::kButtonLeft;
    const int right = left + Toolbox::kButtonSize - 1;
    const int height = 560;
    const int tools_end = Toolbox::button_top(Toolbox::tool(Toolbox::kToolCount - 1)) + Toolbox::kButtonSize;
    // Below the tool buttons, with the dividing line clear of both.
    CHECK(Toolbox::kDividerTop > tools_end);
    CHECK(Toolbox::kFirstStyleTop > Toolbox::kDividerTop + 1);
    CHECK(Toolbox::kStyleCount == 2);
    CHECK(Toolbox::style(0) == ShapeStyle::Outline);
    CHECK(Toolbox::style(1) == ShapeStyle::Filled);
    for (int i = 0; i < Toolbox::kStyleCount; ++i) {
        const int top = Toolbox::style_top(Toolbox::style(i));
        const int bottom = top + Toolbox::kButtonSize - 1;
        CHECK(Toolbox::style_at(left, top, height) == i);
        CHECK(Toolbox::style_at(right, bottom, height) == i);
        CHECK(Toolbox::style_at(left - 1, top, height) == -1);
        CHECK(Toolbox::style_at(right + 1, top, height) == -1);
        CHECK(Toolbox::style_at(left, top - 1, height) == -1);
        CHECK(Toolbox::style_at(left, bottom + 1, height) == -1);
        CHECK(Toolbox::button_at(left, top, height) == -1);
        CHECK(Toolbox::button_at(right, bottom, height) == -1);

        // A button is only there when the column is tall enough for all of it.
        CHECK(Toolbox::style_at(left, top, bottom + 1) == i);
        CHECK(Toolbox::style_at(left, top, bottom) == -1);
    }
    CHECK(Toolbox::style_at(left, Toolbox::kFirstStyleTop + Toolbox::kStyleCount * Toolbox::kButtonPitch, height) == -1);
    CHECK(Toolbox::style_at(left, Toolbox::button_top(Tool::Rectangle), height) == -1);
    CHECK(Toolbox::style_at(left, Toolbox::kDividerTop, height) == -1);
    CHECK(Toolbox::style_at(left, 100000, 200000) == -1);
    CHECK(Toolbox::style_at(-3, -3, height) == -1);

    CHECK(Toolbox::has_styles(Tool::Rectangle));
    CHECK(!Toolbox::has_styles(Tool::Pencil));
    CHECK(!Toolbox::has_styles(Tool::Eyedropper));
    CHECK(!Toolbox::has_styles(Tool::Line));
    CHECK(Toolbox::has_styles(Tool::Ellipse));
}

static void style_icons_tell_outline_from_filled() {
    int outline_ink = 0;
    int filled_ink = 0;
    int outline_only = 0;
    for (int y = 0; y < Toolbox::kIconSize; ++y) {
        for (int x = 0; x < Toolbox::kIconSize; ++x) {
            const bool outline = Toolbox::style_icon_has_ink(ShapeStyle::Outline, x, y);
            const bool filled = Toolbox::style_icon_has_ink(ShapeStyle::Filled, x, y);
            outline_ink += outline;
            filled_ink += filled;
            outline_only += outline && !filled;
        }
    }
    // The filled icon is the outline icon with its middle inked in.
    CHECK(outline_ink > 20);
    CHECK(filled_ink > outline_ink + 20);
    CHECK(filled_ink < 200);
    CHECK(outline_only == 0);
    CHECK(!Toolbox::style_icon_has_ink(ShapeStyle::Outline, 8, 8));
    CHECK(Toolbox::style_icon_has_ink(ShapeStyle::Filled, 8, 8));
    CHECK(!Toolbox::style_icon_has_ink(ShapeStyle::Filled, -1, 0));
    CHECK(!Toolbox::style_icon_has_ink(ShapeStyle::Filled, 0, Toolbox::kIconSize));
}

static void style_buttons_show_only_with_a_tool_that_has_styles() {
    App app;
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(app.shape_style() == ShapeStyle::Outline);
    CHECK(nothing_where_the_styles_go(buffer, app.palette_top()));

    click_tool(app, Tool::Line);
    app.paint(buffer);
    CHECK(nothing_where_the_styles_go(buffer, app.palette_top()));

    click_tool(app, Tool::Ellipse);
    app.paint(buffer);
    CHECK(style_button_is_painted(buffer, ShapeStyle::Outline, Toolbox::kSelectedFacePixel));
    CHECK(style_button_is_painted(buffer, ShapeStyle::Filled, Toolbox::kFacePixel));
    CHECK(buffer.at(Toolbox::kButtonLeft, Toolbox::kDividerTop) == Toolbox::kFramePixel);
    click_tool(app, Tool::Pencil);
    app.paint(buffer);
    CHECK(nothing_where_the_styles_go(buffer, app.palette_top()));

    click_tool(app, Tool::Rectangle);
    app.paint(buffer);
    CHECK(style_button_is_painted(buffer, ShapeStyle::Outline, Toolbox::kSelectedFacePixel));
    CHECK(style_button_is_painted(buffer, ShapeStyle::Filled, Toolbox::kFacePixel));
    // The dividing line is as wide as the buttons, with background above, below and beside it.
    const int divider = Toolbox::kDividerTop;
    CHECK(buffer.at(Toolbox::kButtonLeft, divider) == Toolbox::kFramePixel);
    CHECK(buffer.at(Toolbox::kButtonLeft + Toolbox::kButtonSize - 1, divider) == Toolbox::kFramePixel);
    CHECK(buffer.at(Toolbox::kButtonLeft - 1, divider) == Toolbox::kBackgroundPixel);
    CHECK(buffer.at(Toolbox::kButtonLeft + Toolbox::kButtonSize, divider) == Toolbox::kBackgroundPixel);
    CHECK(buffer.at(Toolbox::kButtonLeft + 5, divider - 1) == Toolbox::kBackgroundPixel);
    CHECK(buffer.at(Toolbox::kButtonLeft + 5, divider + 1) == Toolbox::kBackgroundPixel);
    // The tool buttons are as they were.
    CHECK(button_is_painted(buffer, Tool::Line, Toolbox::kFacePixel));
    CHECK(button_is_painted(buffer, Tool::Rectangle, Toolbox::kSelectedFacePixel));

    // While the eyedropper is borrowed the styles are away, and back after its pick.
    click_tool(app, Tool::Eyedropper);
    app.paint(buffer);
    CHECK(nothing_where_the_styles_go(buffer, app.palette_top()));
    click_canvas(app, 10, 10);
    CHECK(app.tool() == Tool::Rectangle);
    app.paint(buffer);
    CHECK(style_button_is_painted(buffer, ShapeStyle::Outline, Toolbox::kSelectedFacePixel));
}

static void left_click_on_a_style_button_selects_it() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Rectangle);
    app.paint(buffer);

    click_style(app, ShapeStyle::Filled, MouseButton::Right);
    click_style(app, ShapeStyle::Filled, MouseButton::Middle);
    click_style(app, ShapeStyle::Outline);
    // On the dividing line, and beside and between the buttons.
    click(app, Toolbox::kButtonLeft + 5, Toolbox::kDividerTop);
    click(app, 1, Toolbox::style_top(ShapeStyle::Filled) + 5);
    click(app, Toolbox::kButtonLeft + 5, Toolbox::style_top(ShapeStyle::Filled) - 2);
    CHECK(app.shape_style() == ShapeStyle::Outline);
    CHECK(!app.needs_repaint());

    click_style(app, ShapeStyle::Filled);
    CHECK(app.shape_style() == ShapeStyle::Filled);
    CHECK(app.tool() == Tool::Rectangle);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(style_button_is_painted(buffer, ShapeStyle::Outline, Toolbox::kFacePixel));
    CHECK(style_button_is_painted(buffer, ShapeStyle::Filled, Toolbox::kSelectedFacePixel));

    click_style(app, ShapeStyle::Filled);
    CHECK(!app.needs_repaint());

    click_style(app, ShapeStyle::Outline);
    CHECK(app.shape_style() == ShapeStyle::Outline);
    CHECK(app.needs_repaint());

    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
}

static void style_is_kept_while_another_tool_is_in_use() {
    App app;
    PixelBuffer buffer;
    // With no style buttons showing, a click where one would be does nothing.
    click_style(app, ShapeStyle::Filled);
    CHECK(app.shape_style() == ShapeStyle::Outline);

    click_tool(app, Tool::Rectangle);
    click_style(app, ShapeStyle::Filled);
    click_tool(app, Tool::Line);
    app.paint(buffer);
    click_style(app, ShapeStyle::Outline);
    CHECK(app.shape_style() == ShapeStyle::Filled);
    CHECK(!app.needs_repaint());

    click_tool(app, Tool::Rectangle);
    CHECK(app.shape_style() == ShapeStyle::Filled);
    app.paint(buffer);
    CHECK(style_button_is_painted(buffer, ShapeStyle::Outline, Toolbox::kFacePixel));
    CHECK(style_button_is_painted(buffer, ShapeStyle::Filled, Toolbox::kSelectedFacePixel));
}

static void style_is_shared_by_the_rectangle_and_the_ellipse() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Ellipse);
    app.paint(buffer);
    click_style(app, ShapeStyle::Filled);
    CHECK(app.shape_style() == ShapeStyle::Filled);
    CHECK(app.tool() == Tool::Ellipse);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(style_button_is_painted(buffer, ShapeStyle::Outline, Toolbox::kFacePixel));
    CHECK(style_button_is_painted(buffer, ShapeStyle::Filled, Toolbox::kSelectedFacePixel));

    // The rectangle tool finds the style as the ellipse tool left it, and the other way round.
    click_tool(app, Tool::Rectangle);
    CHECK(app.shape_style() == ShapeStyle::Filled);
    app.paint(buffer);
    CHECK(style_button_is_painted(buffer, ShapeStyle::Filled, Toolbox::kSelectedFacePixel));
    click_style(app, ShapeStyle::Outline);
    click_tool(app, Tool::Ellipse);
    CHECK(app.shape_style() == ShapeStyle::Outline);
    app.paint(buffer);
    CHECK(style_button_is_painted(buffer, ShapeStyle::Outline, Toolbox::kSelectedFacePixel));
    CHECK(style_button_is_painted(buffer, ShapeStyle::Filled, Toolbox::kFacePixel));
}

static void style_buttons_that_do_not_fit_are_left_out() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Rectangle);

    // The palette strip starts one row too high for the second style button.
    const int second_bottom = Toolbox::style_top(ShapeStyle::Filled) + Toolbox::kButtonSize;
    app.handle(Event::window_resized(800, second_bottom - 1 + Palette::kHeight));
    app.paint(buffer);
    CHECK(app.palette_top() == second_bottom - 1);
    CHECK(style_button_is_painted(buffer, ShapeStyle::Outline, Toolbox::kSelectedFacePixel));
    CHECK(buffer.at(Toolbox::kButtonLeft, Toolbox::style_top(ShapeStyle::Filled)) == Toolbox::kBackgroundPixel);
    CHECK(buffer.at(Toolbox::kButtonLeft + 14, Toolbox::style_top(ShapeStyle::Filled) + 4) ==
          Toolbox::kBackgroundPixel);
    click_style(app, ShapeStyle::Filled);
    CHECK(app.shape_style() == ShapeStyle::Outline);

    // One row too high for the first one as well: neither is there, and the dividing line goes too.
    const int first_bottom = Toolbox::style_top(ShapeStyle::Outline) + Toolbox::kButtonSize;
    app.handle(Event::window_resized(800, first_bottom - 1 + Palette::kHeight));
    app.paint(buffer);
    CHECK(app.palette_top() == first_bottom - 1);
    CHECK(button_is_painted(buffer, Tool::Rectangle, Toolbox::kSelectedFacePixel));
    CHECK(nothing_where_the_styles_go(buffer, app.palette_top()));
    CHECK(buffer.at(0, app.palette_top()) == Palette::kBackgroundPixel);
}

static void buttons_that_do_not_fit_are_left_out() {
    // The palette strip starts at row 60, which cuts through the second button.
    App app(800, 100);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(app.palette_top() == 60);
    CHECK(button_is_painted(buffer, Tool::Pencil, Toolbox::kSelectedFacePixel));
    CHECK(buffer.at(Toolbox::kButtonLeft, Toolbox::button_top(Tool::Eyedropper)) == Toolbox::kBackgroundPixel);
    CHECK(buffer.at(Toolbox::kButtonLeft + 14, Toolbox::button_top(Tool::Eyedropper) + 14) ==
          Toolbox::kBackgroundPixel);
    CHECK(buffer.at(0, 60) == Palette::kBackgroundPixel);

    click_tool(app, Tool::Eyedropper);
    CHECK(app.tool() == Tool::Pencil);

    // Too short for any button, and for the toolbox itself.
    app.handle(Event::window_resized(800, 20));
    app.paint(buffer);
    CHECK(buffer.pixels.size() == 800u * 20u);
    CHECK(buffer.at(0, 0) == Palette::kBackgroundPixel);
}

static void eyedropper_takes_the_clicked_colour_as_primary() {
    App app;
    PixelBuffer buffer;
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    drag(app, 50, 50, 350, 350, MouseButton::Right);
    CHECK(app.primary_colour() == kBlack);

    click_tool(app, Tool::Eyedropper);
    click_canvas(app, 200, 200);
    CHECK(app.primary_colour() == kBlue);
    CHECK(app.secondary_colour() == kBlue);
    // Picking leaves the picture alone.
    CHECK(count_colour(app.canvas(), kBlue) == 301);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480 - 301);

    // The pencil is back, and draws in the picked colour.
    CHECK(app.tool() == Tool::Pencil);
    drag(app, 50, 300, 150, 300);
    CHECK(count_colour(app.canvas(), kBlue) == 402);
    CHECK(count_colour(app.canvas(), kBlack) == 0);

    app.paint(buffer);
    CHECK(button_is_painted(buffer, Tool::Pencil, Toolbox::kSelectedFacePixel));
    CHECK(buffer.at(Palette::kPrimaryLeft + 3, app.palette_top() + Palette::kPrimaryTop + 3) == 0xFF0000FF);
}

static void eyedropper_with_the_right_button_sets_the_secondary() {
    App app;
    click_swatch(app, kRedSwatch);
    drag(app, 10, 10, 60, 10);
    click_swatch(app, 0);
    CHECK(app.primary_colour() == kBlack);
    CHECK(app.secondary_colour() == kWhite);

    click_tool(app, Tool::Eyedropper);
    click_canvas(app, 30, 10, MouseButton::Right);
    CHECK(app.secondary_colour() == kRed);
    CHECK(app.primary_colour() == kBlack);
    CHECK(app.tool() == Tool::Pencil);
    CHECK(count_colour(app.canvas(), kRed) == 51);

    // The middle button picks nothing and keeps the eyedropper.
    click_tool(app, Tool::Eyedropper);
    click_canvas(app, 300, 300, MouseButton::Middle);
    CHECK(app.secondary_colour() == kRed);
    CHECK(app.primary_colour() == kBlack);
    CHECK(app.tool() == Tool::Eyedropper);
}

static void eyedropper_picks_up_alpha_too() {
    App app;
    const Colour faint{10, 20, 30, 40};
    app.canvas().set(5, 5, faint);
    app.canvas().set(6, 5, kTransparent);

    click_tool(app, Tool::Eyedropper);
    click_canvas(app, 5, 5);
    CHECK(app.primary_colour() == faint);

    click_tool(app, Tool::Eyedropper);
    click_canvas(app, 6, 5, MouseButton::Right);
    CHECK(app.secondary_colour() == kTransparent);
    CHECK(app.canvas().get(5, 5) == faint);
    CHECK(app.canvas().get(6, 5) == kTransparent);
}

static void eyedropper_follows_the_mouse_until_release() {
    App app;
    PixelBuffer buffer;
    click_swatch(app, kRedSwatch);
    drag(app, 100, 10, 100, 60);
    click_swatch(app, kBlueSwatch);
    drag(app, 200, 10, 200, 60);
    click_swatch(app, 0);
    click_tool(app, Tool::Eyedropper);
    app.paint(buffer);

    // Pressed on white, moved onto red, then onto blue, released there.
    app.handle(Event::mouse_down(wx(50), wy(30), MouseButton::Left));
    CHECK(app.primary_colour() == kWhite);
    CHECK(app.tool() == Tool::Eyedropper);
    app.handle(Event::mouse_move(wx(100), wy(30)));
    CHECK(app.primary_colour() == kRed);
    // The other button does nothing meanwhile.
    click(app, wx(200), wy(30), MouseButton::Right);
    CHECK(app.secondary_colour() == kWhite);
    CHECK(app.tool() == Tool::Eyedropper);
    app.handle(Event::mouse_up(wx(200), wy(30), MouseButton::Left));
    CHECK(app.primary_colour() == kBlue);
    CHECK(app.tool() == Tool::Pencil);

    // Off the canvas there is nothing to pick: the last colour found stays.
    click_tool(app, Tool::Eyedropper);
    app.handle(Event::mouse_down(wx(100), wy(30), MouseButton::Left));
    app.handle(Event::mouse_move(wx(700), wy(30)));
    app.handle(Event::mouse_up(wx(700), wy(30), MouseButton::Left));
    CHECK(app.primary_colour() == kRed);
    CHECK(app.tool() == Tool::Pencil);

    CHECK(count_colour(app.canvas(), kRed) == 51);
    CHECK(count_colour(app.canvas(), kBlue) == 51);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480 - 102);
}

static void eyedropper_waits_for_a_click_on_the_canvas() {
    App app;
    PixelBuffer buffer;
    click_tool(app, Tool::Eyedropper);
    app.paint(buffer);

    // The workspace beside the canvas.
    click(app, 750, 300);
    click(app, wx(0) - 1, wy(0));
    CHECK(app.tool() == Tool::Eyedropper);
    CHECK(app.primary_colour() == kBlack);
    CHECK(!app.needs_repaint());

    // A swatch still sets a colour, and the eyedropper stays.
    click_swatch(app, kRedSwatch);
    CHECK(app.primary_colour() == kRed);
    CHECK(app.tool() == Tool::Eyedropper);

    // Picking the colour that is already current still hands back to the pencil.
    app.canvas().set(20, 20, kRed);
    click_canvas(app, 20, 20);
    CHECK(app.primary_colour() == kRed);
    CHECK(app.tool() == Tool::Pencil);
}

static void stroke_dragged_over_the_toolbox_selects_nothing() {
    App app;
    const int button_x = Toolbox::kButtonLeft + 14;
    const int button_y = Toolbox::button_top(Tool::Eyedropper) + 14;
    app.handle(Event::mouse_down(wx(100), wy(button_y - App::kCanvasTop), MouseButton::Left));
    app.handle(Event::mouse_move(button_x, button_y));
    app.handle(Event::mouse_up(button_x, button_y, MouseButton::Left));
    CHECK(app.tool() == Tool::Pencil);
    // Only the part of the stroke on the canvas is drawn: canvas x 0..100.
    CHECK(count_colour(app.canvas(), kBlack) == 101);
}

int main() {
    buttons_are_found_under_the_mouse();
    each_tool_has_its_own_icon();
    toolbox_is_painted_down_the_left_edge();
    left_click_on_a_button_selects_its_tool();
    buttons_that_do_not_fit_are_left_out();
    style_buttons_are_found_under_the_mouse();
    style_icons_tell_outline_from_filled();
    style_buttons_show_only_with_a_tool_that_has_styles();
    style_is_shared_by_the_rectangle_and_the_ellipse();
    left_click_on_a_style_button_selects_it();
    style_is_kept_while_another_tool_is_in_use();
    style_buttons_that_do_not_fit_are_left_out();
    eyedropper_takes_the_clicked_colour_as_primary();
    eyedropper_with_the_right_button_sets_the_secondary();
    eyedropper_picks_up_alpha_too();
    eyedropper_follows_the_mouse_until_release();
    eyedropper_waits_for_a_click_on_the_canvas();
    stroke_dragged_over_the_toolbox_selects_nothing();
    return check_result();
}
