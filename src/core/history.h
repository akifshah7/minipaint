#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

#include "core/canvas.h"
#include "core/colour.h"
#include "core/layers.h"

namespace minipaint {

// One change to a canvas that can be taken back and done again. It is either
// pixels set one by one, or one change of the canvas's size.
//
// Pixels: those it changed, each with the colour it had before. Pixels changed
// one after another along a row are kept as one run, so a solid shape costs
// little more than its pixels' old colours. Undoing trades those colours for
// the ones on the canvas, so an undone step holds what it drew instead, and
// redoing trades them back. Either way it holds one colour for each pixel it
// changed, with one exception that makes large flat areas cheap: a stretch of
// a row that was all one colour and was set to one colour with set_run is
// kept as that single colour, however long it is.
//
// Size: the old size, the new one, the colour new area was filled with, and
// the pixels that were cropped off.
class Step {
public:
    // Sets a canvas pixel and, when that changes it, remembers what it was.
    // Outside the canvas nothing happens.
    void set(Canvas& canvas, int x, int y, Colour colour);

    // Sets `length` pixels of row y, from column x rightwards, to one colour.
    // The outcome is the same as calling set for each of them, on the canvas
    // and for undo, redo and empty, but it takes far less time and, where the
    // pixels were of one colour, far less memory. The part of the run outside
    // the canvas is skipped.
    void set_run(Canvas& canvas, int x, int y, int length, Colour colour);

    // Sets the pixel at (x, y), and the pixels after it on its row for as far
    // as they have exactly its colour, to one colour: the stretch is found
    // and set in one go. Returns how many pixels the stretch has, whether or
    // not that changed them, and 0 when (x, y) is outside the canvas.
    int set_stretch(Canvas& canvas, int x, int y, Colour colour);

    // Changes the canvas's size as Canvas::resize does, remembering the old
    // size and what is cropped off. For a step that has set no pixels. When
    // the canvas already has that size, nothing happens.
    void resize(Canvas& canvas, int width, int height, Colour fill);

    // True when nothing was changed.
    bool empty() const { return runs_.empty() && !resized_; }

    // How many colours the step holds, which is what it takes in memory:
    // four bytes each.
    std::size_t colours_held() const { return other_.size() + cropped_.size(); }

    // The memory the step has taken for its runs and colours, in bytes, the
    // room they have set aside to grow into included.
    std::size_t bytes() const {
        return runs_.capacity() * sizeof(Run) + (other_.capacity() + cropped_.capacity()) * sizeof(Colour);
    }

    // Gives back the room set aside to grow into, for a step that is
    // finished. History does this to every step it keeps.
    void shrink() {
        runs_.shrink_to_fit();
        other_.shrink_to_fit();
        cropped_.shrink_to_fit();
    }

    // Puts every changed pixel back as it was, or gives the canvas back its
    // old size with the cropped pixels in place. The canvas must be as the
    // step left it: the same size, with nothing drawn on it since.
    void undo(Canvas& canvas);

    // Does an undone step again. The canvas must be as undo left it.
    void redo(Canvas& canvas);

private:
    // `length` pixels of row y, from column x rightwards. No canvas is wider
    // or higher than Canvas::kMaxSize, so all three fit. A run holds one
    // colour for each of its pixels, or, when `solid`, one colour for all of
    // them: they were all that colour and were all set to one colour.
    struct Run {
        std::uint16_t x;
        std::uint16_t y;
        std::uint16_t length : 15;
        std::uint16_t solid : 1;

        // How many colours the run holds.
        std::size_t held() const { return solid != 0 ? 1 : length; }
    };

    // A stretch of one colour is kept as a solid run from this length on.
    // Shorter than this, a run of its own saves nothing over the colours.
    static constexpr int kShortestSolidRun = 4;

    void remember(int x, int y, int length, Colour before);
    void swap_run(Canvas& canvas, const Run& run, std::size_t first);

    // Calls visit(x, y) for every pixel the old size has and the new one has
    // not, row by row.
    template <typename Visit>
    void walk_cropped(Visit visit) const {
        for (int y = 0; y < old_height_; ++y) {
            for (int x = y < new_height_ ? new_width_ : 0; x < old_width_; ++x) {
                visit(x, y);
            }
        }
    }

    std::vector<Run> runs_;
    // The colours the runs hold, run after run: what their pixels were before
    // the step or, once it is undone, what it made them.
    std::vector<Colour> other_;

    bool resized_ = false;
    int old_width_ = 0;
    int old_height_ = 0;
    int new_width_ = 0;
    int new_height_ = 0;
    Colour fill_;
    // The cropped pixels, in the order walk_cropped visits them.
    std::vector<Colour> cropped_;
};

// The steps that can be undone, and the undone ones that can be redone. A
// step here is one of five things: pixels changed on one layer, a new size
// for the whole picture, a layer added on top, a layer deleted, or a layer
// moved one place up or down among the others.
//
// A step that names a layer does so by its place among the layers at the
// time. Steps are undone and redone in order, so by the time a step's turn
// comes, the layers are again the ones it was made with.
//
// The steps are kept for as long as they fit in a limit on their memory.
// When a new step takes them over it, the oldest are forgotten, as many as
// it takes: they can no longer be undone, and what they did stays. The new
// step is never forgotten, however large it is.
class History {
public:
    // The limit unless another is given: as much as one layer of the largest
    // canvas takes.
    static constexpr std::size_t kDefaultLimit = std::size_t{256} * 1024 * 1024;

    // `limit` is the most memory, in bytes, that the steps may take together.
    explicit History(std::size_t limit = kDefaultLimit) : limit_(limit) {}

    // Adds a step that changed pixels of one layer as the latest one, and
    // forgets the undone steps: they can no longer be redone. A step that
    // changed nothing is not kept, and leaves the undone steps as they are.
    // Returns true when the step was kept.
    bool add(int layer, Step step);

    // Changes the size of every layer, as Step::resize does for one, and
    // adds that as the latest step. New area gets `fill` on the bottom layer
    // and is fully see-through on the others. When the picture already has
    // that size, nothing happens.
    void resize(Layers& layers, int width, int height, Colour fill);

    // Puts a new, see-through layer on top and adds that as the latest step.
    // The new layer becomes the active one. Undoing the step while it still
    // is makes the layer that was active before it active again.
    void add_layer(Layers& layers);

    // Deletes the active layer and adds that as the latest step, which keeps
    // the layer, everything on it and whether it is hidden. The layer under
    // it becomes the active one, or, when it was the bottom layer, the one
    // that was above it. Undoing the step puts the layer back in its place,
    // and makes it the active one again unless another layer has been made
    // active since. Returns false, doing nothing, when the picture has one
    // layer: the last layer cannot be deleted.
    bool delete_layer(Layers& layers);

    // Moves the active layer one place up among the layers, for a
    // `direction` of 1, or one place down, for -1, and adds that as the
    // latest step. It changes places with the layer that was there, and is
    // still the active one. Returns false, doing nothing, when there is no
    // such place: the top layer cannot go up, nor the bottom one down.
    bool move_layer(Layers& layers, int direction);

    // Takes back the latest step and keeps it for redo. Returns false,
    // leaving the picture alone, when there is none. The picture must be as
    // the step left it.
    bool undo(Layers& layers);

    // Does again the step undone last. Returns false, leaving the picture
    // alone, when there is none.
    bool redo(Layers& layers);

    // Forgets every step, undone ones included. For a change to the picture
    // that is not a step: the steps before it could be neither taken back
    // nor done again correctly afterwards.
    void clear() {
        steps_.clear();
        undone_.clear();
        held_ = 0;
    }

    // How many steps can be undone, and how many redone.
    std::size_t size() const { return steps_.size(); }
    std::size_t undone() const { return undone_.size(); }

    // The memory, in bytes, that the steps that can be undone take: what
    // each holds, a deleted layer's pixels included, and the step itself.
    // This is what the limit is held against. An undone step takes no more
    // than it did before it was undone, so undoing and redoing never take
    // the steps over the limit.
    std::size_t bytes() const { return held_; }

private:
    struct Entry {
        enum class Kind { Pixels, Size, NewLayer, DeletedLayer, MovedLayer };
        Kind kind;
        // Pixels: the layer they are on. NewLayer: the layer that was the
        // active one before it. DeletedLayer: where the layer was.
        // MovedLayer: the lower of the two places that were changed.
        int layer;
        // Pixels: the one step. Size: a step for each layer, the bottom one
        // first. The others: none.
        std::vector<Step> steps;
        // DeletedLayer: the layer itself, while it is out of the picture,
        // and the layer that became the active one in its place.
        std::optional<Layer> deleted = std::nullopt;
        int active_after = 0;
        // What the step takes while it can be undone, worked out when it is
        // added.
        std::size_t bytes = 0;
    };

    void add(Entry entry);

    std::size_t limit_;
    // The bytes of the steps in steps_, added up.
    std::size_t held_ = 0;
    // Oldest first.
    std::deque<Entry> steps_;
    // The one undone first comes first, so the last is the next to redo.
    std::vector<Entry> undone_;
};

}  // namespace minipaint
