#include "ui/app.h"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "core/draw.h"

namespace minipaint {

App::App(int window_width, int window_height)
    : window_width_(std::max(window_width, 1)), window_height_(std::max(window_height, 1)) {}

// Drops the selection. Putting down pixels that were lifted off the canvas
// ends a move, which is one undo step however often they were dragged.
// Returns true when there was a selection to drop.
bool App::drop_selection() {
    Step moved;
    const bool dropped = select_.drop(canvas_, &moved);
    history_.add(std::move(moved));
    return dropped;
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

// Takes the colour under the mouse, alpha included, for the button that is held.
void App::pick_colour(int canvas_x, int canvas_y) {
    if (!canvas_.contains(canvas_x, canvas_y)) {
        return;
    }
    Colour& colour = colour_of(pressed_button_);
    const Colour picked = canvas_.get(canvas_x, canvas_y);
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
            if (event.button != MouseButton::Left) {
                break;
            }
            const int button = Toolbox::button_at(event.x, event.y, palette_top());
            const int style = Toolbox::has_styles(tool_) ? Toolbox::style_at(event.x, event.y, palette_top()) : -1;
            if (button >= 0) {
                select_tool(Toolbox::tool(button));
            } else if (style >= 0 && Toolbox::style(style) != shape_style_) {
                shape_style_ = Toolbox::style(style);
                needs_repaint_ = true;
            }
            break;
        }
        const int corner_x = kCanvasLeft + canvas_.width();
        const int corner_y = kCanvasTop + canvas_.height();
        if (ResizeHandle::contains(corner_x, corner_y, event.x, event.y)) {
            if (event.button == MouseButton::Left) {
                press_ = Press::Resize;
                pressed_button_ = event.button;
                resize_grab_x_ = event.x - corner_x;
                resize_grab_y_ = event.y - corner_y;
                resize_width_ = canvas_.width();
                resize_height_ = canvas_.height();
                needs_repaint_ = true;
            }
            break;
        }
        if (!canvas_.contains(canvas_x, canvas_y)) {
            break;
        }
        press_ = Press::Tool;
        pressed_button_ = event.button;
        switch (tool_) {
        case Tool::Pencil:
            pencil_.press(canvas_, canvas_x, canvas_y, colour_of(event.button));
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
            if (select_.press(canvas_, canvas_x, canvas_y, secondary_)) {
                needs_repaint_ = true;
            }
            break;
        case Tool::Fill: {
            // The whole fill happens here, as the button goes down; dragging
            // and letting go add nothing to it.
            Step filled = flood_fill(canvas_, canvas_x, canvas_y, colour_of(event.button));
            if (!filled.empty()) {
                history_.add(std::move(filled));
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
            pencil_.drag(canvas_, canvas_x, canvas_y);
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
            if (select_.drag(canvas_, canvas_x, canvas_y)) {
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
            // New area takes the secondary colour; what no longer fits is cropped
            // off, and kept in the step so that undo can put it back.
            drop_selection();
            Step resize;
            resize.resize(canvas_, resize_width_, resize_height_, secondary_);
            history_.add(std::move(resize));
            needs_repaint_ = true;
            press_ = Press::None;
            break;
        }
        switch (tool_) {
        case Tool::Pencil:
            pencil_.drag(canvas_, canvas_x, canvas_y);
            history_.add(pencil_.release());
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
            history_.add(shape_.release(canvas_));
            needs_repaint_ = true;
            break;
        case Tool::Select:
            if (select_.drag(canvas_, canvas_x, canvas_y)) {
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
        case Key::Delete: {
            // One undo step: the fill of the box, or, when moved pixels are
            // thrown away, the hole they left.
            Step wiped;
            if (select_.wipe(canvas_, secondary_, &wiped)) {
                history_.add(std::move(wiped));
                needs_repaint_ = true;
            }
            break;
        }
        case Key::C:
            if (event.ctrl) {
                select_.copy(canvas_, clipboard_);
            }
            break;
        case Key::X:
            // Cut is a copy and then a delete.
            if (event.ctrl && select_.copy(canvas_, clipboard_)) {
                select_.wipe(canvas_, secondary_);
                history_.clear();
                needs_repaint_ = true;
            }
            break;
        case Key::V:
            // The pasted block is a selection, so the select tool takes over.
            if (event.ctrl && !clipboard_.empty()) {
                select_tool(Tool::Select);
                select_.paste(canvas_, clipboard_);
                history_.clear();
                needs_repaint_ = true;
            }
            break;
        case Key::Z:
        case Key::Y: {
            if (!event.ctrl) {
                break;
            }
            if (select_.floating()) {
                // The move in progress is the latest change, so nothing can be
                // redone, and undo takes the whole move back: the pixels are
                // put down, which makes the move a step, and that step is
                // undone. A pasted block is not a step: it stays.
                if (event.key == Key::Z && select_.lifted_off_canvas()) {
                    const std::size_t steps = history_.size();
                    drop_selection();
                    if (history_.size() > steps) {
                        history_.undo(canvas_);
                    }
                    needs_repaint_ = true;
                }
                break;
            }
            const int width = canvas_.width();
            const int height = canvas_.height();
            if (event.key == Key::Z ? history_.undo(canvas_) : history_.redo(canvas_)) {
                // A selection does not outlast a change of canvas size, this way or by the handle.
                if (canvas_.width() != width || canvas_.height() != height) {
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
// pixels in the same colour, on the part of the canvas that is on screen.
// `right` and `bottom` are the window column and row where that part ends.
void App::paint_shape_preview(PixelBuffer& out, int right, int bottom) const {
    shape_.walk(0, 0, right - kCanvasLeft, bottom - kCanvasTop, [&](int canvas_x, int canvas_y) {
        const int x = canvas_x + kCanvasLeft;
        const int y = canvas_y + kCanvasTop;
        out.pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(window_width_) +
                   static_cast<std::size_t>(x)] = shown_pixel(shape_.colour(), canvas_x, canvas_y);
    });
}

// Shows the selection on the part of the canvas that is on screen: its pixels
// in place of the canvas's when they float, and the dashed outline. `right`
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
                row[x] = shown_pixel(select_.lifted(canvas_x, canvas_y), canvas_x, canvas_y);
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

    const int right = std::min(window_width_, kCanvasLeft + canvas_.width());
    const int bottom = std::min(palette_top(), kCanvasTop + canvas_.height());
    for (int y = kCanvasTop; y < bottom; ++y) {
        std::uint32_t* row = out.pixels.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(window_width_);
        for (int x = kCanvasLeft; x < right; ++x) {
            const int canvas_x = x - kCanvasLeft;
            const int canvas_y = y - kCanvasTop;
            row[x] = shown_pixel(canvas_.get(canvas_x, canvas_y), canvas_x, canvas_y);
        }
    }
    if (shape_.pending()) {
        paint_shape_preview(out, right, bottom);
    }
    if (select_.active()) {
        paint_selection(out, right, bottom);
    }

    ResizeHandle::paint(out, kCanvasLeft + canvas_.width(), kCanvasTop + canvas_.height());
    if (press_ == Press::Resize) {
        ResizeHandle::paint_outline(out, kCanvasLeft, kCanvasTop, resize_width_, resize_height_);
    }

    // The toolbox and the palette go on last, over anything that reaches under them.
    Toolbox::paint(out, palette_top(), tool_, shape_style_);
    Palette::paint(out, palette_top(), primary_, secondary_);

    needs_repaint_ = false;
}

}  // namespace minipaint
