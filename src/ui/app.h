#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

#include "core/canvas.h"
#include "core/colour.h"
#include "core/history.h"
#include "core/layers.h"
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

    // `undo_limit` is the most memory, in bytes, that the undo steps may
    // take together: see undo_steps().
    explicit App(int window_width = kDefaultWindowWidth, int window_height = kDefaultWindowHeight,
                 std::size_t undo_limit = History::kDefaultLimit);

    void handle(const Event& event);

    // The file Ctrl+S writes the picture to, as a PNG file: the one it was
    // opened from, or is to be made in. With no file, which is how an app
    // starts, Ctrl+S has nowhere to write and saves nothing.
    void set_file(std::string path) { file_ = std::move(path); }
    const std::string& file() const { return file_; }

    // The picture as it is seen, and as Ctrl+S writes it: one canvas with
    // every layer that is not hidden over the ones under it. Floating pixels
    // are in it where they float, as if they had been put down, but they
    // stay floating; the outline of the selection is not part of it. With
    // one layer and nothing floating it is that layer, pixel for pixel.
    Canvas picture() const;

    // Why the last Ctrl+S did not write the file, handed over once: after
    // that, and when the save worked or there has been none, it is empty.
    // A save that fails leaves the picture in the app as it is.
    std::string take_save_error() { return std::exchange(save_error_, std::string()); }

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

    // The box dragged out with the select tool, in canvas pixels, on the
    // layer the tools draw on. It is dropped when another tool or another
    // layer is chosen, when the canvas is resized, and when a layer is
    // added, deleted, moved, taken back or brought back.
    // Once it has been moved its pixels float: they are in the selection, not
    // on the layer, until it is dropped. The Delete key fills the box with
    // the secondary colour, or on a layer above the bottom one makes it
    // see-through, or throws floating pixels away, and drops it.
    const SelectTool& selection() const { return select_; }

    // What Ctrl+C or Ctrl+X copied last: the pixels of the selection there
    // was then. Ctrl+X also deletes that selection, as the Delete key does,
    // and taking that back with Ctrl+Z leaves the copy as it is.
    // Ctrl+V pastes it as a floating selection in the canvas's top-left
    // corner, with the select tool chosen, after putting down the selection
    // there was. It is kept until the next copy.
    const PixelBlock& clipboard() const { return clipboard_; }

    // How many steps Ctrl+Z can take back, the latest first, and how many
    // Ctrl+Y can then bring back, the one undone last first. A pencil stroke
    // is a step, and so are a drawn line, rectangle or ellipse, a fill, a
    // resize of the canvas, a move of the selection, from when its pixels
    // are lifted to when they are put down, a delete of the selection with
    // the Delete key or a cut, a paste, from Ctrl+V to when the pasted block
    // is put down, and a layer added, deleted or moved. A new step brings
    // the redo steps to zero. Nothing else changes the pixels of the
    // picture.
    //
    // While moved pixels float, their move is not among these steps yet.
    // Ctrl+Z then puts them down and takes the move back, and Ctrl+Y does
    // nothing. While a pasted block floats, its paste is not among them
    // either, and has changed nothing: Ctrl+Z then throws the block away,
    // leaving the steps as they are, and Ctrl+Y does nothing.
    //
    // The steps are kept while together they take no more memory than the
    // undo limit, which is 256 MB unless another is given. When a new step
    // takes them over it, the oldest are forgotten until the rest fit, so
    // the number of steps can go down as well as up; the new step always
    // stays.
    std::size_t undo_steps() const { return history_.size(); }
    std::size_t redo_steps() const { return history_.undone(); }

    // The picture: its layers, the bottom one first. It starts as one layer.
    // A click on the first layer button in the toolbox puts a new,
    // see-through one on top, as one undo step, and the tools draw on that
    // one from then on, until a click on another layer's mark in the toolbox
    // chooses that layer. Choosing a layer is not an undo step. A click on
    // the second layer button deletes the layer the tools draw on, as one
    // undo step, unless it is the only one; the tools then draw on the layer
    // that was under it, or, when it was the bottom one, on the one that was
    // above it. A click on the third or fourth layer button moves the layer
    // the tools draw on one place up or down among the others, as one undo
    // step, unless it is already the top or the bottom one; it stays the
    // layer they draw on. A right click on a layer's mark hides that layer,
    // and another shows it again; that is not an undo step either. While
    // the layer the tools draw on is hidden, they draw nothing. What the
    // window shows, and what the eyedropper picks up, is every layer that is
    // not hidden over the ones under it.
    const Layers& layers() const { return layers_; }

    // The layer the tools draw on: layers().active(). While the picture has
    // one layer, this is the whole picture. Resizing it by hand is only safe
    // then: all layers have to stay the same size.
    Canvas& canvas() { return layers_.active(); }
    const Canvas& canvas() const { return layers_.active(); }

private:
    Colour& colour_of(MouseButton button) { return button == MouseButton::Left ? primary_ : secondary_; }
    void select_tool(Tool tool);
    void pick_colour(int canvas_x, int canvas_y);
    void drag_resize_to(int x, int y);
    bool drop_selection();
    bool record(Step step);
    bool delete_selection();
    void save();
    void add_layer();
    void delete_layer();
    void move_layer(int direction);
    void choose_layer(int layer);
    void toggle_layer(int layer);
    // True while the layer the tools draw on is hidden. The tools then leave
    // the picture alone, apart from the eyedropper, which never changes it:
    // a press on the canvas does nothing, and neither does a paste. No
    // selection is left on a layer when it is hidden, so there is nothing
    // for the Delete key, a copy or a cut to act on either.
    bool drawing_is_off() const { return layers_.hidden(layers_.active_index()); }
    // What is left where pixels are taken away, by moving the selection off
    // them, the Delete key or a cut: the secondary colour on the bottom
    // layer, and nothing, so that the layers under it show, on the others.
    Colour emptied() const { return layers_.active_index() == 0 ? secondary_ : kTransparent; }
    void paint_shape_preview(PixelBuffer& out, int right, int bottom) const;
    void paint_selection(PixelBuffer& out, int right, int bottom) const;

    // What a held mouse button is doing: nothing, using the current tool on
    // the canvas, or dragging the resize handle.
    enum class Press { None, Tool, Resize };

    Layers layers_;
    History history_;
    Pencil pencil_;
    ShapeTool shape_;
    SelectTool select_;
    PixelBlock clipboard_;
    std::string file_;
    std::string save_error_;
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
