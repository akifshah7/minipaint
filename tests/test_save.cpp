// Saving from the app: Ctrl+S writes the picture, as it is seen, to the PNG
// file the app was given.
//
//   test_save <work folder>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.h"
#include "core/canvas.h"
#include "core/colour.h"
#include "core/layers.h"
#include "core/png.h"
#include "ui/app.h"
#include "ui/palette.h"
#include "ui/toolbox.h"

using minipaint::App;
using minipaint::Canvas;
using minipaint::Colour;
using minipaint::encode_png;
using minipaint::Event;
using minipaint::kBlack;
using minipaint::Key;
using minipaint::kTransparent;
using minipaint::kWhite;
using minipaint::LayerButton;
using minipaint::Layers;
using minipaint::load_png;
using minipaint::MouseButton;
using minipaint::over;
using minipaint::Palette;
using minipaint::PixelBuffer;
using minipaint::save_png;
using minipaint::ShapeStyle;
using minipaint::Tool;
using minipaint::Toolbox;

using Bytes = std::vector<std::uint8_t>;

static const Colour kRed{255, 0, 0, 255};
static const Colour kBlue{0, 0, 255, 255};
static const int kRedSwatch = 5;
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

static void click_layer_button(App& app, LayerButton button) {
    click(app, Toolbox::kButtonLeft + Toolbox::kButtonSize / 2,
          Toolbox::layer_button_top(button) + Toolbox::kButtonSize / 2);
}

// A click on the mark of the layer at a place, the top layer's being place 0.
static void click_layer_mark(App& app, int place, MouseButton button = MouseButton::Left) {
    click(app, Toolbox::kButtonLeft + Toolbox::kButtonSize / 2,
          Toolbox::layer_mark_top(place) + Toolbox::kLayerMarkHeight / 2, button);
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

static void ctrl(App& app, Key key) {
    app.handle(Event::key_down(key, true));
}

// A solid block in the primary colour on the layer the tools draw on.
static void draw_block(App& app, int left, int top, int right, int bottom) {
    click_tool(app, Tool::Rectangle);
    click(app, Toolbox::kButtonLeft + Toolbox::kButtonSize / 2,
          Toolbox::style_top(ShapeStyle::Filled) + Toolbox::kButtonSize / 2);
    drag(app, left, top, right, bottom);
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

static Bytes read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return Bytes(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// The picture in a PNG file. A file that cannot be read gives a 1 x 1 canvas
// and a failed check.
static Canvas picture_in(const std::filesystem::path& path) {
    Canvas canvas(1, 1);
    std::string error;
    CHECK(load_png(path.string(), canvas, error));
    return canvas;
}

static void flattened_is_what_is_shown() {
    Layers layers(40, 30);
    for (int y = 0; y < 30; ++y) {
        for (int x = 0; x < 40; ++x) {
            layers.layer(0).set(x, y, Colour{static_cast<std::uint8_t>(x * 6), static_cast<std::uint8_t>(y * 8), 90,
                                             static_cast<std::uint8_t>(x < 10 ? 0 : x < 20 ? 128 : 255)});
        }
    }
    const auto same_as_shown = [&] {
        const Canvas flat = layers.flattened();
        if (flat.width() != 40 || flat.height() != 30) {
            return false;
        }
        for (int y = 0; y < 30; ++y) {
            for (int x = 0; x < 40; ++x) {
                if (flat.get(x, y) != layers.shown(x, y)) {
                    return false;
                }
            }
        }
        return true;
    };

    // One layer is itself, see-through and half see-through pixels included.
    CHECK(same_pixels(layers.flattened(), layers.layer(0)));

    // Two more over it: opaque, half see-through and see-through in stripes.
    layers.add();
    layers.add();
    for (int y = 0; y < 30; ++y) {
        for (int x = 0; x < 40; ++x) {
            if (y % 6 < 2) {
                layers.layer(1).set(x, y, Colour{200, 10, 10, static_cast<std::uint8_t>(y % 6 == 0 ? 255 : 100)});
            }
            if (x % 5 == 0) {
                layers.layer(2).set(x, y, Colour{10, 10, 200, static_cast<std::uint8_t>(x % 10 == 0 ? 255 : 60)});
            }
        }
    }
    CHECK(same_as_shown());
    CHECK(layers.flattened().get(0, 3) == (Colour{10, 10, 200, 255}));
    CHECK(layers.flattened().get(1, 3) == layers.layer(0).get(1, 3));
    CHECK(layers.flattened().get(26, 1) == over(layers.layer(0).get(26, 1), layers.layer(1).get(26, 1)));
    CHECK(layers.flattened().get(26, 1) != layers.layer(0).get(26, 1));

    // Hidden layers are left out, whichever they are.
    for (int hidden = 0; hidden < 8; ++hidden) {
        for (int index = 0; index < 3; ++index) {
            layers.set_hidden(index, (hidden >> index & 1) != 0);
        }
        CHECK(same_as_shown());
    }
    // All three hidden: nothing is seen.
    const Canvas nothing = layers.flattened();
    int see_through = 0;
    for (int y = 0; y < 30; ++y) {
        for (int x = 0; x < 40; ++x) {
            see_through += nothing.get(x, y) == kTransparent ? 1 : 0;
        }
    }
    CHECK(see_through == 40 * 30);
}

static void ctrl_s_writes_the_picture_to_its_file(const std::filesystem::path& work) {
    const std::filesystem::path path = work / "drawn.png";
    App app;
    CHECK(app.file().empty());
    app.set_file(path.string());
    CHECK(app.file() == path.string());
    drag(app, 50, 50, 350, 350);
    click_swatch(app, kRedSwatch);
    draw_block(app, 400, 100, 499, 199);
    const Canvas drawn = app.canvas();
    const std::size_t steps = app.undo_steps();
    PixelBuffer buffer;
    app.paint(buffer);

    // A file that is not there yet is made, and nothing in the app changes.
    CHECK(!std::filesystem::exists(path));
    ctrl(app, Key::S);
    CHECK(std::filesystem::exists(path));
    CHECK(app.take_save_error().empty());
    CHECK(!app.needs_repaint());
    CHECK(app.undo_steps() == steps);
    CHECK(app.tool() == Tool::Rectangle);
    CHECK(same_pixels(app.canvas(), drawn));

    // The file holds the picture, pixel for pixel, as the writer writes it.
    const Canvas saved = picture_in(path);
    CHECK(saved.width() == 640);
    CHECK(saved.height() == 480);
    CHECK(same_pixels(saved, drawn));
    CHECK(saved.get(200, 200) == kBlack);
    CHECK(saved.get(450, 150) == kRed);
    CHECK(read_file(path) == encode_png(drawn));

    // Saved again after more drawing, the file is replaced.
    ctrl(app, Key::Z);
    ctrl(app, Key::S);
    CHECK(count_colour(picture_in(path), kRed) == 0);
    CHECK(same_pixels(picture_in(path), app.canvas()));
    ctrl(app, Key::Y);
    ctrl(app, Key::S);
    CHECK(same_pixels(picture_in(path), drawn));
}

static void s_without_ctrl_saves_nothing(const std::filesystem::path& work) {
    const std::filesystem::path path = work / "not_saved.png";
    App app;
    app.set_file(path.string());
    drag(app, 50, 50, 350, 350);
    app.handle(Event::key_down(Key::S));
    CHECK(!std::filesystem::exists(path));
    CHECK(app.take_save_error().empty());

    // While a mouse button is held it waits, as the other keys do.
    app.handle(Event::mouse_down(wx(10), wy(10), MouseButton::Left));
    app.handle(Event::mouse_move(wx(60), wy(10)));
    ctrl(app, Key::S);
    CHECK(!std::filesystem::exists(path));
    app.handle(Event::mouse_up(wx(60), wy(10), MouseButton::Left));
    ctrl(app, Key::S);
    CHECK(same_pixels(picture_in(path), app.canvas()));
}

static void an_opened_picture_is_saved_as_it_was_opened(const std::filesystem::path& work) {
    // A picture with see-through and half see-through pixels, as another
    // program might have written it.
    Canvas picture(120, 90);
    for (int y = 0; y < 90; ++y) {
        for (int x = 0; x < 120; ++x) {
            const std::uint8_t alpha = x < 30 ? 0 : x < 60 ? 77 : x < 90 ? 200 : 255;
            picture.set(x, y, alpha == 0 ? kTransparent
                                         : Colour{static_cast<std::uint8_t>(x * 2), static_cast<std::uint8_t>(y * 2),
                                                  static_cast<std::uint8_t>(x + y), alpha});
        }
    }
    const std::filesystem::path path = work / "opened.png";
    std::string error;
    CHECK(save_png(picture, path.string(), error));
    const Bytes before = read_file(path);

    // Opened as the program opens it, and saved untouched: the same file.
    App app;
    CHECK(load_png(path.string(), app.canvas(), error));
    app.set_file(path.string());
    ctrl(app, Key::S);
    CHECK(app.take_save_error().empty());
    CHECK(read_file(path) == before);

    // Drawn on and saved: the picture with the stroke, and its size.
    drag(app, 5, 45, 115, 45);
    ctrl(app, Key::S);
    const Canvas saved = picture_in(path);
    CHECK(saved.width() == 120);
    CHECK(saved.height() == 90);
    CHECK(same_pixels(saved, app.canvas()));
    CHECK(saved.get(10, 45) == kBlack);
    CHECK(saved.get(10, 44) == kTransparent);
    CHECK(saved.get(40, 10) == picture.get(40, 10));
}

static void the_layers_are_saved_as_one(const std::filesystem::path& work) {
    const std::filesystem::path path = work / "layers.png";
    App app;
    app.set_file(path.string());
    click_swatch(app, kRedSwatch);
    draw_block(app, 100, 100, 199, 179); // on the bottom layer
    click_layer_button(app, LayerButton::Add);
    click_swatch(app, kBlueSwatch);
    draw_block(app, 150, 140, 249, 219); // on the top layer, over a corner of the red
    const Canvas bottom = app.layers().layer(0);
    const Canvas top = app.layers().layer(1);

    ctrl(app, Key::S);
    Canvas saved = picture_in(path);
    CHECK(same_pixels(saved, app.picture()));
    CHECK(saved.get(120, 120) == kRed);
    CHECK(saved.get(160, 150) == kBlue); // the top layer covers the red
    CHECK(saved.get(240, 210) == kBlue);
    CHECK(saved.get(10, 10) == kWhite);  // the bottom layer shows through the top one
    CHECK(count_colour(saved, kBlue) == 100 * 80);
    CHECK(count_colour(saved, kRed) == 100 * 80 - 50 * 40);
    // The layers themselves are as they were.
    CHECK(app.layers().count() == 2);
    CHECK(same_pixels(app.layers().layer(0), bottom));
    CHECK(same_pixels(app.layers().layer(1), top));

    // Whichever layer is drawn on, the file is the same.
    click_layer_mark(app, 1);
    CHECK(app.layers().active_index() == 0);
    ctrl(app, Key::S);
    CHECK(same_pixels(picture_in(path), saved));

    // A hidden layer is left out of the file, as it is left out of what is seen.
    click_layer_mark(app, 0, MouseButton::Right);
    CHECK(app.layers().hidden(1));
    ctrl(app, Key::S);
    CHECK(same_pixels(picture_in(path), bottom));
    click_layer_mark(app, 0, MouseButton::Right);
    click_layer_mark(app, 1, MouseButton::Right);
    ctrl(app, Key::S);
    saved = picture_in(path);
    CHECK(same_pixels(saved, top));
    CHECK(saved.get(10, 10) == kTransparent);

    // With every layer hidden, the file is see-through all over.
    click_layer_mark(app, 0, MouseButton::Right);
    ctrl(app, Key::S);
    CHECK(app.take_save_error().empty());
    CHECK(count_colour(picture_in(path), kTransparent) == 640 * 480);
    CHECK(same_pixels(app.layers().layer(0), bottom));
    CHECK(same_pixels(app.layers().layer(1), top));
}

static void floating_pixels_are_saved_where_they_float(const std::filesystem::path& work) {
    const std::filesystem::path path = work / "floating.png";
    App app;
    app.set_file(path.string());
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    draw_block(app, 100, 100, 199, 149);
    const Canvas before = app.canvas();
    click_tool(app, Tool::Select);
    drag(app, 80, 80, 219, 169);

    // A box that is only marked: its outline is not part of the picture.
    ctrl(app, Key::S);
    CHECK(same_pixels(picture_in(path), before));
    CHECK(app.selection().active());

    // Moved: the file shows the pixels where they float and the hole they
    // left, and they go on floating.
    drag(app, 150, 120, 350, 270);
    CHECK(app.selection().floating());
    const std::size_t steps = app.undo_steps();
    ctrl(app, Key::S);
    Canvas saved = picture_in(path);
    CHECK(saved.get(300, 250) == kBlack);
    CHECK(saved.get(399, 299) == kBlack);
    CHECK(saved.get(280, 230) == kWhite); // the white that came along
    CHECK(saved.get(150, 120) == kBlue);  // the hole
    CHECK(count_colour(saved, kBlack) == 100 * 50);
    CHECK(count_colour(saved, kBlue) == 140 * 90);
    CHECK(app.selection().floating());
    CHECK(app.selection().left() == 280);
    CHECK(app.undo_steps() == steps);
    CHECK(app.canvas().get(300, 250) == kWhite); // not put down

    // Put down, the picture is what was saved.
    click_tool(app, Tool::Pencil);
    CHECK(same_pixels(app.canvas(), saved));

    // And the move can still be taken back after the save.
    ctrl(app, Key::Z);
    CHECK(same_pixels(app.canvas(), before));

    // A pasted block, hanging over the canvas's edge: the part on the canvas.
    click_tool(app, Tool::Select);
    drag(app, 80, 80, 219, 169);
    ctrl(app, Key::C);
    ctrl(app, Key::V);
    drag(app, 10, 10, 580, 440);
    CHECK(app.selection().floating());
    ctrl(app, Key::S);
    saved = picture_in(path);
    CHECK(saved.width() == 640);
    CHECK(saved.get(590, 450) == kBlack); // the block's corner at 20,20 in the box
    CHECK(saved.get(639, 479) == kBlack);
    CHECK(saved.get(575, 435) == kWhite);
    CHECK(saved.get(150, 120) == kBlack); // the block copied from is where it was
    CHECK(app.selection().floating());
    CHECK(same_pixels(app.canvas(), before));
}

static void floating_pixels_on_a_lower_layer_are_saved_under_the_layers_above(const std::filesystem::path& work) {
    const std::filesystem::path path = work / "floating_under.png";
    App app;
    app.set_file(path.string());
    click_swatch(app, kRedSwatch);
    draw_block(app, 100, 100, 199, 179); // on the bottom layer
    click_layer_button(app, LayerButton::Add);
    click_swatch(app, kBlueSwatch);
    draw_block(app, 300, 100, 399, 179); // on the top layer
    click_layer_mark(app, 1);
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 199, 179);
    drag(app, 150, 140, 300, 140); // the red block floats, half under the blue one
    CHECK(app.selection().floating());

    ctrl(app, Key::S);
    const Canvas saved = picture_in(path);
    CHECK(same_pixels(saved, app.picture()));
    CHECK(saved.get(260, 140) == kRed);
    CHECK(saved.get(320, 140) == kBlue);
    CHECK(count_colour(saved, kRed) == 50 * 80);
    CHECK(count_colour(saved, kBlue) == 100 * 80);
    CHECK(saved.get(150, 140) == kWhite); // the hole, in the secondary colour
}

static void a_save_that_fails_is_reported_once(const std::filesystem::path& work) {
    // No file to save to.
    App nameless;
    drag(nameless, 50, 50, 350, 350);
    const Canvas drawn = nameless.canvas();
    CHECK(nameless.take_save_error().empty());
    ctrl(nameless, Key::S);
    CHECK(nameless.take_save_error() == "cannot save: minipaint was started without the name of a file");
    CHECK(nameless.take_save_error().empty());
    CHECK(same_pixels(nameless.canvas(), drawn));
    CHECK(nameless.undo_steps() == 1);

    // A file in a folder that is not there.
    const std::filesystem::path missing = work / "no_such_folder" / "picture.png";
    App app;
    app.set_file(missing.string());
    drag(app, 50, 50, 350, 350);
    ctrl(app, Key::S);
    const std::string error = app.take_save_error();
    CHECK(error.rfind("cannot write " + missing.string() + ": ", 0) == 0);
    CHECK(app.take_save_error().empty());
    CHECK(!std::filesystem::exists(missing));
    CHECK(same_pixels(app.canvas(), drawn));
    CHECK(app.undo_steps() == 1);

    // The picture is still there to be saved once there is somewhere to save it.
    const std::filesystem::path path = work / "second_try.png";
    app.set_file(path.string());
    ctrl(app, Key::S);
    CHECK(app.take_save_error().empty());
    CHECK(same_pixels(picture_in(path), drawn));

    // A report that was not asked for is dropped by the next save that works.
    app.set_file(missing.string());
    ctrl(app, Key::S);
    app.set_file(path.string());
    ctrl(app, Key::S);
    CHECK(app.take_save_error().empty());
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: test_save <work folder>\n");
        return 2;
    }
    const std::filesystem::path work = argv[1];
    std::filesystem::remove_all(work);
    std::filesystem::create_directories(work);

    flattened_is_what_is_shown();
    ctrl_s_writes_the_picture_to_its_file(work);
    s_without_ctrl_saves_nothing(work);
    an_opened_picture_is_saved_as_it_was_opened(work);
    the_layers_are_saved_as_one(work);
    floating_pixels_are_saved_where_they_float(work);
    floating_pixels_on_a_lower_layer_are_saved_under_the_layers_above(work);
    a_save_that_fails_is_reported_once(work);
    return check_result();
}
