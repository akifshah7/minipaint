#include "ui/app.h"

#include <algorithm>
#include <cstddef>

namespace minipaint {

App::App(int window_width, int window_height)
    : window_width_(std::max(window_width, 1)), window_height_(std::max(window_height, 1)) {}

void App::select_tool(Tool tool) {
    if (tool == tool_) {
        return;
    }
    if (tool == Tool::Eyedropper) {
        tool_before_eyedropper_ = tool_;
    }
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
            const int button = Toolbox::button_at(event.x, event.y, palette_top());
            if (button >= 0 && event.button == MouseButton::Left) {
                select_tool(Toolbox::tool(button));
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
        if (tool_ == Tool::Pencil) {
            pencil_.press(canvas_, canvas_x, canvas_y, colour_of(event.button));
            needs_repaint_ = true;
        } else {
            pick_colour(canvas_x, canvas_y);
        }
        break;
    }
    case Event::Type::MouseMove:
        if (press_ == Press::None) {
            break;
        }
        if (press_ == Press::Resize) {
            drag_resize_to(event.x, event.y);
        } else if (tool_ == Tool::Pencil) {
            pencil_.drag(canvas_, canvas_x, canvas_y);
            needs_repaint_ = true;
        } else {
            pick_colour(canvas_x, canvas_y);
        }
        break;
    case Event::Type::MouseUp:
        if (press_ == Press::None || event.button != pressed_button_) {
            break;
        }
        if (press_ == Press::Resize) {
            drag_resize_to(event.x, event.y);
            // New area takes the secondary colour; what no longer fits is cropped off.
            canvas_.resize(resize_width_, resize_height_, secondary_);
            needs_repaint_ = true;
        } else if (tool_ == Tool::Pencil) {
            pencil_.drag(canvas_, canvas_x, canvas_y);
            pencil_.release();
            needs_repaint_ = true;
        } else {
            pick_colour(canvas_x, canvas_y);
            select_tool(tool_before_eyedropper_);
        }
        press_ = Press::None;
        break;
    }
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

    ResizeHandle::paint(out, kCanvasLeft + canvas_.width(), kCanvasTop + canvas_.height());
    if (press_ == Press::Resize) {
        ResizeHandle::paint_outline(out, kCanvasLeft, kCanvasTop, resize_width_, resize_height_);
    }

    // The toolbox and the palette go on last, over anything that reaches under them.
    Toolbox::paint(out, palette_top(), tool_);
    Palette::paint(out, palette_top(), primary_, secondary_);

    needs_repaint_ = false;
}

}  // namespace minipaint
