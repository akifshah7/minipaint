#include <cstddef>
#include <cstdint>

#include "check.h"
#include "core/history.h"
#include "core/layers.h"
#include "ui/app.h"
#include "ui/palette.h"
#include "ui/toolbox.h"

using minipaint::App;
using minipaint::Canvas;
using minipaint::Colour;
using minipaint::Event;
using minipaint::History;
using minipaint::kBlack;
using minipaint::Key;
using minipaint::Layer;
using minipaint::kTransparent;
using minipaint::kWhite;
using minipaint::LayerButton;
using minipaint::Layers;
using minipaint::MouseButton;
using minipaint::over;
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

static const std::uint32_t kBlackPixel = 0xFF000000;
static const std::uint32_t kWhitePixel = 0xFFFFFFFF;
static const std::uint32_t kRedPixel = 0xFFFF0000;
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

// True when that layer button is the one under a window position.
static bool layer_button_is_at(LayerButton button, int x, int y, int height) {
    return Toolbox::layer_button_at(x, y, height) == static_cast<int>(button);
}

static void click(App& app, int x, int y, MouseButton button = MouseButton::Left) {
    app.handle(Event::mouse_down(x, y, button));
    app.handle(Event::mouse_up(x, y, button));
}

static void click_tool(App& app, Tool tool) {
    click(app, Toolbox::kButtonLeft + Toolbox::kButtonSize / 2, Toolbox::button_top(tool) + Toolbox::kButtonSize / 2);
}

static void click_add_layer(App& app, MouseButton button = MouseButton::Left) {
    click(app, Toolbox::kButtonLeft + Toolbox::kButtonSize / 2, Toolbox::layer_button_top(LayerButton::Add) + Toolbox::kButtonSize / 2,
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

static void ctrl(App& app, Key key) {
    app.handle(Event::key_down(key, true));
}

// What the window shows at a canvas position.
static std::uint32_t shown(App& app, int x, int y) {
    PixelBuffer buffer;
    app.paint(buffer);
    return buffer.at(wx(x), wy(y));
}

// A solid red block on the layer the tools draw on, corners at 100,100 and 199,179.
static void draw_red_block(App& app) {
    click_swatch(app, kRedSwatch);
    click_tool(app, Tool::Rectangle);
    click(app, Toolbox::kButtonLeft + Toolbox::kButtonSize / 2,
          Toolbox::style_top(ShapeStyle::Filled) + Toolbox::kButtonSize / 2);
    drag(app, 100, 100, 199, 179);
}

static void one_colour_over_another() {
    const Colour faint_blue{0, 0, 255, 128};
    const Colour faint_red{255, 0, 0, 128};

    // An opaque colour hides what is under it, and a fully see-through one shows it as it is.
    CHECK(over(kWhite, kRed) == kRed);
    CHECK(over(faint_blue, kRed) == kRed);
    CHECK(over(kRed, kTransparent) == kRed);
    CHECK(over(faint_blue, kTransparent) == faint_blue);
    CHECK(over(kTransparent, kTransparent) == kTransparent);

    // With nothing under it, a colour stays exactly as it is, half see-through ones too.
    CHECK(over(kTransparent, faint_blue) == faint_blue);
    CHECK(over(kTransparent, (Colour{1, 2, 3, 4})) == (Colour{1, 2, 3, 4}));

    // Otherwise the two are blended by the top one's alpha.
    CHECK(over(kWhite, (Colour{0, 0, 0, 128})) == (Colour{127, 127, 127, 255}));
    CHECK(over(kBlack, (Colour{255, 255, 255, 51})) == (Colour{51, 51, 51, 255}));
    CHECK(over(faint_red, faint_blue) == (Colour{85, 0, 170, 192}));
    CHECK(over(kRed, (Colour{0, 0, 255, 1})) == (Colour{254, 0, 1, 255}));
    CHECK(over(kRed, (Colour{0, 0, 255, 254})) == (Colour{1, 0, 254, 255}));
}

static void a_picture_starts_as_one_white_layer() {
    const Layers layers;
    CHECK(layers.count() == 1);
    CHECK(layers.width() == 640);
    CHECK(layers.height() == 480);
    CHECK(layers.active_index() == 0);
    CHECK(&layers.active() == &layers.layer(0));
    CHECK(count_colour(layers.layer(0), kWhite) == 640 * 480);
    CHECK(layers.shown(0, 0) == kWhite);
    CHECK(layers.shown(639, 479) == kWhite);
    CHECK(layers.shown_with(5, 5, kTransparent) == kTransparent);

    const Layers small(30, 20);
    CHECK(small.width() == 30);
    CHECK(small.height() == 20);
    CHECK(small.contains(29, 19));
    CHECK(!small.contains(30, 19));
    CHECK(small.shown(30, 19) == kTransparent);
    CHECK(small.shown(-1, 0) == kTransparent);
    CHECK(small.shown_with(-1, 0, kTransparent) == kTransparent);
}

static void an_added_layer_is_see_through_and_on_top() {
    Layers layers(30, 20);
    layers.layer(0).set(3, 3, kRed);
    layers.add();
    CHECK(layers.count() == 2);
    CHECK(layers.active_index() == 1);
    CHECK(&layers.active() == &layers.layer(1));
    CHECK(layers.layer(1).width() == 30);
    CHECK(layers.layer(1).height() == 20);
    CHECK(count_colour(layers.layer(1), kTransparent) == 30 * 20);
    // The bottom layer is as it was, and shows through.
    CHECK(layers.layer(0).get(3, 3) == kRed);
    CHECK(count_colour(layers.layer(0), kWhite) == 30 * 20 - 1);
    CHECK(layers.shown(3, 3) == kRed);
    CHECK(layers.shown(4, 3) == kWhite);
    CHECK(layers.shown_with(3, 3, kTransparent) == kRed);

    // What is on the top layer covers what is under it.
    layers.active().set(3, 3, kBlue);
    layers.active().set(4, 3, Colour{0, 0, 0, 128});
    CHECK(layers.shown(3, 3) == kBlue);
    CHECK(layers.shown(4, 3) == (Colour{127, 127, 127, 255}));
    CHECK(layers.shown_with(3, 3, kTransparent) == kRed);
    CHECK(layers.layer(0).get(3, 3) == kRed);

    // A third layer lies over both.
    layers.add();
    CHECK(layers.count() == 3);
    CHECK(layers.shown(3, 3) == kBlue);
    CHECK(layers.shown_with(3, 3, kTransparent) == kBlue);
    layers.active().set(3, 3, kBlack);
    CHECK(layers.shown(3, 3) == kBlack);

    layers.remove_top();
    CHECK(layers.count() == 2);
    CHECK(layers.shown(3, 3) == kBlue);
    layers.remove_top();
    CHECK(layers.count() == 1);
    CHECK(layers.shown(3, 3) == kRed);
    // The last layer stays.
    layers.remove_top();
    CHECK(layers.count() == 1);
    CHECK(layers.shown(3, 3) == kRed);
}

static void any_layer_can_be_the_active_one() {
    Layers layers(8, 8);
    layers.layer(0).set(1, 1, kRed);
    layers.add();
    layers.active().set(1, 1, kBlue);
    layers.add();
    layers.active().set(2, 2, kBlack);
    CHECK(layers.count() == 3);
    CHECK(layers.active_index() == 2);

    layers.set_active(1);
    CHECK(layers.active_index() == 1);
    CHECK(&layers.active() == &layers.layer(1));
    // An index that is not a layer's changes nothing.
    layers.set_active(3);
    layers.set_active(-1);
    CHECK(layers.active_index() == 1);

    // A pixel put in the middle layer's place shows under the top layer and over the bottom one.
    CHECK(layers.shown(1, 1) == kBlue);
    CHECK(layers.shown_with(1, 1, kWhite) == kWhite);
    CHECK(layers.shown_with(1, 1, kTransparent) == kRed);
    CHECK(layers.shown_with(2, 2, kRed) == kBlack);
    CHECK(layers.shown_with(3, 3, kRed) == kRed);
    CHECK(layers.shown_with(8, 0, kRed) == kTransparent);
    // Asking changes nothing.
    CHECK(layers.layer(1).get(1, 1) == kBlue);

    // And in the bottom layer's place, under both.
    layers.set_active(0);
    CHECK(&layers.active() == &layers.layer(0));
    CHECK(layers.shown_with(1, 1, kWhite) == kBlue);
    CHECK(layers.shown_with(2, 2, kRed) == kBlack);
    CHECK(layers.shown_with(3, 3, kRed) == kRed);
    CHECK(layers.shown_with(3, 3, kTransparent) == kTransparent);
    CHECK(layers.shown_with(3, 3, (Colour{0, 0, 0, 128})) == (Colour{0, 0, 0, 128}));

    // A new layer still goes on top of them all, and is the active one.
    layers.add();
    CHECK(layers.count() == 4);
    CHECK(layers.active_index() == 3);
    CHECK(layers.shown(2, 2) == kBlack);

    // Taking the top layer away moves the active one only when it was that layer.
    layers.remove_top();
    CHECK(layers.active_index() == 2);
    layers.set_active(0);
    layers.remove_top();
    CHECK(layers.count() == 2);
    CHECK(layers.active_index() == 0);
    layers.set_active(1);
    layers.remove_top();
    CHECK(layers.count() == 1);
    CHECK(layers.active_index() == 0);
}

// A layer of one colour all over.
static Canvas flat(int width, int height, Colour colour) {
    return Canvas(width, height, colour);
}

static void a_layer_can_be_taken_out_and_put_back() {
    Layers layers(8, 8);
    layers.add();
    layers.active() = flat(8, 8, kRed);
    layers.add();
    layers.active() = flat(8, 8, kBlue);
    layers.add();
    layers.active() = flat(8, 8, kBlack);
    CHECK(layers.count() == 4);

    // A layer under the active one: the active one is still the same layer, one place down.
    layers.set_active(2);
    Canvas red = layers.remove(1).canvas;
    CHECK(layers.count() == 3);
    CHECK(count_colour(red, kRed) == 64);
    CHECK(layers.active_index() == 1);
    CHECK(layers.active().get(0, 0) == kBlue);
    CHECK(layers.layer(0).get(0, 0) == kWhite);
    CHECK(layers.layer(2).get(0, 0) == kBlack);

    // A layer above the active one: nothing moves for it.
    Canvas black = layers.remove(2).canvas;
    CHECK(layers.count() == 2);
    CHECK(count_colour(black, kBlack) == 64);
    CHECK(layers.active_index() == 1);
    CHECK(layers.active().get(0, 0) == kBlue);

    // Put back where they were, with the active one still the blue layer.
    layers.insert(2, Layer{black});
    CHECK(layers.active_index() == 1);
    layers.insert(1, Layer{red});
    CHECK(layers.count() == 4);
    CHECK(layers.active_index() == 2);
    CHECK(layers.layer(0).get(0, 0) == kWhite);
    CHECK(layers.layer(1).get(0, 0) == kRed);
    CHECK(layers.layer(2).get(0, 0) == kBlue);
    CHECK(layers.layer(3).get(0, 0) == kBlack);

    // The active layer itself: the one under it becomes the active one.
    Canvas blue = layers.remove(2).canvas;
    CHECK(count_colour(blue, kBlue) == 64);
    CHECK(layers.active_index() == 1);
    CHECK(layers.active().get(0, 0) == kRed);
    CHECK(layers.shown(0, 0) == kBlack);
    // And for the bottom layer, with none under it, the one that was above it.
    layers.set_active(0);
    Canvas white = layers.remove(0).canvas;
    CHECK(count_colour(white, kWhite) == 64);
    CHECK(layers.count() == 2);
    CHECK(layers.active_index() == 0);
    CHECK(layers.active().get(0, 0) == kRed);
    layers.insert(0, Layer{white});
    CHECK(layers.active_index() == 1);
    CHECK(layers.active().get(0, 0) == kRed);
    CHECK(layers.layer(0).get(0, 0) == kWhite);
}

static void a_hidden_layer_shows_nothing() {
    const Colour faint_blue{0, 0, 255, 128};
    Layers layers(8, 8);
    layers.layer(0).set(1, 1, kRed);
    layers.add();
    layers.active().set(1, 1, faint_blue);
    layers.active().set(2, 2, kBlue);
    layers.add();
    layers.active().set(1, 1, kBlack);
    CHECK(!layers.hidden(0));
    CHECK(!layers.hidden(1));
    CHECK(!layers.hidden(2));
    CHECK(layers.shown(1, 1) == kBlack);

    // The top one hidden: the two under it show, and its pixels are kept.
    layers.set_hidden(2, true);
    CHECK(layers.hidden(2));
    CHECK(!layers.hidden(1));
    CHECK(layers.shown(1, 1) == over(kRed, faint_blue));
    CHECK(layers.layer(2).get(1, 1) == kBlack);
    CHECK(layers.active_index() == 2);

    // A pixel in the hidden active layer's place does not show either.
    CHECK(layers.shown_with(1, 1, kWhite) == over(kRed, faint_blue));
    CHECK(layers.shown_with(3, 3, kBlack) == kWhite);

    // The bottom one hidden as well: the middle one is all there is, exactly as it is.
    layers.set_hidden(0, true);
    CHECK(layers.shown(1, 1) == faint_blue);
    CHECK(layers.shown(2, 2) == kBlue);
    CHECK(layers.shown(3, 3) == kTransparent);
    // In the middle layer's place, a pixel shows with nothing under or over it.
    layers.set_active(1);
    CHECK(layers.shown_with(1, 1, kRed) == kRed);
    CHECK(layers.shown_with(3, 3, (Colour{9, 9, 9, 9})) == (Colour{9, 9, 9, 9}));

    // All hidden: nothing.
    layers.set_hidden(1, true);
    CHECK(layers.shown(1, 1) == kTransparent);
    CHECK(layers.shown(2, 2) == kTransparent);
    CHECK(layers.shown_with(1, 1, kRed) == kTransparent);

    // Shown again, they look as before.
    layers.set_hidden(0, false);
    layers.set_hidden(1, false);
    layers.set_hidden(2, false);
    CHECK(layers.shown(1, 1) == kBlack);
    CHECK(layers.shown(2, 2) == kBlue);

    // A new layer is not hidden, whatever the others are, and each keeps its own.
    layers.set_hidden(1, true);
    layers.add();
    CHECK(layers.count() == 4);
    CHECK(!layers.hidden(3));
    CHECK(layers.hidden(1));
    CHECK(!layers.hidden(0));
    CHECK(!layers.hidden(2));

    // A layer taken out and put back is hidden or not as it was, and so are the others.
    Layer taken = layers.remove(1);
    CHECK(taken.hidden);
    CHECK(taken.canvas.get(2, 2) == kBlue);
    CHECK(!layers.hidden(0));
    CHECK(!layers.hidden(1));
    CHECK(!layers.hidden(2));
    layers.set_hidden(2, true);
    layers.insert(1, taken);
    CHECK(!layers.hidden(0));
    CHECK(layers.hidden(1));
    CHECK(!layers.hidden(2));
    CHECK(layers.hidden(3));
}

static void two_layers_can_change_places() {
    Layers layers(8, 8);
    layers.add();
    layers.active() = flat(8, 8, kRed);
    layers.add();
    layers.active() = flat(8, 8, kBlue);
    layers.set_hidden(1, true);

    // The active layer, down one place: it is still the active one, there.
    layers.swap_with_above(1);
    CHECK(layers.count() == 3);
    CHECK(layers.active_index() == 1);
    CHECK(layers.layer(0).get(0, 0) == kWhite);
    CHECK(layers.layer(1).get(0, 0) == kBlue);
    CHECK(layers.layer(2).get(0, 0) == kRed);
    // A hidden layer is still hidden in its new place, and the other is not.
    CHECK(!layers.hidden(1));
    CHECK(layers.hidden(2));
    CHECK(layers.shown(0, 0) == kBlue);

    // And down again, under the white one, which covers it.
    layers.swap_with_above(0);
    CHECK(layers.active_index() == 0);
    CHECK(layers.layer(0).get(0, 0) == kBlue);
    CHECK(layers.layer(1).get(0, 0) == kWhite);
    CHECK(layers.shown(0, 0) == kWhite);

    // Two layers that are not the active one: it stays where it is.
    layers.swap_with_above(1);
    CHECK(layers.active_index() == 0);
    CHECK(layers.layer(1).get(0, 0) == kRed);
    CHECK(layers.layer(2).get(0, 0) == kWhite);
    CHECK(layers.hidden(1));
    CHECK(!layers.hidden(2));

    // The same change again puts both back.
    layers.swap_with_above(1);
    CHECK(layers.layer(1).get(0, 0) == kWhite);
    CHECK(layers.layer(2).get(0, 0) == kRed);
    CHECK(layers.hidden(2));
}

static void a_see_through_bottom_layer_shows_nothing_under_the_others() {
    Layers layers(8, 8);
    layers.layer(0).set(1, 1, kTransparent);
    layers.layer(0).set(2, 1, Colour{255, 0, 0, 128});
    layers.add();
    CHECK(layers.shown(1, 1) == kTransparent);
    CHECK(layers.shown(2, 1) == (Colour{255, 0, 0, 128}));
    layers.active().set(1, 1, Colour{0, 0, 255, 128});
    CHECK(layers.shown(1, 1) == (Colour{0, 0, 255, 128}));
}

static void history_takes_back_a_layer_and_what_is_on_each() {
    Layers layers(20, 10);
    History history;
    Step below;
    below.set(layers.active(), 1, 1, kRed);
    history.add(layers.active_index(), below);

    history.add_layer(layers);
    CHECK(layers.count() == 2);
    CHECK(history.size() == 2);
    Step above;
    above.set(layers.active(), 1, 1, kBlue);
    above.set(layers.active(), 2, 1, kBlue);
    history.add(layers.active_index(), above);
    CHECK(history.size() == 3);

    // The step on the top layer is taken back there, and the bottom one is left alone.
    CHECK(history.undo(layers));
    CHECK(layers.count() == 2);
    CHECK(count_colour(layers.layer(1), kTransparent) == 200);
    CHECK(layers.layer(0).get(1, 1) == kRed);
    // Then the layer goes.
    CHECK(history.undo(layers));
    CHECK(layers.count() == 1);
    CHECK(layers.layer(0).get(1, 1) == kRed);
    // Then the step on the bottom layer.
    CHECK(history.undo(layers));
    CHECK(count_colour(layers.layer(0), kWhite) == 200);
    CHECK(!history.undo(layers));
    CHECK(history.undone() == 3);

    CHECK(history.redo(layers));
    CHECK(layers.count() == 1);
    CHECK(layers.layer(0).get(1, 1) == kRed);
    CHECK(history.redo(layers));
    CHECK(layers.count() == 2);
    CHECK(count_colour(layers.layer(1), kTransparent) == 200);
    CHECK(history.redo(layers));
    CHECK(layers.layer(1).get(1, 1) == kBlue);
    CHECK(layers.layer(1).get(2, 1) == kBlue);
    CHECK(layers.layer(0).get(1, 1) == kRed);
    CHECK(layers.layer(0).get(2, 1) == kWhite);
    CHECK(!history.redo(layers));

    // A new step after an undo forgets the undone layer.
    CHECK(history.undo(layers));
    CHECK(history.undo(layers));
    CHECK(layers.count() == 1);
    Step other;
    other.set(layers.active(), 5, 5, kBlack);
    history.add(layers.active_index(), other);
    CHECK(history.undone() == 0);
    CHECK(!history.redo(layers));
    CHECK(layers.count() == 1);
}

static void history_goes_back_to_the_layer_that_was_active_before() {
    Layers layers(8, 8);
    History history;
    history.add_layer(layers);
    CHECK(layers.active_index() == 1);
    layers.set_active(0);
    history.add_layer(layers);
    CHECK(layers.count() == 3);
    CHECK(layers.active_index() == 2);

    // The new layer is still the active one: taking it back makes the one before it active.
    CHECK(history.undo(layers));
    CHECK(layers.count() == 2);
    CHECK(layers.active_index() == 0);
    CHECK(history.redo(layers));
    CHECK(layers.count() == 3);
    CHECK(layers.active_index() == 2);

    // Another layer is the active one by now: it stays that.
    layers.set_active(1);
    CHECK(history.undo(layers));
    CHECK(layers.count() == 2);
    CHECK(layers.active_index() == 1);
    CHECK(history.undo(layers));
    CHECK(layers.count() == 1);
    CHECK(layers.active_index() == 0);
    CHECK(history.redo(layers));
    CHECK(layers.active_index() == 1);
}

static void history_deletes_the_active_layer_and_brings_it_back() {
    Layers layers(20, 10);
    History history;
    // The only layer cannot be deleted.
    CHECK(!history.delete_layer(layers));
    CHECK(layers.count() == 1);
    CHECK(history.size() == 0);

    history.add_layer(layers);
    layers.active() = flat(20, 10, kRed);
    layers.active().set(3, 3, kBlue);
    const Canvas red = layers.active();
    history.add_layer(layers);
    layers.active() = flat(20, 10, kBlack);
    CHECK(history.size() == 2);

    // The middle one: the layer under it becomes the active one.
    layers.set_active(1);
    CHECK(history.delete_layer(layers));
    CHECK(history.size() == 3);
    CHECK(layers.count() == 2);
    CHECK(layers.active_index() == 0);
    CHECK(layers.layer(0).get(0, 0) == kWhite);
    CHECK(layers.layer(1).get(0, 0) == kBlack);

    // Undo puts it back in its place, pixel for pixel, as the active one.
    CHECK(history.undo(layers));
    CHECK(layers.count() == 3);
    CHECK(layers.active_index() == 1);
    CHECK(same_pixels(layers.layer(1), red));
    CHECK(layers.layer(0).get(0, 0) == kWhite);
    CHECK(layers.layer(2).get(0, 0) == kBlack);

    CHECK(history.redo(layers));
    CHECK(layers.count() == 2);
    CHECK(layers.active_index() == 0);
    CHECK(layers.layer(1).get(0, 0) == kBlack);

    // With another layer made active since, undo leaves that one active.
    layers.set_active(1);
    CHECK(history.undo(layers));
    CHECK(layers.count() == 3);
    CHECK(same_pixels(layers.layer(1), red));
    CHECK(layers.active_index() == 2);
    CHECK(layers.active().get(0, 0) == kBlack);
    // Redo then takes out the right one all the same.
    CHECK(history.redo(layers));
    CHECK(layers.count() == 2);
    CHECK(layers.active_index() == 1);
    CHECK(layers.active().get(0, 0) == kBlack);
    CHECK(layers.layer(0).get(0, 0) == kWhite);
}

static void history_brings_a_hidden_layer_back_hidden() {
    Layers layers(8, 8);
    History history;
    history.add_layer(layers);
    layers.active().set(1, 1, kRed);
    layers.set_hidden(1, true);
    CHECK(history.delete_layer(layers));
    CHECK(layers.count() == 1);
    CHECK(!layers.hidden(0));
    CHECK(history.undo(layers));
    CHECK(layers.count() == 2);
    CHECK(layers.hidden(1));
    CHECK(!layers.hidden(0));
    CHECK(layers.layer(1).get(1, 1) == kRed);
    CHECK(layers.shown(1, 1) == kWhite);

    // A step on a hidden layer is taken back and done again all the same.
    Step step;
    step.set(layers.layer(1), 2, 2, kBlue);
    history.add(1, step);
    CHECK(history.undo(layers));
    CHECK(layers.layer(1).get(2, 2) == kTransparent);
    CHECK(history.redo(layers));
    CHECK(layers.layer(1).get(2, 2) == kBlue);
    CHECK(layers.hidden(1));

    // And a resize changes it with the others.
    history.resize(layers, 4, 4, kBlack);
    CHECK(layers.layer(1).width() == 4);
    CHECK(layers.hidden(1));
}

static void history_keeps_each_step_on_its_layer_through_a_delete() {
    Layers layers(20, 10);
    History history;
    history.add_layer(layers);
    Step on_top;
    on_top.set(layers.active(), 1, 1, kRed);
    history.add(layers.active_index(), on_top);

    // The bottom layer goes, so the top one is layer 0 now. A step and a resize follow.
    layers.set_active(0);
    CHECK(history.delete_layer(layers));
    CHECK(layers.count() == 1);
    CHECK(layers.layer(0).get(1, 1) == kRed);
    Step after;
    after.set(layers.active(), 2, 1, kBlue);
    history.add(layers.active_index(), after);
    history.resize(layers, 10, 5, kBlack);
    const Canvas at_end = layers.layer(0);
    CHECK(history.size() == 5);

    CHECK(history.undo(layers)); // the resize
    CHECK(history.undo(layers)); // the blue pixel
    CHECK(layers.layer(0).get(2, 1) == kTransparent);
    CHECK(history.undo(layers)); // the delete
    CHECK(layers.count() == 2);
    CHECK(layers.width() == 20);
    CHECK(count_colour(layers.layer(0), kWhite) == 200);
    CHECK(layers.layer(1).get(1, 1) == kRed);
    CHECK(history.undo(layers)); // the red pixel, on the top layer again
    CHECK(count_colour(layers.layer(1), kTransparent) == 200);
    CHECK(count_colour(layers.layer(0), kWhite) == 200);
    CHECK(history.undo(layers)); // the layer
    CHECK(layers.count() == 1);
    CHECK(!history.undo(layers));

    while (history.redo(layers)) {
    }
    CHECK(history.size() == 5);
    CHECK(layers.count() == 1);
    CHECK(same_pixels(layers.layer(0), at_end));
}

static void history_moves_the_active_layer_and_moves_it_back() {
    Layers layers(20, 10);
    History history;
    // With one layer there is nowhere to go.
    CHECK(!history.move_layer(layers, 1));
    CHECK(!history.move_layer(layers, -1));
    CHECK(history.size() == 0);

    history.add_layer(layers);
    layers.active() = flat(20, 10, kRed);
    history.add_layer(layers);
    layers.active() = flat(20, 10, kBlue);
    CHECK(history.size() == 2);

    // The top layer cannot go up, and only one place at a time is a move.
    CHECK(!history.move_layer(layers, 1));
    CHECK(!history.move_layer(layers, 0));
    CHECK(!history.move_layer(layers, -2));
    CHECK(history.size() == 2);

    CHECK(history.move_layer(layers, -1));
    CHECK(history.size() == 3);
    CHECK(layers.active_index() == 1);
    CHECK(layers.layer(1).get(0, 0) == kBlue);
    CHECK(layers.layer(2).get(0, 0) == kRed);
    CHECK(history.move_layer(layers, -1));
    CHECK(layers.active_index() == 0);
    CHECK(layers.layer(0).get(0, 0) == kBlue);
    CHECK(layers.layer(1).get(0, 0) == kWhite);
    // The bottom layer cannot go down.
    CHECK(!history.move_layer(layers, -1));
    CHECK(history.size() == 4);

    // A step on the moved layer, in its new place.
    Step step;
    step.set(layers.active(), 3, 3, kBlack);
    history.add(layers.active_index(), step);

    CHECK(history.undo(layers));
    CHECK(layers.layer(0).get(3, 3) == kBlue);
    CHECK(history.undo(layers));
    CHECK(layers.active_index() == 1);
    CHECK(layers.layer(0).get(0, 0) == kWhite);
    CHECK(layers.layer(1).get(0, 0) == kBlue);
    // With another layer made active since, undo moves the same two layers and leaves that one active.
    layers.set_active(0);
    CHECK(history.undo(layers));
    CHECK(layers.active_index() == 0);
    CHECK(layers.layer(0).get(0, 0) == kWhite);
    CHECK(layers.layer(1).get(0, 0) == kRed);
    CHECK(layers.layer(2).get(0, 0) == kBlue);

    CHECK(history.redo(layers));
    CHECK(history.redo(layers));
    CHECK(history.redo(layers));
    CHECK(!history.redo(layers));
    CHECK(layers.layer(0).get(0, 0) == kBlue);
    CHECK(layers.layer(0).get(3, 3) == kBlack);
    CHECK(layers.layer(1).get(0, 0) == kWhite);
    CHECK(layers.layer(2).get(0, 0) == kRed);
    // The white layer, active when the moves were done again, has gone up one place with them.
    CHECK(layers.active_index() == 1);

    // Up again, from the bottom.
    layers.set_active(0);
    CHECK(history.move_layer(layers, 1));
    CHECK(layers.active_index() == 1);
    CHECK(layers.layer(1).get(3, 3) == kBlack);
    CHECK(layers.layer(0).get(0, 0) == kWhite);
}

static void history_resizes_every_layer_together() {
    Layers layers(20, 10);
    History history;
    layers.active().set(19, 9, kRed);
    history.add_layer(layers);
    layers.active().set(18, 9, kBlue);
    layers.active().set(2, 2, kBlue);
    const Canvas bottom_before = layers.layer(0);
    const Canvas top_before = layers.layer(1);

    // Shrinking crops both.
    history.resize(layers, 10, 5, kBlack);
    CHECK(history.size() == 2);
    CHECK(layers.width() == 10);
    CHECK(layers.height() == 5);
    CHECK(layers.layer(1).width() == 10);
    CHECK(layers.layer(1).height() == 5);
    CHECK(layers.layer(1).get(2, 2) == kBlue);

    // Growing gives the bottom layer the fill, and leaves the others see-through.
    history.resize(layers, 30, 15, kBlack);
    CHECK(history.size() == 3);
    CHECK(layers.layer(0).width() == 30);
    CHECK(layers.layer(1).width() == 30);
    CHECK(layers.layer(1).height() == 15);
    CHECK(count_colour(layers.layer(0), kWhite) == 10 * 5);
    CHECK(count_colour(layers.layer(0), kBlack) == 30 * 15 - 10 * 5);
    CHECK(count_colour(layers.layer(1), kTransparent) == 30 * 15 - 1);
    CHECK(layers.shown(25, 12) == kBlack);

    // The size it has already is not a step.
    history.resize(layers, 30, 15, kRed);
    CHECK(history.size() == 3);

    // Undo brings back what was cropped off each layer.
    CHECK(history.undo(layers));
    CHECK(layers.width() == 10);
    CHECK(layers.layer(1).height() == 5);
    CHECK(history.undo(layers));
    CHECK(same_pixels(layers.layer(0), bottom_before));
    CHECK(same_pixels(layers.layer(1), top_before));

    CHECK(history.redo(layers));
    CHECK(history.redo(layers));
    CHECK(layers.layer(0).width() == 30);
    CHECK(layers.layer(1).width() == 30);
    CHECK(count_colour(layers.layer(0), kBlack) == 30 * 15 - 10 * 5);
    CHECK(count_colour(layers.layer(1), kTransparent) == 30 * 15 - 1);
}

// True when the layer button is painted in full: frame, grey face and icon.
static bool add_layer_button_is_painted(const PixelBuffer& buffer) {
    const int size = Toolbox::kButtonSize;
    const int inset = (size - Toolbox::kIconSize) / 2;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            std::uint32_t expected = Toolbox::kFacePixel;
            if (x == 0 || y == 0 || x == size - 1 || y == size - 1) {
                expected = Toolbox::kFramePixel;
            } else if (Toolbox::layer_icon_has_ink(LayerButton::Add, x - inset, y - inset)) {
                expected = Toolbox::kIconPixel;
            }
            if (buffer.at(Toolbox::kButtonLeft + x, Toolbox::layer_button_top(LayerButton::Add) + y) != expected) {
                return false;
            }
        }
    }
    return true;
}

// True when the delete button is painted in full: frame, grey face and icon in the given colour.
static bool delete_layer_button_is_painted(const PixelBuffer& buffer, std::uint32_t ink) {
    const int size = Toolbox::kButtonSize;
    const int inset = (size - Toolbox::kIconSize) / 2;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            std::uint32_t expected = Toolbox::kFacePixel;
            if (x == 0 || y == 0 || x == size - 1 || y == size - 1) {
                expected = Toolbox::kFramePixel;
            } else if (Toolbox::layer_icon_has_ink(LayerButton::Delete, x - inset, y - inset)) {
                expected = ink;
            }
            if (buffer.at(Toolbox::kButtonLeft + x, Toolbox::layer_button_top(LayerButton::Delete) + y) != expected) {
                return false;
            }
        }
    }
    return true;
}

static void click_delete_layer(App& app, MouseButton button = MouseButton::Left) {
    click(app, Toolbox::kButtonLeft + Toolbox::kButtonSize / 2,
          Toolbox::layer_button_top(LayerButton::Delete) + Toolbox::kButtonSize / 2, button);
}

// True when that layer button is painted in full: frame, grey face and icon in the given colour.
static bool layer_button_is_painted(const PixelBuffer& buffer, LayerButton button, std::uint32_t ink) {
    const int size = Toolbox::kButtonSize;
    const int inset = (size - Toolbox::kIconSize) / 2;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            std::uint32_t expected = Toolbox::kFacePixel;
            if (x == 0 || y == 0 || x == size - 1 || y == size - 1) {
                expected = Toolbox::kFramePixel;
            } else if (Toolbox::layer_icon_has_ink(button, x - inset, y - inset)) {
                expected = ink;
            }
            if (buffer.at(Toolbox::kButtonLeft + x, Toolbox::layer_button_top(button) + y) != expected) {
                return false;
            }
        }
    }
    return true;
}

static void click_layer_button(App& app, LayerButton button, MouseButton mouse = MouseButton::Left) {
    click(app, Toolbox::kButtonLeft + Toolbox::kButtonSize / 2,
          Toolbox::layer_button_top(button) + Toolbox::kButtonSize / 2, mouse);
}

// True when the mark at that place is painted in full, with a face of the given colour and
// an unbroken frame, or, for a hidden layer, a dashed one.
static bool layer_mark_is_painted(const PixelBuffer& buffer, int place, std::uint32_t face, bool hidden = false) {
    const int top = Toolbox::layer_mark_top(place);
    for (int y = 0; y < Toolbox::kLayerMarkHeight; ++y) {
        for (int x = 0; x < Toolbox::kButtonSize; ++x) {
            const bool frame = x == 0 || y == 0 || x == Toolbox::kButtonSize - 1 || y == Toolbox::kLayerMarkHeight - 1;
            std::uint32_t expected = face;
            if (frame) {
                expected = hidden && !Toolbox::hidden_mark_frame_has_ink(x, y) ? Toolbox::kBackgroundPixel
                                                                              : Toolbox::kFramePixel;
            }
            if (buffer.at(Toolbox::kButtonLeft + x, top + y) != expected) {
                return false;
            }
        }
    }
    return true;
}

// True when the toolbox column is plain background from row `from` down to the palette strip.
static bool nothing_from(const PixelBuffer& buffer, int from, int height) {
    for (int y = from; y < height; ++y) {
        for (int x = 0; x < Toolbox::kWidth; ++x) {
            if (buffer.at(x, y) != Toolbox::kBackgroundPixel) {
                return false;
            }
        }
    }
    return true;
}

static void layer_button_is_found_under_the_mouse() {
    const int left = Toolbox::kButtonLeft;
    const int right = left + Toolbox::kButtonSize - 1;
    const int top = Toolbox::layer_button_top(LayerButton::Add);
    const int bottom = top + Toolbox::kButtonSize - 1;
    const int height = 560;
    CHECK(layer_button_is_at(LayerButton::Add, left, top, height));
    CHECK(layer_button_is_at(LayerButton::Add, right, bottom, height));
    CHECK(!layer_button_is_at(LayerButton::Add, left - 1, top, height));
    CHECK(!layer_button_is_at(LayerButton::Add, right + 1, top, height));
    CHECK(!layer_button_is_at(LayerButton::Add, left, top - 1, height));
    CHECK(!layer_button_is_at(LayerButton::Add, left, bottom + 1, height));
    // It is below both style buttons, with the dividing line between.
    CHECK(Toolbox::kLayerDividerTop > Toolbox::style_top(ShapeStyle::Filled) + Toolbox::kButtonSize);
    CHECK(top > Toolbox::kLayerDividerTop);
    // A column that ends before the button's last row has no button.
    CHECK(layer_button_is_at(LayerButton::Add, left, top, bottom + 1));
    CHECK(!layer_button_is_at(LayerButton::Add, left, top, bottom));

    int ink = 0;
    for (int y = 0; y < Toolbox::kIconSize; ++y) {
        for (int x = 0; x < Toolbox::kIconSize; ++x) {
            ink += Toolbox::layer_icon_has_ink(LayerButton::Add, x, y) ? 1 : 0;
        }
    }
    CHECK(ink > 20);
    CHECK(ink < 200);
    CHECK(!Toolbox::layer_icon_has_ink(LayerButton::Add, -1, 0));
    CHECK(!Toolbox::layer_icon_has_ink(LayerButton::Add, 0, Toolbox::kIconSize));
}

static void delete_button_is_found_under_the_mouse() {
    const int left = Toolbox::kButtonLeft;
    const int right = left + Toolbox::kButtonSize - 1;
    const int top = Toolbox::layer_button_top(LayerButton::Delete);
    const int bottom = top + Toolbox::kButtonSize - 1;
    const int height = 560;
    CHECK(layer_button_is_at(LayerButton::Delete, left, top, height));
    CHECK(layer_button_is_at(LayerButton::Delete, right, bottom, height));
    CHECK(!layer_button_is_at(LayerButton::Delete, left - 1, top, height));
    CHECK(!layer_button_is_at(LayerButton::Delete, right + 1, top, height));
    CHECK(!layer_button_is_at(LayerButton::Delete, left, top - 1, height));
    CHECK(!layer_button_is_at(LayerButton::Delete, left, bottom + 1, height));
    // It is under the button that adds a layer and above the marks, and is neither.
    CHECK(top > Toolbox::layer_button_top(LayerButton::Add) + Toolbox::kButtonSize - 1);
    CHECK(Toolbox::layer_mark_top(0) > bottom);
    CHECK(!layer_button_is_at(LayerButton::Add, left, top, height));
    CHECK(!layer_button_is_at(LayerButton::Delete, left, Toolbox::layer_button_top(LayerButton::Add), height));
    CHECK(Toolbox::layer_mark_at(left, top, height, 3) == -1);
    // A column that ends before the button's last row has no button.
    CHECK(layer_button_is_at(LayerButton::Delete, left, top, bottom + 1));
    CHECK(!layer_button_is_at(LayerButton::Delete, left, top, bottom));

    // Its icon is not the other button's.
    int ink = 0;
    int differing = 0;
    for (int y = 0; y < Toolbox::kIconSize; ++y) {
        for (int x = 0; x < Toolbox::kIconSize; ++x) {
            ink += Toolbox::layer_icon_has_ink(LayerButton::Delete, x, y) ? 1 : 0;
            differing += Toolbox::layer_icon_has_ink(LayerButton::Delete, x, y) != Toolbox::layer_icon_has_ink(LayerButton::Add, x, y) ? 1 : 0;
        }
    }
    CHECK(ink > 20);
    CHECK(ink < 200);
    CHECK(differing > 0);
    CHECK(!Toolbox::layer_icon_has_ink(LayerButton::Delete, -1, 0));
    CHECK(!Toolbox::layer_icon_has_ink(LayerButton::Delete, 0, Toolbox::kIconSize));
    CHECK(Toolbox::kDimIconPixel != Toolbox::kIconPixel);
    CHECK(Toolbox::kDimIconPixel != Toolbox::kFacePixel);
}

static void delete_button_is_dim_while_there_is_one_layer() {
    App app;
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(add_layer_button_is_painted(buffer));
    CHECK(delete_layer_button_is_painted(buffer, Toolbox::kDimIconPixel));
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel));

    click_add_layer(app);
    app.paint(buffer);
    CHECK(delete_layer_button_is_painted(buffer, Toolbox::kIconPixel));
    click_delete_layer(app);
    app.paint(buffer);
    CHECK(app.layers().count() == 1);
    CHECK(delete_layer_button_is_painted(buffer, Toolbox::kDimIconPixel));

    // One row too short for it: it is not there, and the button above it still is.
    click_add_layer(app);
    const int bottom = Toolbox::layer_button_top(LayerButton::Delete) + Toolbox::kButtonSize;
    app.handle(Event::window_resized(800, bottom - 1 + Palette::kHeight));
    app.paint(buffer);
    CHECK(add_layer_button_is_painted(buffer));
    CHECK(nothing_from(buffer, Toolbox::layer_button_top(LayerButton::Add) + Toolbox::kButtonSize, app.palette_top()));
    click_delete_layer(app);
    CHECK(app.layers().count() == 2);
    app.handle(Event::window_resized(800, bottom + Palette::kHeight));
    app.paint(buffer);
    CHECK(delete_layer_button_is_painted(buffer, Toolbox::kIconPixel));
    CHECK(nothing_from(buffer, bottom, app.palette_top()));
    click_delete_layer(app);
    CHECK(app.layers().count() == 1);
}

static void toolbox_shows_the_layer_button_and_a_mark_for_each_layer() {
    App app;
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(app.layers().count() == 1);
    CHECK(add_layer_button_is_painted(buffer));
    // The dividing line is as wide as the buttons, with background around it.
    const int divider = Toolbox::kLayerDividerTop;
    CHECK(buffer.at(Toolbox::kButtonLeft, divider) == Toolbox::kFramePixel);
    CHECK(buffer.at(Toolbox::kButtonLeft + Toolbox::kButtonSize - 1, divider) == Toolbox::kFramePixel);
    CHECK(buffer.at(Toolbox::kButtonLeft - 1, divider) == Toolbox::kBackgroundPixel);
    CHECK(buffer.at(Toolbox::kButtonLeft + 5, divider - 1) == Toolbox::kBackgroundPixel);
    CHECK(buffer.at(Toolbox::kButtonLeft + 5, divider + 1) == Toolbox::kBackgroundPixel);
    // One layer, one mark, white because the tools draw on it.
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel));
    CHECK(nothing_from(buffer, Toolbox::layer_mark_top(1), app.palette_top()));

    // A second layer: its mark is on top and white, and the first layer's is under it and grey.
    click_add_layer(app);
    CHECK(app.needs_repaint());
    app.paint(buffer);
    CHECK(app.layers().count() == 2);
    CHECK(add_layer_button_is_painted(buffer));
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel));
    CHECK(layer_mark_is_painted(buffer, 1, Toolbox::kFacePixel));
    CHECK(nothing_from(buffer, Toolbox::layer_mark_top(2), app.palette_top()));

    click_add_layer(app);
    app.paint(buffer);
    CHECK(app.layers().count() == 3);
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel));
    CHECK(layer_mark_is_painted(buffer, 1, Toolbox::kFacePixel));
    CHECK(layer_mark_is_painted(buffer, 2, Toolbox::kFacePixel));
    CHECK(nothing_from(buffer, Toolbox::layer_mark_top(3), app.palette_top()));

    // The tool is still the pencil, and its button the only white one.
    CHECK(app.tool() == Tool::Pencil);

    // The other mouse buttons do not add a layer, and neither does a click beside the button.
    click_add_layer(app, MouseButton::Right);
    click_add_layer(app, MouseButton::Middle);
    click(app, Toolbox::kButtonLeft + Toolbox::kButtonSize / 2, Toolbox::layer_button_top(LayerButton::Add) - 3);
    click(app, Toolbox::kButtonLeft + Toolbox::kButtonSize / 2, Toolbox::layer_mark_top(0) + 2);
    CHECK(app.layers().count() == 3);
}

static void layer_button_and_marks_that_do_not_fit_are_left_out() {
    App app;
    PixelBuffer buffer;
    click_add_layer(app);
    click_add_layer(app);
    CHECK(app.layers().count() == 3);

    // The palette strip starts one row too high for the third mark: the bottom layer's.
    const int third_bottom = Toolbox::layer_mark_top(2) + Toolbox::kLayerMarkHeight;
    app.handle(Event::window_resized(800, third_bottom - 1 + Palette::kHeight));
    app.paint(buffer);
    CHECK(app.palette_top() == third_bottom - 1);
    CHECK(add_layer_button_is_painted(buffer));
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel));
    CHECK(layer_mark_is_painted(buffer, 1, Toolbox::kFacePixel));
    CHECK(nothing_from(buffer, Toolbox::layer_mark_top(1) + Toolbox::kLayerMarkHeight, app.palette_top()));

    // One row too high for the button: it is not there, nor its dividing line, nor any mark.
    const int button_bottom = Toolbox::layer_button_top(LayerButton::Add) + Toolbox::kButtonSize;
    app.handle(Event::window_resized(800, button_bottom - 1 + Palette::kHeight));
    app.paint(buffer);
    CHECK(nothing_from(buffer, Toolbox::button_top(Tool::Fill) + Toolbox::kButtonSize, app.palette_top()));
    click_add_layer(app);
    CHECK(app.layers().count() == 3);

    app.handle(Event::window_resized(800, button_bottom + Palette::kHeight));
    app.paint(buffer);
    CHECK(add_layer_button_is_painted(buffer));
    click_add_layer(app);
    CHECK(app.layers().count() == 4);
}

static void a_new_layer_leaves_the_picture_looking_the_same() {
    App app;
    draw_red_block(app);
    PixelBuffer before;
    app.paint(before);
    const Canvas bottom = app.canvas();

    click_add_layer(app);
    CHECK(app.layers().count() == 2);
    CHECK(&app.canvas() == &app.layers().layer(1));
    CHECK(count_colour(app.canvas(), kTransparent) == 640 * 480);
    CHECK(same_pixels(app.layers().layer(0), bottom));
    PixelBuffer after;
    app.paint(after);
    for (int y = 0; y < 480; ++y) {
        for (int x = 0; x < 640; ++x) {
            if (after.at(wx(x), wy(y)) != before.at(wx(x), wy(y))) {
                CHECK(false);
                return;
            }
        }
    }
    CHECK(after.at(wx(150), wy(150)) == kRedPixel);
    CHECK(after.at(wx(50), wy(50)) == kWhitePixel);
}

static void tools_draw_on_the_new_layer() {
    App app;
    draw_red_block(app);
    const Canvas bottom = app.canvas();
    click_add_layer(app);

    // A black pencil stroke across the block.
    click_swatch(app, 0);
    CHECK(app.primary_colour() == kBlack);
    click_tool(app, Tool::Pencil);
    drag(app, 50, 140, 249, 140);
    CHECK(count_colour(app.layers().layer(1), kBlack) == 200);
    CHECK(count_colour(app.layers().layer(1), kTransparent) == 640 * 480 - 200);
    CHECK(same_pixels(app.layers().layer(0), bottom));
    CHECK(shown(app, 60, 140) == kBlackPixel);
    CHECK(shown(app, 150, 140) == kBlackPixel);
    CHECK(shown(app, 150, 141) == kRedPixel);

    // A shape goes on it too, preview included.
    click_swatch(app, kBlueSwatch);
    click_tool(app, Tool::Ellipse);
    app.handle(Event::mouse_down(wx(120), wy(110), MouseButton::Left));
    app.handle(Event::mouse_move(wx(300), wy(200)));
    CHECK(count_colour(app.layers().layer(1), kBlue) == 0);
    CHECK(shown(app, 210, 155) == kBluePixel);
    app.handle(Event::mouse_up(wx(300), wy(200), MouseButton::Left));
    CHECK(app.layers().layer(1).get(210, 155) == kBlue);
    CHECK(shown(app, 210, 155) == kBluePixel);
    CHECK(same_pixels(app.layers().layer(0), bottom));
}

static void drawing_see_through_on_a_layer_shows_what_is_under_it() {
    App app;
    draw_red_block(app);
    click_add_layer(app);
    click_swatch(app, kBlueSwatch);
    drag(app, 120, 120, 179, 159); // a blue block inside the red one
    CHECK(shown(app, 150, 140) == kBluePixel);

    // A see-through line through the blue block rubs it out, and the red shows again.
    click_swatch(app, kTransparentSwatch);
    click_tool(app, Tool::Line);
    app.handle(Event::mouse_down(wx(110), wy(140), MouseButton::Left));
    app.handle(Event::mouse_move(wx(189), wy(140)));
    // The preview shows that already.
    CHECK(shown(app, 150, 140) == kRedPixel);
    CHECK(shown(app, 150, 141) == kBluePixel);
    CHECK(app.canvas().get(150, 140) == kBlue);
    app.handle(Event::mouse_up(wx(189), wy(140), MouseButton::Left));
    CHECK(app.canvas().get(150, 140) == kTransparent);
    CHECK(shown(app, 150, 140) == kRedPixel);
    CHECK(shown(app, 150, 141) == kBluePixel);
    CHECK(app.layers().layer(0).get(150, 140) == kRed);
}

static void fill_looks_only_at_the_layer_it_is_on() {
    App app;
    draw_red_block(app);
    const Canvas bottom = app.canvas();
    click_add_layer(app);
    click_swatch(app, kBlueSwatch);
    click_tool(app, Tool::Fill);

    // The new layer is one see-through area, so a click inside the red block fills all of it.
    click_canvas(app, 150, 140);
    CHECK(count_colour(app.canvas(), kBlue) == 640 * 480);
    CHECK(same_pixels(app.layers().layer(0), bottom));
    CHECK(shown(app, 5, 5) == kBluePixel);
    ctrl(app, Key::Z);
    CHECK(count_colour(app.canvas(), kTransparent) == 640 * 480);
    CHECK(shown(app, 150, 140) == kRedPixel);
}

static void eyedropper_takes_the_colour_that_is_seen() {
    App app;
    draw_red_block(app);
    click_add_layer(app);
    click_swatch(app, kBlueSwatch);
    drag(app, 120, 120, 179, 159); // a blue block on the new layer, inside the red one

    // Through the see-through part of the top layer: the red of the bottom one.
    click_tool(app, Tool::Eyedropper);
    click_canvas(app, 105, 105);
    CHECK(app.primary_colour() == kRed);
    // The white around the block, into the secondary colour.
    click_swatch(app, 0, MouseButton::Right);
    click_tool(app, Tool::Eyedropper);
    click_canvas(app, 50, 50, MouseButton::Right);
    CHECK(app.secondary_colour() == kWhite);
    // And the top layer where it covers.
    click_tool(app, Tool::Eyedropper);
    click_canvas(app, 150, 140);
    CHECK(app.primary_colour() == kBlue);
}

static void moving_and_deleting_on_a_layer_leave_it_see_through() {
    App app;
    draw_red_block(app);
    const Canvas bottom = app.canvas();
    click_add_layer(app);
    click_swatch(app, kBlueSwatch);
    drag(app, 120, 120, 179, 159); // 60 x 40 of blue on the new layer
    CHECK(app.secondary_colour() == kWhite);

    // Move the blue block 200 to the right: the hole is see-through, not white.
    click_tool(app, Tool::Select);
    drag(app, 110, 110, 189, 169);
    app.handle(Event::mouse_down(wx(150), wy(140), MouseButton::Left));
    app.handle(Event::mouse_move(wx(350), wy(140)));
    CHECK(app.selection().floating());
    CHECK(app.canvas().get(150, 140) == kTransparent);
    CHECK(shown(app, 150, 140) == kRedPixel);
    CHECK(shown(app, 105, 105) == kRedPixel);
    // The floating pixels show over the bottom layer, see-through parts included.
    CHECK(shown(app, 350, 140) == kBluePixel);
    CHECK(shown(app, 315, 115) == kWhitePixel);
    app.handle(Event::mouse_up(wx(350), wy(140), MouseButton::Left));
    click_canvas(app, 600, 400);
    CHECK(!app.selection().active());
    CHECK(count_colour(app.canvas(), kBlue) == 60 * 40);
    CHECK(count_colour(app.canvas(), kTransparent) == 640 * 480 - 60 * 40);
    CHECK(app.canvas().get(350, 140) == kBlue);
    CHECK(same_pixels(app.layers().layer(0), bottom));

    // Delete half of it: see-through again.
    drag(app, 320, 120, 349, 159);
    app.handle(Event::key_down(Key::Delete));
    CHECK(count_colour(app.canvas(), kBlue) == 30 * 40);
    CHECK(count_colour(app.canvas(), kTransparent) == 640 * 480 - 30 * 40);
    CHECK(shown(app, 330, 140) == kWhitePixel);

    // Cut the rest, and paste it: both on the top layer.
    drag(app, 350, 120, 379, 159);
    ctrl(app, Key::X);
    CHECK(count_colour(app.canvas(), kTransparent) == 640 * 480);
    ctrl(app, Key::V);
    click_tool(app, Tool::Pencil);
    CHECK(count_colour(app.canvas(), kBlue) == 30 * 40);
    CHECK(app.canvas().get(0, 0) == kBlue);
    CHECK(same_pixels(app.layers().layer(0), bottom));
}

static void the_bottom_layer_still_takes_the_secondary_colour() {
    // With one layer nothing has changed: a delete fills with the secondary colour.
    App app;
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    click_tool(app, Tool::Select);
    drag(app, 10, 10, 29, 19);
    app.handle(Event::key_down(Key::Delete));
    CHECK(count_colour(app.canvas(), kBlue) == 20 * 10);
}

static void resizing_resizes_every_layer() {
    App app;
    click_add_layer(app);
    click_swatch(app, kRedSwatch);
    drag(app, 600, 470, 639, 470); // 40 red pixels on the top layer, near the corner
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    const Canvas top = app.canvas();

    // The corner handle, 60 right and 40 down: blue new area on the bottom layer only.
    app.handle(Event::mouse_down(wx(640) + 3, wy(480) + 3, MouseButton::Left));
    app.handle(Event::mouse_move(wx(700) + 3, wy(520) + 3));
    app.handle(Event::mouse_up(wx(700) + 3, wy(520) + 3, MouseButton::Left));
    CHECK(app.layers().width() == 700);
    CHECK(app.layers().height() == 520);
    CHECK(app.layers().layer(0).width() == 700);
    CHECK(app.layers().layer(1).width() == 700);
    CHECK(app.layers().layer(1).height() == 520);
    CHECK(count_colour(app.layers().layer(0), kBlue) == 700 * 520 - 640 * 480);
    CHECK(count_colour(app.layers().layer(1), kTransparent) == 700 * 520 - 40);
    CHECK(shown(app, 690, 510) == kBluePixel);
    CHECK(shown(app, 620, 470) == kRedPixel);

    // Shrinking crops both, and Ctrl+Z brings both back.
    app.handle(Event::mouse_down(wx(700) + 3, wy(520) + 3, MouseButton::Left));
    app.handle(Event::mouse_move(wx(300) + 3, wy(200) + 3));
    app.handle(Event::mouse_up(wx(300) + 3, wy(200) + 3, MouseButton::Left));
    CHECK(app.layers().layer(0).width() == 300);
    CHECK(app.layers().layer(1).width() == 300);
    CHECK(app.layers().layer(1).height() == 200);
    CHECK(count_colour(app.layers().layer(1), kRed) == 0);
    ctrl(app, Key::Z);
    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 2);
    CHECK(app.layers().layer(0).width() == 640);
    CHECK(count_colour(app.layers().layer(0), kWhite) == 640 * 480);
    CHECK(same_pixels(app.layers().layer(1), top));
    ctrl(app, Key::Y);
    CHECK(app.layers().layer(1).width() == 700);
    CHECK(count_colour(app.layers().layer(1), kRed) == 40);
}

static void ctrl_z_takes_back_drawing_and_layers_in_turn() {
    App app;
    drag(app, 10, 10, 59, 10); // on the bottom layer
    const Canvas bottom = app.canvas();
    click_add_layer(app);
    CHECK(app.undo_steps() == 2);
    click_swatch(app, kRedSwatch);
    drag(app, 10, 20, 59, 20); // on the new one
    CHECK(app.undo_steps() == 3);

    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 2);
    CHECK(count_colour(app.canvas(), kTransparent) == 640 * 480);
    CHECK(same_pixels(app.layers().layer(0), bottom));

    ctrl(app, Key::Z);
    CHECK(app.needs_repaint());
    CHECK(app.layers().count() == 1);
    CHECK(same_pixels(app.canvas(), bottom));
    CHECK(app.undo_steps() == 1);
    CHECK(app.redo_steps() == 2);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel));
    CHECK(nothing_from(buffer, Toolbox::layer_mark_top(1), app.palette_top()));

    ctrl(app, Key::Z);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 1);

    ctrl(app, Key::Y);
    CHECK(same_pixels(app.canvas(), bottom));
    ctrl(app, Key::Y);
    CHECK(app.layers().count() == 2);
    CHECK(count_colour(app.canvas(), kTransparent) == 640 * 480);
    ctrl(app, Key::Y);
    CHECK(count_colour(app.canvas(), kRed) == 50);
    CHECK(same_pixels(app.layers().layer(0), bottom));
    CHECK(app.redo_steps() == 0);

    // Drawing after a layer is taken back goes on the layer under it, and the layer cannot come back.
    ctrl(app, Key::Z);
    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 1);
    drag(app, 10, 30, 59, 30);
    CHECK(app.layers().count() == 1);
    CHECK(count_colour(app.canvas(), kRed) == 50);
    ctrl(app, Key::Y);
    CHECK(app.layers().count() == 1);
}

static void a_new_layer_puts_the_selection_down_first() {
    App app;
    draw_red_block(app);
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 199, 179);
    drag(app, 150, 140, 350, 140); // the block floats, 200 to the right
    CHECK(app.selection().floating());

    click_add_layer(app);
    CHECK(!app.selection().active());
    CHECK(app.layers().count() == 2);
    // It landed on the layer it came from, and the move and the layer are two steps.
    CHECK(app.layers().layer(0).get(350, 140) == kRed);
    CHECK(app.layers().layer(0).get(150, 140) == kWhite);
    CHECK(count_colour(app.layers().layer(1), kTransparent) == 640 * 480);
    CHECK(app.undo_steps() == 3);
    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 1);
    CHECK(app.canvas().get(350, 140) == kRed);
    ctrl(app, Key::Z);
    CHECK(app.canvas().get(350, 140) == kWhite);
    CHECK(app.canvas().get(150, 140) == kRed);
}

static void taking_back_a_layer_drops_a_box_marked_on_it() {
    App app;
    click_add_layer(app);
    click_tool(app, Tool::Select);
    drag(app, 10, 10, 59, 39);
    CHECK(app.selection().active());
    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 1);
    CHECK(!app.selection().active());
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
}

static void click_layer_mark(App& app, int place, MouseButton button = MouseButton::Left) {
    click(app, Toolbox::kButtonLeft + Toolbox::kButtonSize / 2,
          Toolbox::layer_mark_top(place) + Toolbox::kLayerMarkHeight / 2, button);
}

static void layer_marks_are_found_under_the_mouse() {
    const int left = Toolbox::kButtonLeft;
    const int right = left + Toolbox::kButtonSize - 1;
    const int height = 560;
    for (int place = 0; place < 3; ++place) {
        const int top = Toolbox::layer_mark_top(place);
        const int bottom = top + Toolbox::kLayerMarkHeight - 1;
        CHECK(Toolbox::layer_mark_at(left, top, height, 3) == place);
        CHECK(Toolbox::layer_mark_at(right, bottom, height, 3) == place);
        CHECK(Toolbox::layer_mark_at(left - 1, top, height, 3) == -1);
        CHECK(Toolbox::layer_mark_at(right + 1, top, height, 3) == -1);
        // The rows between two marks belong to neither.
        CHECK(Toolbox::layer_mark_at(left, bottom + 1, height, 3) == -1);
        CHECK(Toolbox::layer_mark_at(left, top - 1, height, 3) == -1);
    }
    CHECK(Toolbox::layer_mark_top(0) > Toolbox::layer_button_top(LayerButton::Add) + Toolbox::kButtonSize);
    // There are no more marks than layers.
    CHECK(Toolbox::layer_mark_at(left, Toolbox::layer_mark_top(3), height, 3) == -1);
    CHECK(Toolbox::layer_mark_at(left, Toolbox::layer_mark_top(1), height, 1) == -1);
    CHECK(Toolbox::layer_mark_at(left, Toolbox::layer_mark_top(0), height, 1) == 0);
    // A column that ends before a mark's last row does not have that mark.
    const int second_bottom = Toolbox::layer_mark_top(1) + Toolbox::kLayerMarkHeight;
    CHECK(Toolbox::layer_mark_at(left, Toolbox::layer_mark_top(1), second_bottom, 3) == 1);
    CHECK(Toolbox::layer_mark_at(left, Toolbox::layer_mark_top(1), second_bottom - 1, 3) == -1);
    CHECK(Toolbox::layer_mark_at(left, Toolbox::layer_mark_top(0), second_bottom - 1, 3) == 0);
}

static void a_click_on_a_mark_chooses_its_layer() {
    App app;
    draw_red_block(app); // on the bottom layer: 100,100 to 199,179
    click_add_layer(app);
    click_swatch(app, kBlueSwatch);
    drag(app, 120, 120, 179, 159); // on the top layer
    const Canvas top = app.canvas();
    CHECK(app.layers().active_index() == 1);
    PixelBuffer buffer;
    app.paint(buffer);

    // The second mark is the bottom layer's.
    click_layer_mark(app, 1);
    CHECK(app.needs_repaint());
    CHECK(app.layers().active_index() == 0);
    CHECK(&app.canvas() == &app.layers().layer(0));
    CHECK(app.layers().count() == 2);
    CHECK(app.undo_steps() == 3);
    app.paint(buffer);
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kFacePixel));
    CHECK(layer_mark_is_painted(buffer, 1, Toolbox::kSelectedFacePixel));
    // The picture looks the same.
    CHECK(buffer.at(wx(150), wy(140)) == kBluePixel);
    CHECK(buffer.at(wx(105), wy(105)) == kRedPixel);

    // A black block drawn now goes on the bottom layer: under the blue one, over the red one.
    click_swatch(app, 0);
    app.handle(Event::mouse_down(wx(150), wy(130), MouseButton::Left));
    app.handle(Event::mouse_move(wx(219), wy(189)));
    // The preview shows it there already.
    CHECK(shown(app, 160, 140) == kBluePixel);
    CHECK(shown(app, 190, 170) == kBlackPixel);
    CHECK(shown(app, 210, 185) == kBlackPixel);
    CHECK(app.layers().layer(0).get(190, 170) == kRed);
    app.handle(Event::mouse_up(wx(219), wy(189), MouseButton::Left));
    CHECK(count_colour(app.layers().layer(0), kBlack) == 70 * 60);
    CHECK(same_pixels(app.layers().layer(1), top));
    CHECK(shown(app, 160, 140) == kBluePixel);
    CHECK(shown(app, 190, 170) == kBlackPixel);
    CHECK(shown(app, 210, 185) == kBlackPixel);
    CHECK(app.undo_steps() == 4);

    // A click on the mark of the layer already drawn on changes nothing.
    app.paint(buffer);
    click_layer_mark(app, 1);
    CHECK(!app.needs_repaint());
    CHECK(app.layers().active_index() == 0);
    // Nor does the middle button, or a click between two marks.
    click_layer_mark(app, 0, MouseButton::Middle);
    click(app, Toolbox::kButtonLeft + 5, Toolbox::layer_mark_top(0) + Toolbox::kLayerMarkHeight);
    click(app, Toolbox::kButtonLeft + 5, Toolbox::layer_mark_top(2) + 2);
    CHECK(!app.needs_repaint());
    CHECK(app.layers().active_index() == 0);

    // Back to the top layer.
    click_layer_mark(app, 0);
    CHECK(app.layers().active_index() == 1);
    CHECK(&app.canvas() == &app.layers().layer(1));
    app.paint(buffer);
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel));
    CHECK(layer_mark_is_painted(buffer, 1, Toolbox::kFacePixel));
    click_swatch(app, kRedSwatch);
    drag(app, 300, 300, 309, 309);
    CHECK(count_colour(app.layers().layer(1), kRed) == 100);
    CHECK(count_colour(app.layers().layer(0), kBlack) == 70 * 60);
}

static void choosing_a_layer_is_not_an_undo_step() {
    App app;
    drag(app, 10, 10, 59, 10); // on the bottom layer
    const Canvas bottom = app.canvas();
    click_add_layer(app);
    click_swatch(app, kRedSwatch);
    drag(app, 10, 20, 59, 20); // on the top one
    ctrl(app, Key::Z);
    CHECK(app.undo_steps() == 2);
    CHECK(app.redo_steps() == 1);

    click_layer_mark(app, 1);
    CHECK(app.undo_steps() == 2);
    CHECK(app.redo_steps() == 1);

    // Ctrl+Y brings the stroke back on the layer it was on, and the bottom one stays chosen.
    ctrl(app, Key::Y);
    CHECK(count_colour(app.layers().layer(1), kRed) == 50);
    CHECK(same_pixels(app.layers().layer(0), bottom));
    CHECK(app.layers().active_index() == 0);

    // Ctrl+Z takes it back there too, then the layer, then the first stroke.
    ctrl(app, Key::Z);
    CHECK(count_colour(app.layers().layer(1), kTransparent) == 640 * 480);
    CHECK(app.layers().active_index() == 0);
    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 1);
    CHECK(app.layers().active_index() == 0);
    CHECK(same_pixels(app.canvas(), bottom));
    ctrl(app, Key::Z);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    // Brought back, a layer is the one drawn on, as when it was added.
    ctrl(app, Key::Y);
    ctrl(app, Key::Y);
    CHECK(app.layers().count() == 2);
    CHECK(app.layers().active_index() == 1);
}

static void taking_back_a_layer_goes_back_to_the_one_drawn_on_before() {
    App app;
    click_add_layer(app);
    click_layer_mark(app, 1);
    CHECK(app.layers().active_index() == 0);
    // A new layer goes on top of them all, whichever is drawn on.
    click_add_layer(app);
    CHECK(app.layers().count() == 3);
    CHECK(app.layers().active_index() == 2);
    drag(app, 10, 10, 59, 10);
    CHECK(count_colour(app.layers().layer(2), kBlack) == 50);

    ctrl(app, Key::Z);
    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 2);
    CHECK(app.layers().active_index() == 0);
    drag(app, 10, 10, 59, 10);
    CHECK(count_colour(app.layers().layer(0), kBlack) == 50);
    CHECK(count_colour(app.layers().layer(1), kTransparent) == 640 * 480);
}

static void choosing_a_layer_puts_the_selection_down_first() {
    App app;
    click_add_layer(app);
    draw_red_block(app); // on the top layer
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 199, 179);
    drag(app, 150, 140, 350, 140); // the block floats, 200 to the right
    CHECK(app.selection().floating());

    // The mark of the layer it is on leaves it floating.
    click_layer_mark(app, 0);
    CHECK(app.selection().floating());

    click_layer_mark(app, 1);
    CHECK(!app.selection().active());
    CHECK(app.layers().active_index() == 0);
    // It landed on the layer it came from, as one step.
    CHECK(app.layers().layer(1).get(350, 140) == kRed);
    CHECK(app.layers().layer(1).get(150, 140) == kTransparent);
    CHECK(count_colour(app.layers().layer(1), kRed) == 100 * 80);
    CHECK(count_colour(app.layers().layer(0), kWhite) == 640 * 480);
    CHECK(app.undo_steps() == 3);
    ctrl(app, Key::Z);
    CHECK(app.layers().layer(1).get(150, 140) == kRed);
    CHECK(app.layers().layer(1).get(350, 140) == kTransparent);
    CHECK(app.layers().active_index() == 0);

    // A box that is only marked is dropped as well.
    drag(app, 10, 10, 59, 39);
    CHECK(app.selection().active());
    click_layer_mark(app, 0);
    CHECK(!app.selection().active());
}

static void the_hole_goes_by_the_layer_drawn_on() {
    App app;
    click_add_layer(app);
    click_add_layer(app);
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    CHECK(app.secondary_colour() == kBlue);
    click_tool(app, Tool::Select);

    // On the middle layer a delete leaves see-through pixels, which they were already.
    click_layer_mark(app, 1);
    CHECK(app.layers().active_index() == 1);
    drag(app, 10, 10, 29, 19);
    app.handle(Event::key_down(Key::Delete));
    CHECK(count_colour(app.layers().layer(1), kTransparent) == 640 * 480);

    // On the bottom layer it fills with the secondary colour, and so does the hole of a move.
    click_layer_mark(app, 2);
    CHECK(app.layers().active_index() == 0);
    drag(app, 10, 10, 29, 19);
    app.handle(Event::key_down(Key::Delete));
    CHECK(count_colour(app.layers().layer(0), kBlue) == 20 * 10);
    drag(app, 100, 100, 119, 109);
    drag(app, 105, 105, 305, 105);
    click_canvas(app, 600, 400);
    CHECK(app.layers().layer(0).get(105, 105) == kBlue);
    CHECK(app.layers().layer(0).get(305, 105) == kWhite);
    CHECK(count_colour(app.layers().layer(1), kTransparent) == 640 * 480);
    CHECK(count_colour(app.layers().layer(2), kTransparent) == 640 * 480);
}

static void a_selection_on_a_lower_layer_floats_under_the_layers_above() {
    App app;
    draw_red_block(app); // on the bottom layer: 100,100 to 199,179
    click_add_layer(app);
    click_swatch(app, kBlueSwatch);
    drag(app, 300, 100, 399, 179); // on the top layer, 200 to the right
    click_layer_mark(app, 1);

    // The red block, moved 150 to the right, is half under the blue one.
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 199, 179);
    app.handle(Event::mouse_down(wx(150), wy(140), MouseButton::Left));
    app.handle(Event::mouse_move(wx(300), wy(140)));
    CHECK(app.selection().floating());
    CHECK(shown(app, 270, 140) == kRedPixel);
    CHECK(shown(app, 320, 140) == kBluePixel);
    CHECK(shown(app, 150, 140) == kWhitePixel);
    app.handle(Event::mouse_up(wx(300), wy(140), MouseButton::Left));
    click_canvas(app, 600, 400);
    CHECK(app.layers().layer(0).get(320, 140) == kRed);
    CHECK(app.layers().layer(1).get(320, 140) == kBlue);
    CHECK(shown(app, 320, 140) == kBluePixel);
}

static void a_mark_that_does_not_fit_cannot_be_clicked() {
    App app;
    click_add_layer(app);
    click_add_layer(app);
    const int third_bottom = Toolbox::layer_mark_top(2) + Toolbox::kLayerMarkHeight;
    app.handle(Event::window_resized(800, third_bottom - 1 + Palette::kHeight));
    click_layer_mark(app, 2);
    CHECK(app.layers().active_index() == 2);
    click_layer_mark(app, 1);
    CHECK(app.layers().active_index() == 1);
    app.handle(Event::window_resized(800, third_bottom + Palette::kHeight));
    click_layer_mark(app, 2);
    CHECK(app.layers().active_index() == 0);
}

static void a_press_in_progress_keeps_the_layer_marks_waiting() {
    App app;
    click_add_layer(app);
    app.handle(Event::mouse_down(wx(10), wy(10), MouseButton::Left));
    click_layer_mark(app, 1, MouseButton::Right);
    app.handle(Event::mouse_move(Toolbox::kButtonLeft + 5, Toolbox::layer_mark_top(1) + 2));
    app.handle(Event::mouse_up(Toolbox::kButtonLeft + 5, Toolbox::layer_mark_top(1) + 2, MouseButton::Left));
    CHECK(app.layers().active_index() == 1);
    CHECK(!app.layers().hidden(0));
}

static void the_only_layer_cannot_be_deleted() {
    App app;
    drag(app, 10, 10, 59, 10);
    const Canvas picture = app.canvas();
    PixelBuffer buffer;
    app.paint(buffer);
    click_delete_layer(app);
    CHECK(!app.needs_repaint());
    CHECK(app.layers().count() == 1);
    CHECK(app.undo_steps() == 1);
    CHECK(same_pixels(app.canvas(), picture));
}

static void deleting_the_layer_drawn_on_and_bringing_it_back() {
    App app;
    draw_red_block(app); // on the bottom layer: 100,100 to 199,179
    const Canvas bottom = app.canvas();
    click_add_layer(app);
    click_swatch(app, kBlueSwatch);
    drag(app, 120, 120, 179, 159); // on the top layer
    const Canvas top = app.canvas();
    CHECK(app.undo_steps() == 3);

    click_delete_layer(app);
    CHECK(app.needs_repaint());
    CHECK(app.layers().count() == 1);
    CHECK(app.layers().active_index() == 0);
    CHECK(same_pixels(app.canvas(), bottom));
    CHECK(app.undo_steps() == 4);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(buffer.at(wx(150), wy(140)) == kRedPixel);
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel));
    CHECK(nothing_from(buffer, Toolbox::layer_mark_top(1), app.palette_top()));

    // Ctrl+Z brings it back, with what was on it, as the layer drawn on.
    ctrl(app, Key::Z);
    CHECK(app.needs_repaint());
    CHECK(app.layers().count() == 2);
    CHECK(app.layers().active_index() == 1);
    CHECK(same_pixels(app.layers().layer(1), top));
    CHECK(same_pixels(app.layers().layer(0), bottom));
    CHECK(app.undo_steps() == 3);
    CHECK(app.redo_steps() == 1);
    app.paint(buffer);
    CHECK(buffer.at(wx(150), wy(140)) == kBluePixel);
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel));
    CHECK(layer_mark_is_painted(buffer, 1, Toolbox::kFacePixel));

    // Ctrl+Y deletes it again, and Ctrl+Z goes on from there to what was done before.
    ctrl(app, Key::Y);
    CHECK(app.layers().count() == 1);
    CHECK(same_pixels(app.canvas(), bottom));
    ctrl(app, Key::Z);
    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 2);
    CHECK(count_colour(app.layers().layer(1), kTransparent) == 640 * 480);
    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 1);
    ctrl(app, Key::Z);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    for (int i = 0; i < 4; ++i) {
        ctrl(app, Key::Y);
    }
    CHECK(app.layers().count() == 1);
    CHECK(same_pixels(app.canvas(), bottom));
    CHECK(app.redo_steps() == 0);

    // The other mouse buttons delete nothing.
    ctrl(app, Key::Z);
    click_delete_layer(app, MouseButton::Right);
    click_delete_layer(app, MouseButton::Middle);
    CHECK(app.layers().count() == 2);
    // A delete is a new step: the one undone can no longer be brought back.
    click_layer_mark(app, 1);
    CHECK(app.redo_steps() == 1);
    click_delete_layer(app);
    CHECK(app.redo_steps() == 0);
    CHECK(app.layers().count() == 1);
    CHECK(same_pixels(app.canvas(), top));
}

static void deleting_a_layer_between_two_others() {
    App app;
    click_add_layer(app);
    click_swatch(app, kRedSwatch);
    drag(app, 10, 10, 59, 10); // red on the middle layer
    click_add_layer(app);
    click_swatch(app, kBlueSwatch);
    drag(app, 10, 20, 59, 20); // blue on the top layer
    const Canvas top = app.canvas();

    click_layer_mark(app, 1);
    const Canvas middle = app.canvas();
    click_delete_layer(app);
    CHECK(app.layers().count() == 2);
    // The layer under it is the one drawn on now, and the top layer is still on top.
    CHECK(app.layers().active_index() == 0);
    CHECK(count_colour(app.layers().layer(0), kWhite) == 640 * 480);
    CHECK(same_pixels(app.layers().layer(1), top));
    CHECK(shown(app, 30, 10) == kWhitePixel);
    CHECK(shown(app, 30, 20) == kBluePixel);

    // Drawing and choosing go on with the layers that are left.
    drag(app, 10, 30, 59, 30);
    CHECK(count_colour(app.layers().layer(0), kBlue) == 50);
    click_layer_mark(app, 0);
    CHECK(app.layers().active_index() == 1);

    // Ctrl+Z twice: the stroke, then the delete. The layer is back between the two, and
    // the top layer, chosen since, is still the one drawn on.
    ctrl(app, Key::Z);
    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 3);
    CHECK(same_pixels(app.layers().layer(1), middle));
    CHECK(same_pixels(app.layers().layer(2), top));
    CHECK(count_colour(app.layers().layer(0), kWhite) == 640 * 480);
    CHECK(app.layers().active_index() == 2);
    CHECK(shown(app, 30, 10) == kRedPixel);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel));
    CHECK(layer_mark_is_painted(buffer, 1, Toolbox::kFacePixel));
    CHECK(layer_mark_is_painted(buffer, 2, Toolbox::kFacePixel));
}

static void deleting_the_bottom_layer() {
    App app;
    draw_red_block(app); // on the bottom layer
    const Canvas bottom = app.canvas();
    click_add_layer(app);
    click_swatch(app, kBlueSwatch);
    drag(app, 120, 120, 179, 159); // on the top layer
    const Canvas top = app.canvas();

    click_layer_mark(app, 1);
    click_delete_layer(app);
    // The layer that was above it is the bottom one now, and the one drawn on.
    CHECK(app.layers().count() == 1);
    CHECK(app.layers().active_index() == 0);
    CHECK(same_pixels(app.canvas(), top));
    // Where it is see-through, there is nothing left to show: the checkerboard.
    CHECK(shown(app, 150, 140) == kBluePixel);
    CHECK(shown(app, 0, 0) == kWhitePixel);
    CHECK(shown(app, 8, 0) == 0xFFC0C0C0);
    CHECK(shown(app, 108, 100) == 0xFFC0C0C0);

    // A box marked on it does not outlast the bottom layer coming back under it.
    click_tool(app, Tool::Select);
    drag(app, 10, 10, 59, 39);
    CHECK(app.selection().active());
    ctrl(app, Key::Z);
    CHECK(!app.selection().active());
    CHECK(app.layers().count() == 2);
    CHECK(app.layers().active_index() == 0);
    CHECK(same_pixels(app.layers().layer(0), bottom));
    CHECK(same_pixels(app.layers().layer(1), top));
    CHECK(shown(app, 108, 100) == kRedPixel);
}

static void deleting_a_layer_puts_the_selection_down_first() {
    App app;
    click_add_layer(app);
    draw_red_block(app); // on the top layer
    const Canvas drawn = app.canvas();
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 199, 179);
    drag(app, 150, 140, 350, 140); // the block floats, 200 to the right
    CHECK(app.selection().floating());

    click_delete_layer(app);
    CHECK(!app.selection().active());
    CHECK(app.layers().count() == 1);
    CHECK(count_colour(app.canvas(), kWhite) == 640 * 480);
    // The move and the delete are two steps.
    CHECK(app.undo_steps() == 4);
    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 2);
    CHECK(app.layers().layer(1).get(350, 140) == kRed);
    CHECK(app.layers().layer(1).get(150, 140) == kTransparent);
    ctrl(app, Key::Z);
    CHECK(same_pixels(app.layers().layer(1), drawn));
}

static void a_cut_on_a_layer_is_one_undo_step() {
    App app;
    draw_red_block(app); // on the bottom layer: 100,100 to 199,179
    const Canvas bottom = app.canvas();
    click_add_layer(app);
    click_swatch(app, kBlueSwatch);
    drag(app, 120, 120, 179, 159); // on the top layer
    const Canvas top = app.canvas();
    click_tool(app, Tool::Select);
    drag(app, 150, 100, 220, 200); // the right half of the blue block
    CHECK(app.undo_steps() == 3);

    // The box is see-through again, and the layer under it is not touched.
    ctrl(app, Key::X);
    CHECK(count_colour(app.canvas(), kBlue) == 30 * 40);
    CHECK(count_colour(app.canvas(), kTransparent) == 640 * 480 - 30 * 40);
    CHECK(same_pixels(app.layers().layer(0), bottom));
    CHECK(shown(app, 160, 140) == kRedPixel);
    CHECK(app.undo_steps() == 4);

    // Ctrl+Z brings back what was cut, on its own layer, and keeps the copy.
    ctrl(app, Key::Z);
    CHECK(same_pixels(app.layers().layer(1), top));
    CHECK(same_pixels(app.layers().layer(0), bottom));
    CHECK(shown(app, 160, 140) == kBluePixel);
    CHECK(app.clipboard().width == 71);
    CHECK(app.undo_steps() == 3);
    CHECK(app.redo_steps() == 1);
    ctrl(app, Key::Y);
    CHECK(count_colour(app.canvas(), kBlue) == 30 * 40);
    CHECK(same_pixels(app.layers().layer(0), bottom));

    // And the steps before the cut are still there: the block, then the layer.
    ctrl(app, Key::Z);
    ctrl(app, Key::Z);
    CHECK(count_colour(app.canvas(), kTransparent) == 640 * 480);
    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 1);
    CHECK(same_pixels(app.canvas(), bottom));
}

static void a_layer_deleted_before_a_cut_can_still_be_brought_back() {
    App app;
    draw_red_block(app); // on the bottom layer: 100,100 to 199,179
    const Canvas bottom = app.canvas();
    click_add_layer(app);
    click_swatch(app, kBlueSwatch);
    drag(app, 120, 120, 179, 159); // on the top layer
    const Canvas top = app.canvas();
    click_delete_layer(app);
    CHECK(app.layers().count() == 1);
    CHECK(app.undo_steps() == 4);

    // A cut on the layer that is left, which takes the secondary colour.
    click_tool(app, Tool::Select);
    drag(app, 90, 90, 149, 139);
    ctrl(app, Key::X);
    CHECK(app.canvas().get(120, 120) == kWhite);
    CHECK(count_colour(app.canvas(), kRed) == 100 * 80 - 50 * 40);
    CHECK(app.undo_steps() == 5);

    // The cut is taken back first, and then the delete of the layer.
    ctrl(app, Key::Z);
    CHECK(same_pixels(app.canvas(), bottom));
    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 2);
    CHECK(app.layers().active_index() == 1);
    CHECK(same_pixels(app.layers().layer(1), top));
    CHECK(same_pixels(app.layers().layer(0), bottom));
}

static void a_paste_on_a_layer_is_one_undo_step() {
    App app;
    draw_red_block(app); // on the bottom layer: 100,100 to 199,179
    const Canvas bottom = app.canvas();
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 139, 129);
    ctrl(app, Key::C);
    click_add_layer(app);
    const Canvas top = app.canvas();
    CHECK(app.undo_steps() == 2);

    // Pasted on the top layer and moved: nothing is changed yet.
    ctrl(app, Key::V);
    drag(app, 10, 10, 310, 210);
    CHECK(app.selection().floating());
    CHECK(same_pixels(app.layers().layer(1), top));
    CHECK(app.undo_steps() == 2);

    // A new layer puts it down first, on the layer it was pasted on: the
    // paste and the layer are two steps.
    click_add_layer(app);
    CHECK(!app.selection().active());
    CHECK(app.layers().count() == 3);
    CHECK(count_colour(app.layers().layer(1), kRed) == 40 * 30);
    CHECK(app.layers().layer(1).get(300, 200) == kRed);
    CHECK(count_colour(app.layers().layer(2), kTransparent) == 640 * 480);
    CHECK(same_pixels(app.layers().layer(0), bottom));
    CHECK(app.undo_steps() == 4);

    // Ctrl+Z takes back the layer, and then the paste, on its own layer.
    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 2);
    CHECK(count_colour(app.layers().layer(1), kRed) == 40 * 30);
    ctrl(app, Key::Z);
    CHECK(same_pixels(app.layers().layer(1), top));
    CHECK(same_pixels(app.layers().layer(0), bottom));
    CHECK(app.undo_steps() == 2);
    ctrl(app, Key::Y);
    CHECK(app.layers().layer(1).get(300, 200) == kRed);
    CHECK(same_pixels(app.layers().layer(0), bottom));
}

static void a_layer_deleted_before_a_paste_can_still_be_brought_back() {
    App app;
    draw_red_block(app); // on the bottom layer: 100,100 to 199,179
    const Canvas bottom = app.canvas();
    click_add_layer(app);
    click_swatch(app, kBlueSwatch);
    drag(app, 120, 120, 179, 159); // on the top layer
    const Canvas top = app.canvas();
    click_tool(app, Tool::Select);
    drag(app, 120, 120, 149, 139);
    ctrl(app, Key::C);
    click_delete_layer(app);
    CHECK(app.layers().count() == 1);
    CHECK(app.undo_steps() == 4);

    // What was copied from the deleted layer, pasted on the one that is left.
    ctrl(app, Key::V);
    click_tool(app, Tool::Pencil);
    CHECK(count_colour(app.canvas(), kBlue) == 30 * 20);
    CHECK(app.undo_steps() == 5);

    // The paste is taken back first, and then the delete of the layer.
    ctrl(app, Key::Z);
    CHECK(same_pixels(app.canvas(), bottom));
    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 2);
    CHECK(same_pixels(app.layers().layer(1), top));
    CHECK(same_pixels(app.layers().layer(0), bottom));
}

static void a_press_in_progress_keeps_the_delete_button_waiting() {
    App app;
    click_add_layer(app);
    app.handle(Event::mouse_down(wx(10), wy(10), MouseButton::Left));
    click_delete_layer(app, MouseButton::Right);
    app.handle(Event::mouse_move(Toolbox::kButtonLeft + 5, Toolbox::layer_button_top(LayerButton::Delete) + 5));
    app.handle(Event::mouse_up(Toolbox::kButtonLeft + 5, Toolbox::layer_button_top(LayerButton::Delete) + 5, MouseButton::Left));
    CHECK(app.layers().count() == 2);
}

static const std::uint32_t kCheckerDarkPixel = 0xFFC0C0C0;

static void a_hidden_mark_has_a_dashed_frame() {
    // Dashes and gaps both, along the long sides and the short ones.
    int ink = 0;
    int gaps = 0;
    for (int x = 0; x < Toolbox::kButtonSize; ++x) {
        (Toolbox::hidden_mark_frame_has_ink(x, 0) ? ink : gaps) += 1;
    }
    CHECK(ink == Toolbox::kButtonSize / 2);
    CHECK(gaps == Toolbox::kButtonSize / 2);
    CHECK(Toolbox::hidden_mark_frame_has_ink(0, 0));
    CHECK(Toolbox::hidden_mark_frame_has_ink(1, 0));
    CHECK(!Toolbox::hidden_mark_frame_has_ink(2, 0));
    CHECK(!Toolbox::hidden_mark_frame_has_ink(3, 0));
    CHECK(Toolbox::hidden_mark_frame_has_ink(4, 0));
    CHECK(!Toolbox::hidden_mark_frame_has_ink(0, 2));
    CHECK(Toolbox::hidden_mark_frame_has_ink(0, 4));
    CHECK(Toolbox::kBackgroundPixel != Toolbox::kFramePixel);
}

static void a_right_click_on_a_mark_hides_its_layer_and_shows_it_again() {
    App app;
    draw_red_block(app); // on the bottom layer: 100,100 to 199,179
    const Canvas bottom = app.canvas();
    click_add_layer(app);
    click_swatch(app, kBlueSwatch);
    drag(app, 120, 120, 179, 159); // on the top layer
    const Canvas top = app.canvas();
    ctrl(app, Key::Z);
    ctrl(app, Key::Y);
    ctrl(app, Key::Z); // one step to bring back, to see that it is kept
    ctrl(app, Key::Y);
    ctrl(app, Key::Z);
    CHECK(app.undo_steps() == 2);
    CHECK(app.redo_steps() == 1);
    ctrl(app, Key::Y);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(buffer.at(wx(150), wy(140)) == kBluePixel);

    // The top layer hidden: the red block under it shows whole.
    click_layer_mark(app, 0, MouseButton::Right);
    CHECK(app.needs_repaint());
    CHECK(app.layers().hidden(1));
    CHECK(!app.layers().hidden(0));
    app.paint(buffer);
    CHECK(buffer.at(wx(150), wy(140)) == kRedPixel);
    CHECK(buffer.at(wx(125), wy(125)) == kRedPixel);
    // Its mark has the dashed frame, and still the white face: it is the layer drawn on.
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel, true));
    CHECK(layer_mark_is_painted(buffer, 1, Toolbox::kFacePixel));
    // Nothing else changed: not the pixels, the layer drawn on, or the steps.
    CHECK(same_pixels(app.layers().layer(1), top));
    CHECK(same_pixels(app.layers().layer(0), bottom));
    CHECK(app.layers().active_index() == 1);
    CHECK(app.layers().count() == 2);
    CHECK(app.undo_steps() == 3);

    // The bottom layer hidden too: the checkerboard.
    click_layer_mark(app, 1, MouseButton::Right);
    CHECK(app.layers().hidden(0));
    app.paint(buffer);
    CHECK(buffer.at(wx(150), wy(140)) == kCheckerDarkPixel);
    CHECK(buffer.at(wx(108), wy(100)) == kCheckerDarkPixel);
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel, true));
    CHECK(layer_mark_is_painted(buffer, 1, Toolbox::kFacePixel, true));
    CHECK(app.layers().active_index() == 1);

    // The top one shown again, over nothing.
    click_layer_mark(app, 0, MouseButton::Right);
    CHECK(!app.layers().hidden(1));
    app.paint(buffer);
    CHECK(buffer.at(wx(150), wy(140)) == kBluePixel);
    CHECK(buffer.at(wx(108), wy(100)) == kCheckerDarkPixel);
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel));
    CHECK(layer_mark_is_painted(buffer, 1, Toolbox::kFacePixel, true));

    // And the bottom one: everything is as it was.
    click_layer_mark(app, 1, MouseButton::Right);
    app.paint(buffer);
    CHECK(buffer.at(wx(150), wy(140)) == kBluePixel);
    CHECK(buffer.at(wx(108), wy(100)) == kRedPixel);
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel));
    CHECK(layer_mark_is_painted(buffer, 1, Toolbox::kFacePixel));
    CHECK(same_pixels(app.layers().layer(1), top));
    CHECK(same_pixels(app.layers().layer(0), bottom));

    // Hiding and showing are not steps, and keep what can be brought back.
    ctrl(app, Key::Z);
    click_layer_mark(app, 0, MouseButton::Right);
    click_layer_mark(app, 0, MouseButton::Right);
    CHECK(app.undo_steps() == 2);
    CHECK(app.redo_steps() == 1);

    // The middle button, a right click between two marks or where there is no mark: nothing.
    app.paint(buffer);
    click_layer_mark(app, 0, MouseButton::Middle);
    click(app, Toolbox::kButtonLeft + 5, Toolbox::layer_mark_top(0) + Toolbox::kLayerMarkHeight, MouseButton::Right);
    click(app, Toolbox::kButtonLeft + 5, Toolbox::layer_mark_top(2) + 2, MouseButton::Right);
    CHECK(!app.needs_repaint());
    CHECK(!app.layers().hidden(0));
    CHECK(!app.layers().hidden(1));
}

static void hiding_the_layers_above_shows_what_is_drawn_under_them() {
    App app;
    click_add_layer(app);
    draw_red_block(app); // on the top layer: 100,100 to 199,179
    click_layer_mark(app, 1);
    click_layer_mark(app, 0, MouseButton::Right);
    CHECK(app.layers().active_index() == 0);
    CHECK(app.layers().hidden(1));

    // A stroke on the bottom layer, where the red block would cover it.
    click_swatch(app, 0);
    click_tool(app, Tool::Pencil);
    drag(app, 110, 140, 189, 140);
    CHECK(count_colour(app.layers().layer(0), kBlack) == 80);
    CHECK(shown(app, 150, 140) == kBlackPixel);
    CHECK(shown(app, 150, 141) == kWhitePixel);
    // The eyedropper takes what is seen, so not the hidden layer's red.
    click_tool(app, Tool::Eyedropper);
    click_canvas(app, 150, 150);
    CHECK(app.primary_colour() == kWhite);

    click_layer_mark(app, 0, MouseButton::Right);
    CHECK(shown(app, 150, 140) == kRedPixel);
    CHECK(app.layers().layer(0).get(150, 140) == kBlack);
}

static void nothing_is_drawn_on_a_hidden_layer() {
    App app;
    draw_red_block(app); // on the bottom layer: 100,100 to 199,179
    const Canvas bottom = app.canvas();
    click_add_layer(app);
    click_swatch(app, kBlueSwatch);
    drag(app, 120, 120, 179, 159); // on the top layer
    const Canvas top = app.canvas();
    click_tool(app, Tool::Select);
    drag(app, 120, 120, 139, 139);
    ctrl(app, Key::C);
    click_canvas(app, 600, 400);
    CHECK(!app.clipboard().empty());
    click_layer_mark(app, 0, MouseButton::Right);
    const std::size_t steps = app.undo_steps();
    PixelBuffer buffer;
    app.paint(buffer);

    // Every tool that draws, the select tool, a paste and the Delete key.
    for (const Tool tool : {Tool::Pencil, Tool::Line, Tool::Rectangle, Tool::Ellipse, Tool::Fill, Tool::Select}) {
        click_tool(app, tool);
        app.paint(buffer);
        app.handle(Event::mouse_down(wx(300), wy(300), MouseButton::Left));
        app.handle(Event::mouse_move(wx(340), wy(330)));
        CHECK(!app.needs_repaint());
        CHECK(!app.selection().active());
        app.handle(Event::mouse_up(wx(340), wy(330), MouseButton::Left));
        drag(app, 310, 310, 400, 400, MouseButton::Right);
        CHECK(!app.needs_repaint());
        CHECK(app.tool() == tool);
    }
    ctrl(app, Key::V);
    app.handle(Event::key_down(Key::Delete));
    ctrl(app, Key::X);
    CHECK(!app.needs_repaint());
    CHECK(!app.selection().active());
    CHECK(app.tool() == Tool::Select);
    CHECK(app.undo_steps() == steps);
    CHECK(same_pixels(app.layers().layer(1), top));
    CHECK(same_pixels(app.layers().layer(0), bottom));

    // A press that did nothing does not hold up the next one.
    click_tool(app, Tool::Pencil);
    CHECK(app.tool() == Tool::Pencil);

    // The eyedropper still works, on what is seen.
    click_tool(app, Tool::Eyedropper);
    click_canvas(app, 150, 140);
    CHECK(app.primary_colour() == kRed);
    CHECK(app.tool() == Tool::Pencil);

    // On another layer, one that is not hidden, the tools draw as ever.
    click_layer_mark(app, 1);
    drag(app, 300, 300, 349, 300);
    CHECK(count_colour(app.layers().layer(0), kRed) == 100 * 80 + 50);
    CHECK(same_pixels(app.layers().layer(1), top));
    ctrl(app, Key::Z);

    // And on this one once it is shown again.
    click_layer_mark(app, 0);
    click_layer_mark(app, 0, MouseButton::Right);
    CHECK(!app.layers().hidden(1));
    drag(app, 300, 300, 349, 300);
    CHECK(count_colour(app.layers().layer(1), kRed) == 50);
    ctrl(app, Key::V);
    CHECK(app.selection().floating());
}

static void hiding_the_layer_drawn_on_puts_the_selection_down_first() {
    App app;
    click_add_layer(app);
    draw_red_block(app); // on the top layer
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 199, 179);
    drag(app, 150, 140, 350, 140); // the block floats, 200 to the right
    CHECK(app.selection().floating());

    // Hiding another layer leaves it floating.
    click_layer_mark(app, 1, MouseButton::Right);
    CHECK(app.layers().hidden(0));
    CHECK(app.selection().floating());
    CHECK(app.undo_steps() == 2);

    // Hiding its own layer puts it down, as one step.
    click_layer_mark(app, 0, MouseButton::Right);
    CHECK(app.layers().hidden(1));
    CHECK(!app.selection().active());
    CHECK(app.layers().layer(1).get(350, 140) == kRed);
    CHECK(app.layers().layer(1).get(150, 140) == kTransparent);
    CHECK(app.undo_steps() == 3);

    // Ctrl+Z takes the move back, though it cannot be seen.
    ctrl(app, Key::Z);
    CHECK(app.layers().layer(1).get(150, 140) == kRed);
    CHECK(app.layers().layer(1).get(350, 140) == kTransparent);
    CHECK(app.layers().hidden(1));
    CHECK(shown(app, 150, 140) == kCheckerDarkPixel);
}

static void a_deleted_hidden_layer_comes_back_hidden() {
    App app;
    click_add_layer(app);
    draw_red_block(app);
    const Canvas top = app.canvas();
    click_layer_mark(app, 0, MouseButton::Right);
    click_delete_layer(app);
    CHECK(app.layers().count() == 1);
    CHECK(!app.layers().hidden(0));
    ctrl(app, Key::Z);
    CHECK(app.layers().count() == 2);
    CHECK(app.layers().hidden(1));
    CHECK(app.layers().active_index() == 1);
    CHECK(same_pixels(app.layers().layer(1), top));
    CHECK(shown(app, 150, 140) == kWhitePixel);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel, true));

    // A new layer is never hidden, and is the one drawn on.
    click_add_layer(app);
    CHECK(app.layers().count() == 3);
    CHECK(!app.layers().hidden(2));
    CHECK(app.layers().hidden(1));
    drag(app, 300, 300, 309, 309);
    CHECK(count_colour(app.layers().layer(2), kRed) == 100);
}

static void the_four_layer_buttons_are_found_under_the_mouse() {
    const int left = Toolbox::kButtonLeft;
    const int right = left + Toolbox::kButtonSize - 1;
    const int height = 560;
    CHECK(Toolbox::kLayerButtonCount == 4);
    for (int index = 0; index < Toolbox::kLayerButtonCount; ++index) {
        const LayerButton button = Toolbox::layer_button(index);
        const int top = Toolbox::layer_button_top(button);
        const int bottom = top + Toolbox::kButtonSize - 1;
        CHECK(Toolbox::layer_button_at(left, top, height) == index);
        CHECK(Toolbox::layer_button_at(right, bottom, height) == index);
        CHECK(Toolbox::layer_button_at(left - 1, top, height) == -1);
        CHECK(Toolbox::layer_button_at(right + 1, top, height) == -1);
        CHECK(Toolbox::layer_button_at(left, top - 1, height) == -1);
        CHECK(Toolbox::layer_button_at(left, bottom + 1, height) == -1);
        // A column that ends before the button's last row does not have it.
        CHECK(Toolbox::layer_button_at(left, top, bottom + 1) == index);
        CHECK(Toolbox::layer_button_at(left, top, bottom) == -1);
        CHECK(Toolbox::layer_mark_at(left, top, height, 3) == -1);
    }
    // Add, delete, up, down, from the top, and then the marks.
    CHECK(Toolbox::layer_button(0) == LayerButton::Add);
    CHECK(Toolbox::layer_button(1) == LayerButton::Delete);
    CHECK(Toolbox::layer_button(2) == LayerButton::MoveUp);
    CHECK(Toolbox::layer_button(3) == LayerButton::MoveDown);
    CHECK(Toolbox::layer_button_top(LayerButton::MoveUp) > Toolbox::layer_button_top(LayerButton::Delete));
    CHECK(Toolbox::layer_button_top(LayerButton::MoveDown) > Toolbox::layer_button_top(LayerButton::MoveUp));
    CHECK(Toolbox::layer_mark_top(0) > Toolbox::layer_button_top(LayerButton::MoveDown) + Toolbox::kButtonSize - 1);

    // Each has an icon of its own.
    for (int a = 0; a < Toolbox::kLayerButtonCount; ++a) {
        for (int b = a + 1; b < Toolbox::kLayerButtonCount; ++b) {
            int differing = 0;
            for (int y = 0; y < Toolbox::kIconSize; ++y) {
                for (int x = 0; x < Toolbox::kIconSize; ++x) {
                    differing += Toolbox::layer_icon_has_ink(Toolbox::layer_button(a), x, y) !=
                                         Toolbox::layer_icon_has_ink(Toolbox::layer_button(b), x, y)
                                     ? 1
                                     : 0;
                }
            }
            CHECK(differing > 0);
        }
    }
    CHECK(!Toolbox::layer_icon_has_ink(LayerButton::MoveUp, -1, 0));
    CHECK(!Toolbox::layer_icon_has_ink(LayerButton::MoveDown, 0, Toolbox::kIconSize));
}

static void a_layer_button_that_would_do_nothing_is_dim() {
    const std::uint32_t dark = Toolbox::kIconPixel;
    const std::uint32_t dim = Toolbox::kDimIconPixel;
    App app;
    PixelBuffer buffer;
    app.paint(buffer);
    // One layer: it cannot be deleted or moved.
    CHECK(layer_button_is_painted(buffer, LayerButton::Add, dark));
    CHECK(layer_button_is_painted(buffer, LayerButton::Delete, dim));
    CHECK(layer_button_is_painted(buffer, LayerButton::MoveUp, dim));
    CHECK(layer_button_is_painted(buffer, LayerButton::MoveDown, dim));
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel));

    // Two, drawing on the top one: it can go down, not up.
    click_add_layer(app);
    app.paint(buffer);
    CHECK(layer_button_is_painted(buffer, LayerButton::Add, dark));
    CHECK(layer_button_is_painted(buffer, LayerButton::Delete, dark));
    CHECK(layer_button_is_painted(buffer, LayerButton::MoveUp, dim));
    CHECK(layer_button_is_painted(buffer, LayerButton::MoveDown, dark));

    // Drawing on the bottom one: up, not down.
    click_layer_mark(app, 1);
    app.paint(buffer);
    CHECK(layer_button_is_painted(buffer, LayerButton::Delete, dark));
    CHECK(layer_button_is_painted(buffer, LayerButton::MoveUp, dark));
    CHECK(layer_button_is_painted(buffer, LayerButton::MoveDown, dim));

    // Three, drawing on the middle one: either way.
    click_add_layer(app);
    click_layer_mark(app, 1);
    app.paint(buffer);
    CHECK(layer_button_is_painted(buffer, LayerButton::MoveUp, dark));
    CHECK(layer_button_is_painted(buffer, LayerButton::MoveDown, dark));

    // One row too short for the last button: it is not there, and the one above it is.
    const int bottom = Toolbox::layer_button_top(LayerButton::MoveDown) + Toolbox::kButtonSize;
    app.handle(Event::window_resized(800, bottom - 1 + Palette::kHeight));
    app.paint(buffer);
    CHECK(layer_button_is_painted(buffer, LayerButton::MoveUp, dark));
    CHECK(nothing_from(buffer, Toolbox::layer_button_top(LayerButton::MoveUp) + Toolbox::kButtonSize,
                       app.palette_top()));
    click_layer_button(app, LayerButton::MoveDown);
    CHECK(app.layers().active_index() == 1);
}

static void moving_the_layer_drawn_on_down_and_up() {
    App app;
    draw_red_block(app); // on the bottom layer: 100,100 to 199,179
    const Canvas white = app.canvas();
    click_add_layer(app);
    click_swatch(app, kBlueSwatch);
    drag(app, 120, 120, 179, 159); // on the top layer
    const Canvas blue = app.canvas();
    CHECK(app.undo_steps() == 3);
    PixelBuffer buffer;
    app.paint(buffer);

    // Up from the top: nowhere to go.
    click_layer_button(app, LayerButton::MoveUp);
    CHECK(!app.needs_repaint());
    CHECK(app.undo_steps() == 3);
    CHECK(app.layers().active_index() == 1);

    // Down: the blue layer is under the white one with the red block, which covers it.
    click_layer_button(app, LayerButton::MoveDown);
    CHECK(app.needs_repaint());
    CHECK(app.layers().count() == 2);
    CHECK(app.layers().active_index() == 0);
    CHECK(same_pixels(app.layers().layer(0), blue));
    CHECK(same_pixels(app.layers().layer(1), white));
    CHECK(&app.canvas() == &app.layers().layer(0));
    CHECK(app.undo_steps() == 4);
    app.paint(buffer);
    CHECK(buffer.at(wx(150), wy(140)) == kRedPixel);
    CHECK(buffer.at(wx(50), wy(50)) == kWhitePixel);
    // The white mark went down a place with it.
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kFacePixel));
    CHECK(layer_mark_is_painted(buffer, 1, Toolbox::kSelectedFacePixel));

    // Down from the bottom: nowhere to go.
    click_layer_button(app, LayerButton::MoveDown);
    CHECK(!app.needs_repaint());
    CHECK(app.undo_steps() == 4);
    // The other mouse buttons move nothing.
    click_layer_button(app, LayerButton::MoveUp, MouseButton::Right);
    click_layer_button(app, LayerButton::MoveUp, MouseButton::Middle);
    CHECK(app.layers().active_index() == 0);
    CHECK(app.undo_steps() == 4);

    // It is still the layer drawn on: a stroke goes on it, under the white layer.
    drag(app, 300, 300, 349, 300);
    CHECK(count_colour(app.layers().layer(0), kBlue) == 60 * 40 + 50);
    CHECK(same_pixels(app.layers().layer(1), white));
    CHECK(shown(app, 320, 300) == kWhitePixel);

    // Ctrl+Z: the stroke, then the move.
    ctrl(app, Key::Z);
    ctrl(app, Key::Z);
    CHECK(app.needs_repaint());
    CHECK(app.layers().active_index() == 1);
    CHECK(same_pixels(app.layers().layer(0), white));
    CHECK(same_pixels(app.layers().layer(1), blue));
    CHECK(shown(app, 150, 140) == kBluePixel);
    CHECK(app.undo_steps() == 3);
    CHECK(app.redo_steps() == 2);
    // Ctrl+Y: the move, then the stroke on the moved layer.
    ctrl(app, Key::Y);
    CHECK(app.layers().active_index() == 0);
    CHECK(same_pixels(app.layers().layer(0), blue));
    ctrl(app, Key::Y);
    CHECK(count_colour(app.layers().layer(0), kBlue) == 60 * 40 + 50);
    CHECK(same_pixels(app.layers().layer(1), white));

    // Up again: the blue layer is back on top, stroke and all.
    click_layer_button(app, LayerButton::MoveUp);
    CHECK(app.layers().active_index() == 1);
    CHECK(count_colour(app.layers().layer(1), kBlue) == 60 * 40 + 50);
    CHECK(shown(app, 150, 140) == kBluePixel);
    CHECK(shown(app, 320, 300) == kBluePixel);
    CHECK(app.undo_steps() == 6);

    // A move is a new step: what was undone before it cannot be brought back.
    ctrl(app, Key::Z);
    CHECK(app.redo_steps() == 1);
    click_layer_mark(app, 0);
    click_layer_mark(app, 1);
    CHECK(app.redo_steps() == 1);
    click_layer_button(app, LayerButton::MoveUp);
    CHECK(app.redo_steps() == 0);
    CHECK(app.layers().active_index() == 1);
}

static void moving_a_layer_among_three() {
    App app;
    click_add_layer(app);
    click_swatch(app, kRedSwatch);
    drag(app, 10, 10, 59, 10); // red on the middle layer
    click_add_layer(app);
    click_swatch(app, kBlueSwatch);
    drag(app, 10, 10, 59, 10); // blue over it on the top layer
    CHECK(shown(app, 30, 10) == kBluePixel);

    // The middle layer up: its red stroke covers the blue one.
    click_layer_mark(app, 1);
    click_layer_button(app, LayerButton::MoveUp);
    CHECK(app.layers().active_index() == 2);
    CHECK(count_colour(app.layers().layer(2), kRed) == 50);
    CHECK(count_colour(app.layers().layer(1), kBlue) == 50);
    CHECK(shown(app, 30, 10) == kRedPixel);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kSelectedFacePixel));
    CHECK(layer_mark_is_painted(buffer, 1, Toolbox::kFacePixel));
    CHECK(layer_mark_is_painted(buffer, 2, Toolbox::kFacePixel));

    // With another layer chosen, Ctrl+Z still puts the two back, and that layer stays chosen.
    click_layer_mark(app, 2);
    CHECK(app.layers().active_index() == 0);
    ctrl(app, Key::Z);
    CHECK(app.layers().active_index() == 0);
    CHECK(count_colour(app.layers().layer(1), kRed) == 50);
    CHECK(count_colour(app.layers().layer(2), kBlue) == 50);
    CHECK(shown(app, 30, 10) == kBluePixel);
}

static void a_hidden_layer_moves_and_stays_hidden() {
    App app;
    click_add_layer(app);
    draw_red_block(app);
    click_layer_mark(app, 0, MouseButton::Right);
    CHECK(app.layers().hidden(1));
    click_layer_button(app, LayerButton::MoveDown);
    CHECK(app.layers().active_index() == 0);
    CHECK(app.layers().hidden(0));
    CHECK(!app.layers().hidden(1));
    CHECK(count_colour(app.layers().layer(0), kRed) == 100 * 80);
    PixelBuffer buffer;
    app.paint(buffer);
    CHECK(layer_mark_is_painted(buffer, 0, Toolbox::kFacePixel));
    CHECK(layer_mark_is_painted(buffer, 1, Toolbox::kSelectedFacePixel, true));
    ctrl(app, Key::Z);
    CHECK(app.layers().hidden(1));
    CHECK(!app.layers().hidden(0));
    CHECK(app.layers().active_index() == 1);
}

static void the_bottom_layer_is_the_one_that_is_lowest_now() {
    App app;
    click_add_layer(app);
    click_swatch(app, kBlueSwatch, MouseButton::Right);
    click_tool(app, Tool::Select);

    // On the top layer a delete leaves see-through pixels: no change, on an empty layer.
    drag(app, 10, 10, 29, 19);
    app.handle(Event::key_down(Key::Delete));
    CHECK(count_colour(app.layers().layer(1), kTransparent) == 640 * 480);

    // Moved to the bottom, the same layer takes the secondary colour.
    click_layer_button(app, LayerButton::MoveDown);
    drag(app, 10, 10, 29, 19);
    app.handle(Event::key_down(Key::Delete));
    CHECK(count_colour(app.layers().layer(0), kBlue) == 20 * 10);
    CHECK(count_colour(app.layers().layer(0), kTransparent) == 640 * 480 - 20 * 10);
    CHECK(count_colour(app.layers().layer(1), kWhite) == 640 * 480);
}

static void moving_a_layer_puts_the_selection_down_first() {
    App app;
    click_add_layer(app);
    draw_red_block(app); // on the top layer
    click_tool(app, Tool::Select);
    drag(app, 100, 100, 199, 179);
    drag(app, 150, 140, 350, 140); // the block floats, 200 to the right
    CHECK(app.selection().floating());

    // At the top there is no move, and the selection floats on.
    click_layer_button(app, LayerButton::MoveUp);
    CHECK(app.selection().floating());

    click_layer_button(app, LayerButton::MoveDown);
    CHECK(!app.selection().active());
    CHECK(app.layers().active_index() == 0);
    CHECK(app.layers().layer(0).get(350, 140) == kRed);
    CHECK(app.layers().layer(0).get(150, 140) == kTransparent);
    // Two steps: the selection's move, then the layer's.
    CHECK(app.undo_steps() == 4);
    ctrl(app, Key::Z);
    CHECK(app.layers().active_index() == 1);
    CHECK(app.layers().layer(1).get(350, 140) == kRed);
    ctrl(app, Key::Z);
    CHECK(app.layers().layer(1).get(350, 140) == kTransparent);
    CHECK(app.layers().layer(1).get(150, 140) == kRed);
}

static void a_press_in_progress_keeps_the_move_buttons_waiting() {
    App app;
    click_add_layer(app);
    app.handle(Event::mouse_down(wx(10), wy(10), MouseButton::Left));
    click_layer_button(app, LayerButton::MoveDown, MouseButton::Right);
    const int y = Toolbox::layer_button_top(LayerButton::MoveDown) + 5;
    app.handle(Event::mouse_move(Toolbox::kButtonLeft + 5, y));
    app.handle(Event::mouse_up(Toolbox::kButtonLeft + 5, y, MouseButton::Left));
    CHECK(app.layers().active_index() == 1);
}

static void a_press_in_progress_keeps_the_layer_button_waiting() {
    App app;
    app.handle(Event::mouse_down(wx(10), wy(10), MouseButton::Left));
    click_add_layer(app, MouseButton::Right);
    app.handle(Event::mouse_move(Toolbox::kButtonLeft + 5, Toolbox::layer_button_top(LayerButton::Add) + 5));
    CHECK(app.layers().count() == 1);
    app.handle(Event::mouse_up(Toolbox::kButtonLeft + 5, Toolbox::layer_button_top(LayerButton::Add) + 5, MouseButton::Left));
    CHECK(app.layers().count() == 1);
}

int main() {
    one_colour_over_another();
    a_picture_starts_as_one_white_layer();
    an_added_layer_is_see_through_and_on_top();
    any_layer_can_be_the_active_one();
    a_hidden_layer_shows_nothing();
    a_layer_can_be_taken_out_and_put_back();
    two_layers_can_change_places();
    a_see_through_bottom_layer_shows_nothing_under_the_others();
    history_takes_back_a_layer_and_what_is_on_each();
    history_goes_back_to_the_layer_that_was_active_before();
    history_deletes_the_active_layer_and_brings_it_back();
    history_brings_a_hidden_layer_back_hidden();
    history_keeps_each_step_on_its_layer_through_a_delete();
    history_moves_the_active_layer_and_moves_it_back();
    history_resizes_every_layer_together();
    layer_button_is_found_under_the_mouse();
    delete_button_is_found_under_the_mouse();
    delete_button_is_dim_while_there_is_one_layer();
    layer_marks_are_found_under_the_mouse();
    toolbox_shows_the_layer_button_and_a_mark_for_each_layer();
    layer_button_and_marks_that_do_not_fit_are_left_out();
    a_new_layer_leaves_the_picture_looking_the_same();
    tools_draw_on_the_new_layer();
    drawing_see_through_on_a_layer_shows_what_is_under_it();
    fill_looks_only_at_the_layer_it_is_on();
    eyedropper_takes_the_colour_that_is_seen();
    moving_and_deleting_on_a_layer_leave_it_see_through();
    the_bottom_layer_still_takes_the_secondary_colour();
    resizing_resizes_every_layer();
    ctrl_z_takes_back_drawing_and_layers_in_turn();
    a_new_layer_puts_the_selection_down_first();
    taking_back_a_layer_drops_a_box_marked_on_it();
    a_click_on_a_mark_chooses_its_layer();
    choosing_a_layer_is_not_an_undo_step();
    taking_back_a_layer_goes_back_to_the_one_drawn_on_before();
    choosing_a_layer_puts_the_selection_down_first();
    the_hole_goes_by_the_layer_drawn_on();
    a_selection_on_a_lower_layer_floats_under_the_layers_above();
    a_mark_that_does_not_fit_cannot_be_clicked();
    a_press_in_progress_keeps_the_layer_marks_waiting();
    the_only_layer_cannot_be_deleted();
    deleting_the_layer_drawn_on_and_bringing_it_back();
    deleting_a_layer_between_two_others();
    deleting_the_bottom_layer();
    deleting_a_layer_puts_the_selection_down_first();
    a_cut_on_a_layer_is_one_undo_step();
    a_layer_deleted_before_a_cut_can_still_be_brought_back();
    a_paste_on_a_layer_is_one_undo_step();
    a_layer_deleted_before_a_paste_can_still_be_brought_back();
    a_press_in_progress_keeps_the_delete_button_waiting();
    a_hidden_mark_has_a_dashed_frame();
    a_right_click_on_a_mark_hides_its_layer_and_shows_it_again();
    hiding_the_layers_above_shows_what_is_drawn_under_them();
    nothing_is_drawn_on_a_hidden_layer();
    hiding_the_layer_drawn_on_puts_the_selection_down_first();
    a_deleted_hidden_layer_comes_back_hidden();
    the_four_layer_buttons_are_found_under_the_mouse();
    a_layer_button_that_would_do_nothing_is_dim();
    moving_the_layer_drawn_on_down_and_up();
    moving_a_layer_among_three();
    a_hidden_layer_moves_and_stays_hidden();
    the_bottom_layer_is_the_one_that_is_lowest_now();
    moving_a_layer_puts_the_selection_down_first();
    a_press_in_progress_keeps_the_move_buttons_waiting();
    a_press_in_progress_keeps_the_layer_button_waiting();
    return check_result();
}
