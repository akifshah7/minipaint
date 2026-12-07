#include "core/draw.h"

#include <vector>

namespace minipaint {

void draw_line(Canvas& canvas, int x0, int y0, int x1, int y1, Colour colour) {
    walk_line(x0, y0, x1, y1, [&](int x, int y) { canvas.set(x, y, colour); });
}

// Works a row at a time. A filled pixel no longer has the old colour, so the
// canvas itself shows where the fill has been, and no pixel is filled twice.
Step flood_fill(Canvas& canvas, int x, int y, Colour colour) {
    Step filled;
    if (!canvas.contains(x, y)) {
        return filled;
    }
    const Colour old = canvas.get(x, y);
    if (old == colour) {
        return filled;
    }
    const int height = canvas.height();

    // Columns left..right of row y, still to be looked at: they lie next to
    // pixels just filled on row y - dy, where the fill came from. That row is
    // already filled over all of left..right.
    struct Reach {
        int y;
        int left;
        int right;
        int dy;
    };
    std::vector<Reach> pending;

    // Fills the unbroken run of old pixels on `row` that starts at `column`
    // or, with `open_left`, runs through it. Returns the run's last column and
    // sets `column` to its first.
    const auto fill_run = [&](int& column, int row, bool open_left) {
        const Colour* const pixels = canvas.row(row);
        if (open_left) {
            while (column > 0 && pixels[column - 1] == old) {
                --column;
            }
        }
        return column + filled.set_stretch(canvas, column, row, colour) - 1;
    };

    int first = x;
    const int last = fill_run(first, y, true);
    pending.push_back({y - 1, first, last, -1});
    pending.push_back({y + 1, first, last, 1});

    while (!pending.empty()) {
        const Reach reach = pending.back();
        pending.pop_back();
        if (reach.y < 0 || reach.y >= height) {
            continue;
        }
        const Colour* const pixels = canvas.row(reach.y);
        int column = reach.left;
        while (column <= reach.right) {
            if (pixels[column] != old) {
                ++column;
                continue;
            }
            // Only the first run can reach left of where the search began:
            // any later one starts just after a pixel that is not old.
            int run_left = column;
            const int run_right = fill_run(run_left, reach.y, column == reach.left);
            pending.push_back({reach.y + reach.dy, run_left, run_right, reach.dy});
            // Where the run sticks out past the ends of the reach, it has
            // neighbours on the row the fill came from that nothing has looked at.
            if (run_left < reach.left) {
                pending.push_back({reach.y - reach.dy, run_left, reach.left - 1, -reach.dy});
            }
            if (run_right > reach.right) {
                pending.push_back({reach.y - reach.dy, reach.right + 1, run_right, -reach.dy});
            }
            // The pixel after the run is not old, or is off the canvas.
            column = run_right + 2;
        }
    }
    return filled;
}

}  // namespace minipaint
