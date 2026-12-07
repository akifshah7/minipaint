#pragma once

#include <cstdint>
#include <cstdlib>

#include "core/canvas.h"
#include "core/colour.h"
#include "core/history.h"

namespace minipaint {

// Calls plot(x, y) for every pixel on the straight line between two points,
// both ends included, starting at the first point. Each pixel touches the
// next, at least diagonally, so the line has no gaps.
template <typename Plot>
void walk_line(int x0, int y0, int x1, int y1, Plot plot) {
    const int dx = std::abs(x1 - x0);
    const int dy = -std::abs(y1 - y0);
    const int step_x = x0 < x1 ? 1 : -1;
    const int step_y = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        plot(x0, y0);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        const int doubled = 2 * error;
        if (doubled >= dy) {
            error += dy;
            x0 += step_x;
        }
        if (doubled <= dx) {
            error += dx;
            y0 += step_y;
        }
    }
}

// Calls plot(x, y) once for every pixel on the outline of the rectangle that
// has the two points as opposite corners, whichever way round they are given.
// The outline is one pixel wide and lies on the rectangle's outermost pixels,
// so both corners are on it. A rectangle one pixel wide or high is a line.
template <typename Plot>
void walk_rectangle(int x0, int y0, int x1, int y1, Plot plot) {
    const int left = x0 < x1 ? x0 : x1;
    const int right = x0 < x1 ? x1 : x0;
    const int top = y0 < y1 ? y0 : y1;
    const int bottom = y0 < y1 ? y1 : y0;
    for (int x = left; x <= right; ++x) {
        plot(x, top);
        if (bottom != top) {
            plot(x, bottom);
        }
    }
    for (int y = top + 1; y < bottom; ++y) {
        plot(left, y);
        if (right != left) {
            plot(right, y);
        }
    }
}

// Calls plot(x, y) once for every pixel of the rectangle that has the two
// points as opposite corners, its edges and everything inside them.
template <typename Plot>
void walk_filled_rectangle(int x0, int y0, int x1, int y1, Plot plot) {
    const int left = x0 < x1 ? x0 : x1;
    const int right = x0 < x1 ? x1 : x0;
    const int top = y0 < y1 ? y0 : y1;
    const int bottom = y0 < y1 ? y1 : y0;
    for (int y = top; y <= bottom; ++y) {
        for (int x = left; x <= right; ++x) {
            plot(x, y);
        }
    }
}

namespace detail {

// Works round the ellipse that just fits the rectangle with the two points as
// opposite corners. Each call of step(x_left, x_right, y_upper, y_lower,
// outermost) gives up to four pixels of its outline, mirrored left to right
// and top to bottom: a pair of columns on a pair of rows, where either pair
// may be one and the same. `outermost` is true for the first step on a pair of
// rows; later steps on those rows lie further in.
template <typename Step>
void walk_ellipse_steps(int x0, int y0, int x1, int y1, Step step) {
    int left = x0 < x1 ? x0 : x1;
    int right = x0 < x1 ? x1 : x0;
    const int top = y0 < y1 ? y0 : y1;
    const int bottom = y0 < y1 ? y1 : y0;

    // The two diameters, measured between the centres of the outermost pixels.
    const std::int64_t a = right - left;
    const std::int64_t b = bottom - top;
    // With an even number of rows there are two middle rows instead of one.
    const int two_middle_rows = static_cast<int>(b & 1);

    // Bresenham's method: start at the two ends of the middle rows and work
    // up and down towards the top and bottom, stepping whichever way keeps
    // the running error of the ellipse equation smallest.
    int lower = top + static_cast<int>((b + 1) / 2);
    int upper = lower - two_middle_rows;
    std::int64_t step_x = 4 * (1 - a) * b * b;
    std::int64_t step_y = 4 * (two_middle_rows + 1) * a * a;
    std::int64_t error = step_x + step_y + two_middle_rows * a * a;
    bool moved_to_new_rows = true;
    do {
        step(left, right, upper, lower, moved_to_new_rows);
        const std::int64_t doubled = 2 * error;
        moved_to_new_rows = doubled <= step_y;
        if (moved_to_new_rows) {
            ++lower;
            --upper;
            step_y += 8 * a * a;
            error += step_y;
        }
        if (doubled >= step_x || 2 * error > step_y) {
            ++left;
            --right;
            step_x += 8 * b * b;
            error += step_x;
        }
    } while (left <= right);

    // A narrow ellipse closes in the middle before it reaches the top and
    // bottom; its tips run straight on from there, in the last columns used.
    if (!moved_to_new_rows) {
        ++lower;
        --upper;
    }
    while (lower - upper <= b) {
        step(left - 1, right + 1, upper, lower, true);
        ++lower;
        --upper;
    }
}

}  // namespace detail

// Calls plot(x, y) once for every pixel on the outline of the ellipse that
// just fits the rectangle with the two points as opposite corners, whichever
// way round they are given. The outline is one pixel wide with no gaps, touches
// all four sides of the rectangle and is the same in each of its four quarters.
// A rectangle one or two pixels wide or high has no room for an inside, and
// every pixel of it is on the outline.
template <typename Plot>
void walk_ellipse(int x0, int y0, int x1, int y1, Plot plot) {
    detail::walk_ellipse_steps(x0, y0, x1, y1, [&](int x_left, int x_right, int y_upper, int y_lower, bool) {
        plot(x_left, y_upper);
        if (x_right != x_left) {
            plot(x_right, y_upper);
        }
        if (y_lower != y_upper) {
            plot(x_left, y_lower);
            if (x_right != x_left) {
                plot(x_right, y_lower);
            }
        }
    });
}

// Calls span(x_left, x_right, y) once for every row of that same ellipse, in
// no particular order, with the outermost pixels of its outline on that row.
// The filled ellipse is every pixel from x_left to x_right on each row: the
// outline and all that is inside it.
template <typename Span>
void walk_ellipse_rows(int x0, int y0, int x1, int y1, Span span) {
    detail::walk_ellipse_steps(x0, y0, x1, y1, [&](int x_left, int x_right, int y_upper, int y_lower, bool outermost) {
        if (!outermost) {
            return;
        }
        span(x_left, x_right, y_upper);
        if (y_lower != y_upper) {
            span(x_left, x_right, y_lower);
        }
    });
}

// Calls plot(x, y) once for every pixel of the filled ellipse.
template <typename Plot>
void walk_filled_ellipse(int x0, int y0, int x1, int y1, Plot plot) {
    walk_ellipse_rows(x0, y0, x1, y1, [&](int x_left, int x_right, int y) {
        for (int x = x_left; x <= x_right; ++x) {
            plot(x, y);
        }
    });
}

// Sets every pixel walk_line visits. Parts outside the canvas are skipped.
void draw_line(Canvas& canvas, int x0, int y0, int x1, int y1, Colour colour);

// Flood fill. The area is the pixel at (x, y) and every pixel of exactly its
// colour, all four channels alike, that can be reached from it by going left,
// right, up or down through such pixels. Corners do not connect: a diagonal
// line one pixel wide holds the fill in. Every pixel of the area is set to
// `colour`, and the change is handed back as one undo step.
//
// Nothing happens, and the step is empty, when (x, y) is outside the canvas
// or already has that colour.
Step flood_fill(Canvas& canvas, int x, int y, Colour colour);

}  // namespace minipaint
