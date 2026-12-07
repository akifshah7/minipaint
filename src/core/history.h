#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/canvas.h"
#include "core/colour.h"

namespace minipaint {

// One change to the picture that can be taken back and done again. It is
// either pixels set one by one, or one change of the canvas's size.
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

// The steps that can be undone, and the undone ones that can be redone.
class History {
public:
    // Adds a step as the latest one, and forgets the undone steps: they can
    // no longer be redone. A step that changed nothing is not kept, and
    // leaves the undone steps as they are.
    void add(Step step);

    // Takes back the latest step and keeps it for redo. Returns false,
    // leaving the canvas alone, when there is none.
    bool undo(Canvas& canvas);

    // Does again the step undone last. Returns false, leaving the canvas
    // alone, when there is none.
    bool redo(Canvas& canvas);

    // Forgets every step, undone ones included. For a change to the picture
    // that is not a step: the steps before it could be neither taken back
    // nor done again correctly afterwards.
    void clear() {
        steps_.clear();
        undone_.clear();
    }

    // How many steps can be undone, and how many redone.
    std::size_t size() const { return steps_.size(); }
    std::size_t undone() const { return undone_.size(); }

private:
    // Oldest first.
    std::vector<Step> steps_;
    // The one undone first comes first, so the last is the next to redo.
    std::vector<Step> undone_;
};

}  // namespace minipaint
