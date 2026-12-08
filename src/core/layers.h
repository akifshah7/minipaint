#pragma once

#include <cstddef>
#include <vector>

#include "core/canvas.h"
#include "core/colour.h"

namespace minipaint {

// One layer of a picture: its pixels, and whether it is hidden. A hidden
// layer keeps its pixels and its place among the layers, and is left out of
// what the picture looks like until it is shown again.
struct Layer {
    Canvas canvas;
    bool hidden = false;
};

// The picture: one or more canvases of the same size lying on top of each
// other, the bottom one first. Where a layer is see-through, the ones under
// it show. A layer can be hidden, and then shows nothing itself.
//
// A picture starts as one layer, opaque white. A layer added later goes on
// top of the others and starts fully see-through. The tools draw on one
// layer, the active one: the layer added last, until another is chosen.
class Layers {
public:
    // One layer of that size, as Canvas makes it.
    explicit Layers(int width = Canvas::kDefaultWidth, int height = Canvas::kDefaultHeight);

    int count() const { return static_cast<int>(layers_.size()); }

    // The size of the picture, which every layer has. Each layer can be
    // reached and resized by itself; whoever does that has to give all of
    // them the same size again, as History::resize does.
    int width() const { return layers_.front().canvas.width(); }
    int height() const { return layers_.front().canvas.height(); }
    bool contains(int x, int y) const { return layers_.front().canvas.contains(x, y); }

    // Layer 0 is the bottom one and layer count() - 1 the top one. The
    // references are good until a layer is added or removed.
    Canvas& layer(int index) { return layers_[static_cast<std::size_t>(index)].canvas; }
    const Canvas& layer(int index) const { return layers_[static_cast<std::size_t>(index)].canvas; }

    // Whether a layer is hidden. No layer is when it is added. Hiding and
    // showing change nothing else: not the layer's pixels, and not which
    // layer is the active one, which can itself be hidden.
    bool hidden(int index) const { return layers_[static_cast<std::size_t>(index)].hidden; }
    void set_hidden(int index, bool hidden) { layers_[static_cast<std::size_t>(index)].hidden = hidden; }

    // The layer the tools draw on.
    int active_index() const { return active_; }
    Canvas& active() { return layer(active_); }
    const Canvas& active() const { return layer(active_); }

    // Makes another layer the active one. An index that is not a layer's
    // changes nothing.
    void set_active(int index);

    // Puts a new, fully see-through layer on top. It becomes the active one.
    void add();

    // Takes the top layer away, with whatever is on it. When it was the
    // active one, the one under it becomes that. The last layer left is
    // never taken away.
    void remove_top();

    // Takes a layer out of the picture and hands it back, hidden or not as
    // it was. The layers above it move down one place. The active layer is
    // still the same layer afterwards, unless it is the one taken out: then
    // the layer under it becomes the active one, or, with none under it, the
    // one that was above it. `index` must be a layer's, and not the only
    // layer's.
    Layer remove(int index);

    // Changes the places of a layer and the one above it. The active layer
    // is still the same layer afterwards, in its new place if it is one of
    // the two. `index` must be a layer's, and not the top layer's.
    void swap_with_above(int index);

    // Puts a layer in at `index`, 0 to count(): the layers from there up
    // move up one place, and the active layer is still the same layer
    // afterwards. The layer must have the picture's size.
    void insert(int index, Layer layer);

    // What the picture looks like at a position: the pixel there of every
    // layer that is not hidden, each over the ones under it. Outside the
    // picture, and where every layer is hidden, it is kTransparent.
    Colour shown(int x, int y) const;

    // The same with `pixel` in place of the active layer's pixel there: what
    // the picture would look like with that pixel set on the active layer.
    // While the active layer is hidden, that is no different from shown.
    Colour shown_with(int x, int y, Colour pixel) const;

    // The whole picture as one canvas: at every position, what shown gives
    // there. Hidden layers are left out, and with every layer hidden the
    // canvas is see-through all over.
    Canvas flattened() const;

private:
    // What the layers that are not hidden look like at a position inside
    // the picture, with pixel_of(index) as each one's pixel there.
    template <typename PixelOf>
    Colour combined(PixelOf pixel_of) const {
        Colour colour = kTransparent;
        bool first = true;
        for (int index = 0; index < count(); ++index) {
            if (hidden(index)) {
                continue;
            }
            // The lowest one is taken exactly as it is.
            colour = first ? pixel_of(index) : over(colour, pixel_of(index));
            first = false;
        }
        return colour;
    }

    std::vector<Layer> layers_;
    int active_ = 0;
};

}  // namespace minipaint
