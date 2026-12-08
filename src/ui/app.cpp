#include "ui/app.h"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "core/draw.h"
#include "core/png.h"

namespace minipaint {

App::App(int window_width, int window_height, std::size_t undo_limit)
    : history_(undo_limit), window_width_(std::max(window_width, 1)), window_height_(std::max(window_height, 1)) {}

// Drops the selection. Putting down pixels that were lifted off the canvas
// ends a move, which is one undo step however often they were dragged, and
// putting down a pasted block is the undo step of its paste.
// Returns true when there was a selection to drop.
bool App::drop_selection() {
    Step moved;
    const bool dropped = select_.drop(canvas(), &moved);
    record(std::move(moved));
    return dropped;
}

// Keeps a step that changed pixels of the layer the tools draw on. Returns
// false for a step that changed nothing, which is not kept.
bool App::record(Step step) {
    return history_.add(layers_.active_index(), std::move(step));
}

// Deletes what is selected and drops the selection, as one undo step: the
// fill of the box, or, when moved pixels are thrown away, the hole they
// left. Returns true when there was a selection.
bool App::delete_selection() {
    Step wiped;
    if (!select_.wipe(canvas(), emptied(), &wiped)) {
        return false;
    }
    record(std::move(wiped));
    needs_repaint_ = true;
    return true;
}

Canvas App::picture() const {
    Canvas seen = layers_.flattened();
    if (select_.floating()) {
        // The part of the floating box that is on the canvas, as the window
        // shows it: under and over the other layers as its own layer is.
        const int x_end = std::min(select_.left() + select_.width(), seen.width());
        const int y_end = std::min(select_.top() + select_.height(), seen.height());
        for (int y = std::max(select_.top(), 0); y < y_end; ++y) {
            for (int x = std::max(select_.left(), 0); x < x_end; ++x) {
                seen.set(x, y, layers_.shown_with(x, y, select_.lifted(x, y)));
            }
        }
    }
    return seen;
}

// Writes the picture as it is seen to its file. Nothing in the app changes:
// not the layers, not the selection and not the undo steps.
void App::save() {
    save_error_.clear();
    if (file_.empty()) {
        save_error_ = "cannot save: minipaint was started without the name of a file";
        return;
    }
    std::string error;
    if (!save_png(picture(), file_, error)) {
        save_error_ = error;
    }
}

// Puts a new, see-through layer on top of the picture, as one undo step. The
// tools draw on it from then on. A selection belongs to the layer it was made
// on, so it is put down there first.
void App::add_layer() {
    drop_selection();
    history_.add_layer(layers_);
    needs_repaint_ = true;
}

// Deletes the layer the tools draw on, with everything on it, as one undo
// step. The picture keeps its last layer. A selection is put down first, so
// that it goes with its layer and comes back with it.
void App::delete_layer() {
    if (layers_.count() < 2) {
        return;
    }
    drop_selection();
    history_.delete_layer(layers_);
    needs_repaint_ = true;
}

// Moves the layer the tools draw on one place up among the layers, for a
// direction of 1, or down, for -1, as one undo step. It stays the layer they
// draw on. At the end of the stack there is nowhere to go. A selection is put
// down first, as for every other change to the layers.
void App::move_layer(int direction) {
    const int to = layers_.active_index() + direction;
    if (to < 0 || to >= layers_.count()) {
        return;
    }
    drop_selection();
    history_.move_layer(layers_, direction);
    needs_repaint_ = true;
}

// Hides a layer, or shows a hidden one again. Like choosing a layer, this is
// not an undo step. Hiding the layer the tools draw on puts the selection
// down first: nothing is selected on a layer that cannot be seen.
void App::toggle_layer(int layer) {
    if (layer == layers_.active_index()) {
        drop_selection();
    }
    layers_.set_hidden(layer, !layers_.hidden(layer));
    needs_repaint_ = true;
}

// Makes another layer the one the tools draw on. Like choosing a tool, this
// is not an undo step, and it puts the selection down first, on the layer it
// was made on.
void App::choose_layer(int layer) {
    if (layer == layers_.active_index()) {
        return;
    }
    drop_selection();
    layers_.set_active(layer);
    needs_repaint_ = true;
}

void App::select_tool(Tool tool) {
    if (tool == tool_) {
        return;
    }
    if (tool == Tool::Eyedropper) {
        tool_before_eyedropper_ = tool_;
    }
    drop_selection();
    tool_ = tool;
    needs_repaint_ = true;
}

// Takes the colour under the mouse, alpha included, for the button that is
// held. It is the colour seen there, with every layer taken into account.
void App::pick_colour(int canvas_x, int canvas_y) {
    if (!layers_.contains(canvas_x, canvas_y)) {
        return;
    }
    Colour& colour = colour_of(pressed_button_);
    const Colour picked = layers_.shown(canvas_x, canvas_y);
    if (picked != colour) {
        colour = picked;
        needs_repaint_ = true;
    }
}

// Works out the canvas size that puts its corner under the dragged handle.
void App::drag_resize_to(int x, int y) {
    const int width = std::clamp(x - resize_grab_x_ - kCanvasLeft, 1, Canvas::kMaxSize);
    const int height = std::clamp(y - resize_grab_y_ - kCanvasTop, 1, Canvas::kMaxSize);
    if (width != resize_width_ || height != resize_height_) {
        resize_width_ = width;
        resize_height_ = height;
        needs_repaint_ = true;
    }
}

void App::handle(const Event& event) {
    const int canvas_x = event.x - kCanvasLeft;
    const int canvas_y = event.y - kCanvasTop;

    switch (event.type) {
    case Event::Type::WindowResized: {
        const int width = std::max(event.width, 1);
        const int height = std::max(event.height, 1);
        if (width != window_width_ || height != window_height_) {
            window_width_ = width;
            window_height_ = height;
            needs_repaint_ = true;
        }
        break;
    }
    case Event::Type::MouseDown: {
        if (event.button == MouseButton::Middle || press_ != Press::None) {
            break;
        }
        // The palette and the toolbox lie over the edges of the canvas area, so they get the click first.
        if (event.y >= palette_top()) {
            const int swatch = Palette::swatch_at(event.x, event.y - palette_top());
            Colour& colour = colour_of(event.button);
            if (swatch >= 0 && Palette::colour(swatch) != colour) {
                colour = Palette::colour(swatch);
                needs_repaint_ = true;
            }
            break;
        }
        if (event.x < Toolbox::kWidth) {
            const int mark = Toolbox::layer_mark_at(event.x, event.y, palette_top(), layers_.count());
            if (event.button != MouseButton::Left) {
                // The one thing in the toolbox the right button does.
                if (mark >= 0) {
                    toggle_layer(layers_.count() - 1 - mark);
                }
                break;
            }
            const int button = Toolbox::button_at(event.x, event.y, palette_top());
            const int style = Toolbox::has_styles(tool_) ? Toolbox::style_at(event.x, event.y, palette_top()) : -1;
            const int layer_button = Toolbox::layer_button_at(event.x, event.y, palette_top());
            if (button >= 0) {
                select_tool(Toolbox::tool(button));
            } else if (style >= 0 && Toolbox::style(style) != shape_style_) {
                shape_style_ = Toolbox::style(style);
                needs_repaint_ = true;
            } else if (layer_button >= 0) {
                switch (Toolbox::layer_button(layer_button)) {
                case LayerButton::Add:
                    add_layer();
                    break;
                case LayerButton::Delete:
                    delete_layer();
                    break;
                case LayerButton::MoveUp:
                    move_layer(1);
                    break;
                case LayerButton::MoveDown:
                    move_layer(-1);
                    break;
                }
            } else if (mark >= 0) {
                choose_layer(layers_.count() - 1 - mark);
            }
            break;
        }
        const int corner_x = kCanvasLeft + canvas().width();
        const int corner_y = kCanvasTop + canvas().height();
        if (ResizeHandle::contains(corner_x, corner_y, event.x, event.y)) {
            if (event.button == MouseButton::Left) {
                press_ = Press::Resize;
                pressed_button_ = event.button;
                resize_grab_x_ = event.x - corner_x;
                resize_grab_y_ = event.y - corner_y;
                resize_width_ = canvas().width();
                resize_height_ = canvas().height();
                needs_repaint_ = true;
            }
            break;
        }
        if (!canvas().contains(canvas_x, canvas_y)) {
            break;
        }
        // Nothing is drawn on a hidden layer: what it did could not be seen.
        // The eyedropper draws nothing, and takes what is seen.
        if (drawing_is_off() && tool_ != Tool::Eyedropper) {
            break;
        }
        press_ = Press::Tool;
        pressed_button_ = event.button;
        switch (tool_) {
        case Tool::Pencil:
            pencil_.press(canvas(), canvas_x, canvas_y, colour_of(event.button));
            needs_repaint_ = true;
            break;
        case Tool::Eyedropper:
            pick_colour(canvas_x, canvas_y);
            break;
        case Tool::Line:
            shape_.press(Shape::Line, canvas_x, canvas_y, colour_of(event.button));
            needs_repaint_ = true;
            break;
        case Tool::Rectangle:
            shape_.press(shape_style_ == ShapeStyle::Filled ? Shape::FilledRectangle : Shape::Rectangle, canvas_x,
                         canvas_y, colour_of(event.button));
            needs_repaint_ = true;
            break;
        case Tool::Ellipse:
            shape_.press(shape_style_ == ShapeStyle::Filled ? Shape::FilledEllipse : Shape::Ellipse, canvas_x,
                         canvas_y, colour_of(event.button));
            needs_repaint_ = true;
            break;
        case Tool::Select:
            // A press outside the selection drops it and starts a new box.
            if (!select_.contains(canvas_x, canvas_y) && drop_selection()) {
                needs_repaint_ = true;
            }
            if (select_.press(canvas(), canvas_x, canvas_y, emptied())) {
                needs_repaint_ = true;
            }
            break;
        case Tool::Fill: {
            // The whole fill happens here, as the button goes down; dragging
            // and letting go add nothing to it.
            Step filled = flood_fill(canvas(), canvas_x, canvas_y, colour_of(event.button));
            if (!filled.empty()) {
                record(std::move(filled));
                needs_repaint_ = true;
            }
            break;
        }
        }
        break;
    }
    case Event::Type::MouseMove:
        if (press_ == Press::None) {
            break;
        }
        if (press_ == Press::Resize) {
            drag_resize_to(event.x, event.y);
            break;
        }
        switch (tool_) {
        case Tool::Pencil:
            pencil_.drag(canvas(), canvas_x, canvas_y);
            needs_repaint_ = true;
            break;
        case Tool::Eyedropper:
            pick_colour(canvas_x, canvas_y);
            break;
        case Tool::Line:
        case Tool::Rectangle:
        case Tool::Ellipse:
            if (shape_.drag(canvas_x, canvas_y)) {
                needs_repaint_ = true;
            }
            break;
        case Tool::Select:
            if (select_.drag(canvas(), canvas_x, canvas_y)) {
                needs_repaint_ = true;
            }
            break;
        case Tool::Fill:
            break;
        }
        break;
    case Event::Type::MouseUp:
        if (press_ == Press::None || event.button != pressed_button_) {
            break;
        }
        if (press_ == Press::Resize) {
            drag_resize_to(event.x, event.y);
            // New area takes the secondary colour on the bottom layer and is
            // see-through on the others; what no longer fits is cropped off,
            // and kept in the step so that undo can put it back.
            drop_selection();
            history_.resize(layers_, resize_width_, resize_height_, secondary_);
            needs_repaint_ = true;
            press_ = Press::None;
            break;
        }
        switch (tool_) {
        case Tool::Pencil:
            pencil_.drag(canvas(), canvas_x, canvas_y);
            record(pencil_.release());
            needs_repaint_ = true;
            break;
        case Tool::Eyedropper:
            pick_colour(canvas_x, canvas_y);
            select_tool(tool_before_eyedropper_);
            break;
        case Tool::Line:
        case Tool::Rectangle:
        case Tool::Ellipse:
            shape_.drag(canvas_x, canvas_y);
            record(shape_.release(canvas()));
            needs_repaint_ = true;
            break;
        case Tool::Select:
            if (select_.drag(canvas(), canvas_x, canvas_y)) {
                needs_repaint_ = true;
            }
            select_.release();
            break;
        case Tool::Fill:
            break;
        }
        press_ = Press::None;
        break;
    case Event::Type::KeyDown:
        // While a mouse button is held, the keys wait, as the other buttons do.
        if (press_ != Press::None) {
            break;
        }
        switch (event.key) {
        case Key::Delete:
            delete_selection();
            break;
        case Key::C:
            if (event.ctrl) {
                select_.copy(canvas(), clipboard_);
            }
            break;
        case Key::X:
            // Cut is a copy and then a delete, and the delete is its undo
            // step. Taking it back leaves the copy as it is.
            if (event.ctrl && select_.copy(canvas(), clipboard_)) {
                delete_selection();
            }
            break;
        case Key::S:
            if (event.ctrl) {
                save();
            }
            break;
        case Key::V:
            // The pasted block is a selection, so the select tool takes over,
            // and the selection there was is put down first. The block
            // changes nothing until it is put down in turn, and that is the
            // paste's undo step.
            // Nothing is pasted on a hidden layer, as nothing is drawn on it.
            if (event.ctrl && !clipboard_.empty() && !drawing_is_off()) {
                select_tool(Tool::Select);
                drop_selection();
                select_.paste(canvas(), clipboard_);
                needs_repaint_ = true;
            }
            break;
        case Key::Z:
        case Key::Y: {
            if (!event.ctrl) {
                break;
            }
            if (select_.floating()) {
                // The move or the paste in progress is the latest change, so
                // nothing can be redone, and undo takes the whole of it back.
                if (event.key != Key::Z) {
                    break;
                }
                if (select_.lifted_off_canvas()) {
                    // The pixels are put down, which makes the move a step
                    // unless they are back where they were lifted from, and
                    // that step is undone.
                    Step moved;
                    select_.drop(canvas(), &moved);
                    if (record(std::move(moved))) {
                        history_.undo(layers_);
                    }
                } else {
                    // A pasted block has changed nothing yet, so it is thrown
                    // away, and there is no step to bring it back with: the
                    // copy is still there to paste again.
                    select_.wipe(canvas(), emptied());
                }
                needs_repaint_ = true;
                break;
            }
            const int width = layers_.width();
            const int height = layers_.height();
            const int layer = layers_.active_index();
            const int count = layers_.count();
            if (event.key == Key::Z ? history_.undo(layers_) : history_.redo(layers_)) {
                // A selection does not outlast a change of canvas size, this
                // way or by the handle. Nor does it outlast its layer, or
                // move to another: a layer coming or going can change which
                // one the tools draw on. Only a box is left to drop here:
                // nothing floats.
                if (layers_.width() != width || layers_.height() != height || layers_.active_index() != layer ||
                    layers_.count() != count) {
                    drop_selection();
                }
                needs_repaint_ = true;
            }
            break;
        }
        }
        break;
    }
}

// Shows the shape being dragged as it would be drawn on release: the same
// pixels in the same colour, under and over the other layers as the layer it
// will be drawn on is, on the part of the canvas that is on screen.
// `right` and `bottom` are the window column and row where that part ends.
void App::paint_shape_preview(PixelBuffer& out, int right, int bottom) const {
    shape_.walk(0, 0, right - kCanvasLeft, bottom - kCanvasTop, [&](int canvas_x, int canvas_y) {
        const int x = canvas_x + kCanvasLeft;
        const int y = canvas_y + kCanvasTop;
        out.pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(window_width_) +
                   static_cast<std::size_t>(x)] =
            shown_pixel(layers_.shown_with(canvas_x, canvas_y, shape_.colour()), canvas_x, canvas_y);
    });
}

// Shows the selection on the part of the canvas that is on screen: its pixels
// in place of its layer's when they float, and the dashed outline. `right`
// and `bottom` are the window column and row where that part ends.
void App::paint_selection(PixelBuffer& out, int right, int bottom) const {
    const int left = kCanvasLeft + select_.left();
    const int top = kCanvasTop + select_.top();
    if (select_.floating()) {
        const int x_end = std::min(left + select_.width(), right);
        const int y_end = std::min(top + select_.height(), bottom);
        for (int y = std::max(top, kCanvasTop); y < y_end; ++y) {
            std::uint32_t* row =
                out.pixels.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(window_width_);
            for (int x = std::max(left, kCanvasLeft); x < x_end; ++x) {
                const int canvas_x = x - kCanvasLeft;
                const int canvas_y = y - kCanvasTop;
                row[x] = shown_pixel(layers_.shown_with(canvas_x, canvas_y, select_.lifted(canvas_x, canvas_y)),
                                     canvas_x, canvas_y);
            }
        }
    }
    SelectionOutline::paint(out, left, top, select_.width(), select_.height(), kCanvasLeft, kCanvasTop, right,
                            bottom);
}

void App::paint(PixelBuffer& out) {
    out.width = window_width_;
    out.height = window_height_;
    out.pixels.assign(static_cast<std::size_t>(window_width_) * static_cast<std::size_t>(window_height_),
                      kWorkspacePixel);

    const int right = std::min(window_width_, kCanvasLeft + layers_.width());
    const int bottom = std::min(palette_top(), kCanvasTop + layers_.height());
    for (int y = kCanvasTop; y < bottom; ++y) {
        std::uint32_t* row = out.pixels.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(window_width_);
        for (int x = kCanvasLeft; x < right; ++x) {
            const int canvas_x = x - kCanvasLeft;
            const int canvas_y = y - kCanvasTop;
            row[x] = shown_pixel(layers_.shown(canvas_x, canvas_y), canvas_x, canvas_y);
        }
    }
    if (shape_.pending()) {
        paint_shape_preview(out, right, bottom);
    }
    if (select_.active()) {
        paint_selection(out, right, bottom);
    }

    ResizeHandle::paint(out, kCanvasLeft + canvas().width(), kCanvasTop + canvas().height());
    if (press_ == Press::Resize) {
        ResizeHandle::paint_outline(out, kCanvasLeft, kCanvasTop, resize_width_, resize_height_);
    }

    // The toolbox and the palette go on last, over anything that reaches under them.
    Toolbox::paint(out, palette_top(), tool_, shape_style_, layers_);
    Palette::paint(out, palette_top(), primary_, secondary_);

    needs_repaint_ = false;
}

}  // namespace minipaint
