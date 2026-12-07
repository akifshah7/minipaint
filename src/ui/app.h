#pragma once

#include <cstddef>
#include <cstdint>

#include "core/canvas.h"
#include "core/colour.h"
#include "core/history.h"
#include "core/tools.h"
#include "ui/event.h"
#include "ui/palette.h"
#include "ui/pixels.h"
#include "ui/resize.h"
#include "ui/selection.h"
#include "ui/toolbox.h"

namespace minipaint {

class App {
public:
    static constexpr int kDefaultWindowWidth = 800;
    static constexpr int kDefaultWindowHeight = 600;

    // Where the canvas's top-left pixel sits in the window: just right of the toolbox.
    static constexpr int kCanvasLeft = Toolbox::kWidth + 8;
    static constexpr int kCanvasTop = 8;

    static constexpr std::uint32_t kWorkspacePixel = 0xFF808080;

    explicit App(int window_width = kDefaultWindowWidth, int window_height = kDefaultWindowHeight);

    void handle(const Event& event);

    // True when the window would look different from the last paint.
    bool needs_repaint() const { return needs_repaint_; }

    // Sizes `out` to the window and paints everything into it.
    void paint(PixelBuffer& out);

    int window_width() const { return window_width_; }
    int window_height() const { return window_height_; }

    // The window row where the palette strip starts; it fills the bottom of the window.
    // The toolbox fills the left edge above it.
    int palette_top() const { return window_height_ - Palette::kHeight; }

    // The left mouse button draws with the primary colour, the right with the secondary.
    Colour primary_colour() const { return primary_; }
    Colour secondary_colour() const { return secondary_; }

    Tool tool() const { return tool_; }

    // How the rectangle and ellipse tools draw: one choice for both, kept while
    // other tools are in use.
    ShapeStyle shape_style() const { return shape_style_; }

    // True while the resize handle is being dragged. The canvas keeps its size
    // until the button is released; until then this is the size it would get.
    bool resizing() const { return press_ == Press::Resize; }
    int resize_width() const { return resize_width_; }
    int resize_height() const { return resize_height_; }

    // The box dragged out with the select tool, in canvas pixels. It is
    // dropped when another tool is chosen and when the canvas is resized.
    // Once it has been moved its pixels float: they are in the selection, not
    // on the canvas, until it is dropped. The Delete key fills the box with
    // the secondary colour, or throws floating pixels away, and drops it.
    const SelectTool& selection() const { return select_; }

    // What Ctrl+C or Ctrl+X copied last: the pixels of the selection there
    // was then. Ctrl+X also deletes that selection, as the Delete key does.
    // Ctrl+V pastes it as a floating selection in the canvas's top-left
    // corner, with the select tool chosen. It is kept until the next copy.
    const PixelBlock& clipboard() const { return clipboard_; }

    // How many steps Ctrl+Z can take back, the latest first, and how many
    // Ctrl+Y can then bring back, the one undone last first. A pencil stroke
    // is a step, and so are a drawn line, rectangle or ellipse, a fill, a
    // resize of the canvas, a move of the selection, from when its pixels
    // are lifted to when they are put down, and a delete of the selection
    // with the Delete key. A new step brings the redo steps to zero. Nothing
    // else is a step yet, so any other change to the picture, which is a cut
    // or a paste, brings both to zero: a step from before it could be
    // neither taken back nor done again correctly.
    //
    // While moved pixels float, their move is not among these steps yet.
    // Ctrl+Z then puts them down and takes the move back, and Ctrl+Y does
    // nothing.
    std::size_t undo_steps() const { return history_.size(); }
    std::size_t redo_steps() const { return history_.undone(); }

    Canvas& canvas() { return canvas_; }
    const Canvas& canvas() const { return canvas_; }

private:
    Colour& colour_of(MouseButton button) { return button == MouseButton::Left ? primary_ : secondary_; }
    void select_tool(Tool tool);
    void pick_colour(int canvas_x, int canvas_y);
    void drag_resize_to(int x, int y);
    bool drop_selection();
    void paint_shape_preview(PixelBuffer& out, int right, int bottom) const;
    void paint_selection(PixelBuffer& out, int right, int bottom) const;

    // What a held mouse button is doing: nothing, using the current tool on
    // the canvas, or dragging the resize handle.
    enum class Press { None, Tool, Resize };

    Canvas canvas_;
    History history_;
    Pencil pencil_;
    ShapeTool shape_;
    SelectTool select_;
    PixelBlock clipboard_;
    Colour primary_ = kBlack;
    Colour secondary_ = kWhite;
    Tool tool_ = Tool::Pencil;
    ShapeStyle shape_style_ = ShapeStyle::Outline;
    // The tool to go back to once the eyedropper has picked a colour.
    Tool tool_before_eyedropper_ = Tool::Pencil;
    // The press in progress and the button that started it. Until that button
    // goes up, the others do nothing.
    Press press_ = Press::None;
    MouseButton pressed_button_ = MouseButton::Left;
    // Where on the handle it was grabbed, so the canvas corner does not jump to the mouse.
    int resize_grab_x_ = 0;
    int resize_grab_y_ = 0;
    int resize_width_ = 0;
    int resize_height_ = 0;
    int window_width_;
    int window_height_;
    bool needs_repaint_ = true;
};

}  // namespace minipaint
