#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "check.h"
#include "core/canvas.h"
#include "core/draw.h"
#include "core/tools.h"

using minipaint::Canvas;
using minipaint::Colour;
using minipaint::kBlack;
using minipaint::kWhite;
using minipaint::Pencil;
using minipaint::Shape;
using minipaint::ShapeTool;

static int count_not_white(const Canvas& canvas) {
    int count = 0;
    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            if (canvas.get(x, y) != kWhite) {
                ++count;
            }
        }
    }
    return count;
}

// True when the black pixels are exactly one unbroken line from one point to the other:
// one pixel per step along the longer axis, each next to the one before, and no others.
static bool is_unbroken_line(const Canvas& canvas, int x0, int y0, int x1, int y1) {
    const int dx = std::abs(x1 - x0);
    const int dy = std::abs(y1 - y0);
    const bool along_x = dx >= dy;
    const int steps = std::max(dx, dy);
    if (count_not_white(canvas) != steps + 1) {
        return false;
    }
    if (canvas.get(x0, y0) != kBlack || canvas.get(x1, y1) != kBlack) {
        return false;
    }

    int previous = along_x ? y0 : x0;
    for (int i = 0; i <= steps; ++i) {
        const int major = along_x ? x0 + (x1 > x0 ? i : -i) : y0 + (y1 > y0 ? i : -i);
        int found = 0;
        int minor = 0;
        for (int candidate = previous - 1; candidate <= previous + 1; ++candidate) {
            const Colour pixel = along_x ? canvas.get(major, candidate) : canvas.get(candidate, major);
            if (pixel == kBlack) {
                ++found;
                minor = candidate;
            }
        }
        if (found != 1) {
            return false;
        }
        previous = minor;
    }
    return previous == (along_x ? y1 : x1);
}

static void lines_are_unbroken_in_every_direction() {
    const int ends[][4] = {
        {5, 5, 5, 5},     // a single point
        {2, 7, 60, 7},    // horizontal
        {7, 2, 7, 60},    // vertical
        {3, 3, 50, 50},   // exact diagonal
        {50, 3, 3, 50},   // the other diagonal
        {1, 1, 62, 20},   // shallow
        {1, 1, 20, 62},   // steep
        {62, 20, 1, 1},   // shallow, right to left
        {20, 62, 1, 1},   // steep, bottom to top
        {60, 5, 4, 33},
        {4, 58, 61, 40},
        {0, 0, 63, 63},   // corner to corner
        {10, 10, 11, 40}, // nearly vertical
        {10, 10, 40, 11}, // nearly horizontal
    };
    for (const auto& end : ends) {
        Canvas canvas(64, 64);
        minipaint::draw_line(canvas, end[0], end[1], end[2], end[3], kBlack);
        CHECK(is_unbroken_line(canvas, end[0], end[1], end[2], end[3]));
    }
}

static void line_uses_the_colour_given() {
    Canvas canvas(8, 8);
    const Colour half_red{255, 0, 0, 128};
    minipaint::draw_line(canvas, 1, 1, 6, 1, half_red);
    CHECK(canvas.get(1, 1) == half_red);
    CHECK(canvas.get(6, 1) == half_red);
    CHECK(canvas.get(7, 1) == kWhite);
    CHECK(count_not_white(canvas) == 6);
}

static void line_leaving_the_canvas_is_cut_off() {
    Canvas canvas(10, 10);
    minipaint::draw_line(canvas, -20, 5, 30, 5, kBlack);
    CHECK(count_not_white(canvas) == 10);
    CHECK(canvas.get(0, 5) == kBlack);
    CHECK(canvas.get(9, 5) == kBlack);

    Canvas missed(10, 10);
    minipaint::draw_line(missed, -5, -5, 30, -5, kBlack);
    minipaint::draw_line(missed, 20, 0, 40, 300, kBlack);
    CHECK(count_not_white(missed) == 0);
}

static void pencil_press_marks_one_pixel() {
    Canvas canvas(64, 64);
    Pencil pencil;
    CHECK(!pencil.drawing());
    pencil.press(canvas, 9, 4, kBlack);
    CHECK(pencil.drawing());
    CHECK(canvas.get(9, 4) == kBlack);
    CHECK(count_not_white(canvas) == 1);
    pencil.release();
    CHECK(!pencil.drawing());
}

static void pencil_joins_far_apart_positions() {
    Canvas canvas(64, 64);
    Pencil pencil;
    pencil.press(canvas, 2, 3, kBlack);
    pencil.drag(canvas, 60, 41);
    pencil.release();
    CHECK(is_unbroken_line(canvas, 2, 3, 60, 41));
}

static void pencil_stroke_follows_each_position_in_turn() {
    Canvas canvas(64, 64);
    Pencil pencil;
    pencil.press(canvas, 5, 5, kBlack);
    pencil.drag(canvas, 40, 5);
    pencil.drag(canvas, 40, 30);
    pencil.release();
    // 36 pixels across, then 25 more down from the shared corner.
    CHECK(count_not_white(canvas) == 61);
    CHECK(canvas.get(5, 5) == kBlack);
    CHECK(canvas.get(22, 5) == kBlack);
    CHECK(canvas.get(40, 5) == kBlack);
    CHECK(canvas.get(40, 17) == kBlack);
    CHECK(canvas.get(40, 30) == kBlack);
}

static void pencil_draws_nothing_unless_pressed() {
    Canvas canvas(64, 64);
    Pencil pencil;
    pencil.drag(canvas, 30, 30);
    CHECK(count_not_white(canvas) == 0);

    pencil.press(canvas, 1, 1, kBlack);
    pencil.release();
    pencil.drag(canvas, 30, 30);
    CHECK(count_not_white(canvas) == 1);
}

static void walk_line_visits_each_pixel_once_from_the_first_point() {
    int count = 0;
    int last_x = 0;
    int last_y = 0;
    bool in_step = true;
    minipaint::walk_line(40, 9, -3, 2, [&](int x, int y) {
        if (count == 0) {
            in_step = x == 40 && y == 9;
        } else if (x != last_x - 1 || std::abs(y - last_y) > 1) {
            in_step = false;
        }
        last_x = x;
        last_y = y;
        ++count;
    });
    CHECK(in_step);
    CHECK(count == 44);
    CHECK(last_x == -3);
    CHECK(last_y == 2);
}

static void line_tool_draws_nothing_until_release() {
    Canvas canvas(64, 64);
    ShapeTool line;
    CHECK(!line.pending());

    line.press(Shape::Line, 2, 3, kBlack);
    CHECK(line.pending());
    CHECK(line.start_x() == 2);
    CHECK(line.start_y() == 3);
    CHECK(line.end_x() == 2);
    CHECK(line.end_y() == 3);
    CHECK(line.colour() == kBlack);

    CHECK(line.drag(60, 41));
    CHECK(line.pending());
    CHECK(line.end_x() == 60);
    CHECK(line.end_y() == 41);
    CHECK(count_not_white(canvas) == 0);

    line.release(canvas);
    CHECK(!line.pending());
    CHECK(is_unbroken_line(canvas, 2, 3, 60, 41));
}

static void line_tool_keeps_its_start_and_follows_only_the_last_position() {
    Canvas canvas(64, 64);
    ShapeTool line;
    line.press(Shape::Line, 5, 5, kBlack);
    CHECK(line.drag(40, 5));
    CHECK(line.drag(40, 30));
    CHECK(!line.drag(40, 30));
    CHECK(line.drag(5, 50));
    CHECK(line.start_x() == 5);
    CHECK(line.start_y() == 5);
    line.release(canvas);
    // Straight down from the start; the positions passed on the way left no mark.
    CHECK(is_unbroken_line(canvas, 5, 5, 5, 50));
}

static void line_tool_without_a_drag_marks_one_pixel() {
    Canvas canvas(64, 64);
    ShapeTool line;
    const Colour half_red{255, 0, 0, 128};
    line.press(Shape::Line, 9, 4, half_red);
    line.release(canvas);
    CHECK(canvas.get(9, 4) == half_red);
    CHECK(count_not_white(canvas) == 1);
}

static void line_tool_does_nothing_unless_pressed() {
    Canvas canvas(64, 64);
    ShapeTool line;
    CHECK(!line.drag(30, 30));
    line.release(canvas);
    CHECK(count_not_white(canvas) == 0);

    line.press(Shape::Line, 1, 1, kBlack);
    line.release(canvas);
    CHECK(!line.drag(30, 30));
    line.release(canvas);
    CHECK(count_not_white(canvas) == 1);
}

static void line_tool_may_end_outside_the_canvas() {
    Canvas canvas(10, 10);
    ShapeTool line;
    line.press(Shape::Line, 4, 5, kBlack);
    line.drag(300, 5);
    line.release(canvas);
    CHECK(count_not_white(canvas) == 6);
    CHECK(canvas.get(4, 5) == kBlack);
    CHECK(canvas.get(9, 5) == kBlack);
}

// True when the black pixels are exactly the one-pixel outline of the given box.
static bool is_outline(const Canvas& canvas, int left, int top, int right, int bottom) {
    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            const bool inside = x >= left && x <= right && y >= top && y <= bottom;
            const bool on_edge = inside && (x == left || x == right || y == top || y == bottom);
            if (canvas.get(x, y) != (on_edge ? kBlack : kWhite)) {
                return false;
            }
        }
    }
    return true;
}

static void rectangle_is_an_outline_through_both_corners() {
    // The same box from each of its four corners.
    const int corners[][4] = {{5, 8, 40, 30}, {40, 30, 5, 8}, {5, 30, 40, 8}, {40, 8, 5, 30}};
    for (const auto& c : corners) {
        Canvas canvas(64, 64);
        int visits = 0;
        minipaint::walk_rectangle(c[0], c[1], c[2], c[3], [&](int x, int y) {
            canvas.set(x, y, kBlack);
            ++visits;
        });
        CHECK(is_outline(canvas, 5, 8, 40, 30));
        // 36 across twice and 21 between them twice: no pixel is visited a second time.
        CHECK(visits == 2 * 36 + 2 * 21);
        CHECK(count_not_white(canvas) == visits);
    }
}

static void thin_rectangles_are_lines_and_points() {
    const int boxes[][5] = {
        {7, 7, 7, 7, 1},     // one pixel
        {3, 9, 50, 9, 48},   // one row
        {9, 50, 9, 3, 48},   // one column, bottom to top
        {3, 9, 50, 10, 96},  // two rows: no room for sides
        {9, 3, 10, 50, 96},  // two columns
        {20, 20, 22, 22, 8}, // three by three: one pixel left open in the middle
    };
    for (const auto& box : boxes) {
        Canvas canvas(64, 64);
        int visits = 0;
        minipaint::walk_rectangle(box[0], box[1], box[2], box[3], [&](int x, int y) {
            canvas.set(x, y, kBlack);
            ++visits;
        });
        CHECK(visits == box[4]);
        CHECK(is_outline(canvas, std::min(box[0], box[2]), std::min(box[1], box[3]), std::max(box[0], box[2]),
                         std::max(box[1], box[3])));
    }
}

static void shape_tool_drags_out_a_rectangle() {
    Canvas canvas(64, 64);
    ShapeTool tool;
    tool.press(Shape::Rectangle, 30, 40, kBlack);
    CHECK(tool.pending());
    CHECK(tool.shape() == Shape::Rectangle);
    CHECK(tool.drag(60, 60));
    CHECK(tool.drag(10, 12));
    CHECK(!tool.drag(10, 12));
    CHECK(count_not_white(canvas) == 0);

    // What walk visits is what release draws.
    Canvas walked(64, 64);
    tool.walk(0, 0, 64, 64, [&](int x, int y) { walked.set(x, y, kBlack); });
    CHECK(is_outline(walked, 10, 12, 30, 40));

    tool.release(canvas);
    CHECK(!tool.pending());
    // From the press to the last position only; the corner passed on the way left no mark.
    CHECK(is_outline(canvas, 10, 12, 30, 40));
}

static void shape_tool_rectangle_without_a_drag_marks_one_pixel() {
    Canvas canvas(64, 64);
    ShapeTool tool;
    const Colour half_red{255, 0, 0, 128};
    tool.press(Shape::Rectangle, 9, 4, half_red);
    tool.release(canvas);
    CHECK(canvas.get(9, 4) == half_red);
    CHECK(count_not_white(canvas) == 1);
}

static void shape_tool_rectangle_reaching_outside_is_cut_off() {
    Canvas canvas(10, 10);
    ShapeTool tool;
    tool.press(Shape::Rectangle, 4, 5, kBlack);
    tool.drag(300, -40);
    tool.release(canvas);
    // Only the left side, rows 0..5, and the bottom side, columns 4..9, are on the canvas.
    CHECK(count_not_white(canvas) == 11);
    CHECK(canvas.get(4, 0) == kBlack);
    CHECK(canvas.get(4, 5) == kBlack);
    CHECK(canvas.get(9, 5) == kBlack);
    CHECK(canvas.get(9, 4) == kWhite);
}

// True when the black pixels are exactly the given box, edges and inside.
static bool is_block(const Canvas& canvas, int left, int top, int right, int bottom) {
    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            const bool inside = x >= left && x <= right && y >= top && y <= bottom;
            if (canvas.get(x, y) != (inside ? kBlack : kWhite)) {
                return false;
            }
        }
    }
    return true;
}

static void filled_rectangle_covers_its_edges_and_everything_inside() {
    // The same box from each of its four corners, then some thin ones.
    const int corners[][4] = {{5, 8, 40, 30}, {40, 30, 5, 8}, {5, 30, 40, 8}, {40, 8, 5, 30},
                              {7, 7, 7, 7},   {3, 9, 50, 9},  {9, 50, 9, 3},  {20, 20, 22, 22}};
    for (const auto& c : corners) {
        Canvas canvas(64, 64);
        int visits = 0;
        minipaint::walk_filled_rectangle(c[0], c[1], c[2], c[3], [&](int x, int y) {
            canvas.set(x, y, kBlack);
            ++visits;
        });
        const int left = std::min(c[0], c[2]);
        const int right = std::max(c[0], c[2]);
        const int top = std::min(c[1], c[3]);
        const int bottom = std::max(c[1], c[3]);
        CHECK(is_block(canvas, left, top, right, bottom));
        // No pixel is visited a second time.
        CHECK(visits == (right - left + 1) * (bottom - top + 1));
    }
}

static void shape_tool_drags_out_a_filled_rectangle() {
    Canvas canvas(64, 64);
    ShapeTool tool;
    tool.press(Shape::FilledRectangle, 30, 40, kBlack);
    CHECK(tool.shape() == Shape::FilledRectangle);
    CHECK(tool.drag(60, 60));
    CHECK(tool.drag(10, 12));
    CHECK(count_not_white(canvas) == 0);

    Canvas walked(64, 64);
    tool.walk(0, 0, 64, 64, [&](int x, int y) { walked.set(x, y, kBlack); });
    CHECK(is_block(walked, 10, 12, 30, 40));

    tool.release(canvas);
    CHECK(!tool.pending());
    CHECK(is_block(canvas, 10, 12, 30, 40));

    // Without a drag it is one pixel.
    Canvas dot(64, 64);
    tool.press(Shape::FilledRectangle, 9, 4, kBlack);
    tool.release(dot);
    CHECK(is_block(dot, 9, 4, 9, 4));
}

static void shape_tool_walks_only_the_part_inside_the_box() {
    const Shape shapes[] = {Shape::Line, Shape::Rectangle, Shape::FilledRectangle, Shape::Ellipse,
                            Shape::FilledEllipse};
    for (const Shape shape : shapes) {
        ShapeTool tool;
        tool.press(shape, 5, 5, kBlack);
        tool.drag(30, 25);

        Canvas whole(64, 64);
        tool.walk(0, 0, 64, 64, [&](int x, int y) { whole.set(x, y, kBlack); });

        // Columns 20..39 and rows 10..29 only.
        Canvas part(64, 64);
        int outside = 0;
        tool.walk(20, 10, 40, 30, [&](int x, int y) {
            part.set(x, y, kBlack);
            if (x < 20 || x >= 40 || y < 10 || y >= 30) {
                ++outside;
            }
        });
        CHECK(outside == 0);
        int wrong = 0;
        for (int y = 0; y < 64; ++y) {
            for (int x = 0; x < 64; ++x) {
                const bool in_box = x >= 20 && x < 40 && y >= 10 && y < 30;
                if (part.get(x, y) != (in_box ? whole.get(x, y) : kWhite)) {
                    ++wrong;
                }
            }
        }
        CHECK(wrong == 0);
        CHECK(count_not_white(part) > 0);

        // A box the shape misses, and an empty box.
        int visits = 0;
        tool.walk(55, 0, 64, 4, [&](int, int) { ++visits; });
        tool.walk(20, 10, 20, 30, [&](int, int) { ++visits; });
        tool.walk(40, 30, 20, 10, [&](int, int) { ++visits; });
        CHECK(visits == 0);
    }
}

static void filled_rectangle_reaching_far_outside_is_cut_off() {
    Canvas canvas(10, 10);
    ShapeTool tool;
    tool.press(Shape::FilledRectangle, 4, 5, kBlack);
    tool.drag(300, -40);
    tool.release(canvas);
    CHECK(is_block(canvas, 4, 0, 9, 5));

    // Corners a long way off in every direction: only the pixels in the box are walked.
    tool.press(Shape::FilledRectangle, -2000000000, 2000000000, kBlack);
    tool.drag(2000000000, -2000000000);
    int visits = 0;
    tool.walk(0, 0, 64, 48, [&](int, int) { ++visits; });
    CHECK(visits == 64 * 48);
    Canvas covered(10, 10);
    tool.release(covered);
    CHECK(count_not_white(covered) == 100);
}

// The ellipse that fits a box `width` by `height`, drawn as '#' on '.' with a
// one-pixel margin all round, so the box's first pixel is at 1,1. `visits`
// counts the pixels walked; `stray` those outside the box or walked twice.
struct EllipsePicture {
    std::vector<std::string> rows;
    int visits = 0;
    int stray = 0;
};

static EllipsePicture ellipse_picture(int width, int height) {
    EllipsePicture picture;
    picture.rows.assign(static_cast<std::size_t>(height) + 2, std::string(static_cast<std::size_t>(width) + 2, '.'));
    minipaint::walk_ellipse(1, 1, width, height, [&](int x, int y) {
        ++picture.visits;
        if (x < 1 || y < 1 || x > width || y > height || picture.rows[y][x] == '#') {
            ++picture.stray;
            return;
        }
        picture.rows[y][x] = '#';
    });
    return picture;
}

// Turns every `from` character that can be reached from x,y into `to`. Steps
// go to the four neighbours, or to all eight when `diagonal` is set.
static void flood(std::vector<std::string>& rows, int x, int y, char from, char to, bool diagonal) {
    if (rows[y][x] != from) {
        return;
    }
    std::vector<std::pair<int, int>> todo{{x, y}};
    rows[y][x] = to;
    while (!todo.empty()) {
        const std::pair<int, int> at = todo.back();
        todo.pop_back();
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                const int nx = at.first + dx;
                const int ny = at.second + dy;
                if ((dx != 0 && dy != 0 && !diagonal) || ny < 0 || ny >= static_cast<int>(rows.size()) || nx < 0 ||
                    nx >= static_cast<int>(rows[ny].size()) || rows[ny][nx] != from) {
                    continue;
                }
                rows[ny][nx] = to;
                todo.push_back({nx, ny});
            }
        }
    }
}

static int count_char(const std::vector<std::string>& rows, char wanted) {
    int count = 0;
    for (const std::string& row : rows) {
        count += static_cast<int>(std::count(row.begin(), row.end(), wanted));
    }
    return count;
}

static void ellipse_fits_its_box_and_is_closed_at_every_size() {
    int stray = 0;
    int misses_a_side = 0;
    int lopsided = 0;
    int broken = 0;
    int leaky = 0;
    int thin_not_full = 0;
    int square_cornered = 0;
    for (int width = 1; width <= 64; ++width) {
        for (int height = 1; height <= 64; ++height) {
            const EllipsePicture picture = ellipse_picture(width, height);
            const std::vector<std::string>& rows = picture.rows;
            stray += picture.stray;

            // Every row and every column of the box has a pixel of the outline, the outermost ones included.
            bool reaches_everywhere = true;
            for (int y = 1; y <= height; ++y) {
                reaches_everywhere = reaches_everywhere && rows[y].find('#') != std::string::npos;
            }
            for (int x = 1; x <= width; ++x) {
                bool found = false;
                for (int y = 1; y <= height; ++y) {
                    found = found || rows[y][x] == '#';
                }
                reaches_everywhere = reaches_everywhere && found;
            }
            misses_a_side += !reaches_everywhere;

            // Left matches right and top matches bottom.
            bool mirrored = true;
            for (int y = 1; y <= height; ++y) {
                for (int x = 1; x <= width; ++x) {
                    mirrored = mirrored && rows[y][x] == rows[height + 1 - y][x] && rows[y][x] == rows[y][width + 1 - x];
                }
            }
            lopsided += !mirrored;

            // The outline is one piece: starting anywhere on it, all of it can be reached.
            std::vector<std::string> outline = rows;
            flood(outline, static_cast<int>(rows[1].find('#')), 1, '#', 'o', true);
            broken += count_char(outline, '#') != 0;

            if (width <= 2 || height <= 2) {
                // Too thin for an inside: the whole box.
                thin_not_full += picture.visits != width * height;
                continue;
            }
            // What is around the outline cannot get in through it, even between pixels that
            // only touch at their corners; and something is in there.
            std::vector<std::string> around = rows;
            flood(around, 0, 0, '.', 'o', false);
            const int inside = count_char(around, '.');
            leaky += inside == 0 || around[(height + 1) / 2][(width + 1) / 2] != '.';
            // And it is round: the corners of the box stay clear.
            square_cornered += rows[1][1] == '#' || rows[height][width] == '#';
        }
    }
    CHECK(stray == 0);
    CHECK(misses_a_side == 0);
    CHECK(lopsided == 0);
    CHECK(broken == 0);
    CHECK(leaky == 0);
    CHECK(thin_not_full == 0);
    CHECK(square_cornered == 0);
}

static void small_ellipses_look_as_expected() {
    const std::vector<std::string> circle = {
        ".........",
        "...###...",
        "..#...#..",
        ".#.....#.",
        ".#.....#.",
        ".#.....#.",
        "..#...#..",
        "...###...",
        ".........",
    };
    CHECK(ellipse_picture(7, 7).rows == circle);

    const std::vector<std::string> wide = {
        "..................",
        "......######......",
        "...###......###...",
        "..#............#..",
        ".#..............#.",
        ".#..............#.",
        ".#..............#.",
        ".#..............#.",
        "..#............#..",
        "...###......###...",
        "......######......",
        "..................",
    };
    CHECK(ellipse_picture(16, 10).rows == wide);

    const std::vector<std::string> tall = {
        "......",
        "..##..",
        ".#..#.",
        ".#..#.",
        ".#..#.",
        "..##..",
        "......",
    };
    CHECK(ellipse_picture(4, 5).rows == tall);

    const std::vector<std::string> diamond = {
        ".....",
        "..#..",
        ".#.#.",
        "..#..",
        ".....",
    };
    CHECK(ellipse_picture(3, 3).rows == diamond);
    CHECK(ellipse_picture(1, 1).visits == 1);
    CHECK(ellipse_picture(9, 1).visits == 9);
    CHECK(ellipse_picture(1, 9).visits == 9);
}

static void ellipse_is_the_same_from_any_corner() {
    const int corners[][4] = {{5, 8, 40, 30}, {40, 30, 5, 8}, {5, 30, 40, 8}, {40, 8, 5, 30}};
    Canvas first(64, 64);
    minipaint::walk_ellipse(5, 8, 40, 30, [&](int x, int y) { first.set(x, y, kBlack); });
    CHECK(first.get(5, 19) == kBlack);
    CHECK(first.get(40, 19) == kBlack);
    CHECK(first.get(22, 8) == kBlack);
    CHECK(first.get(23, 30) == kBlack);
    CHECK(first.get(5, 8) == kWhite);
    CHECK(first.get(22, 19) == kWhite);
    for (const auto& c : corners) {
        Canvas canvas(64, 64);
        minipaint::walk_ellipse(c[0], c[1], c[2], c[3], [&](int x, int y) { canvas.set(x, y, kBlack); });
        int different = 0;
        for (int y = 0; y < 64; ++y) {
            for (int x = 0; x < 64; ++x) {
                different += canvas.get(x, y) != first.get(x, y);
            }
        }
        CHECK(different == 0);
    }
}

static void ellipse_as_big_as_the_largest_canvas_is_still_exact() {
    const int sizes[][2] = {{8192, 8192}, {8192, 3}, {3, 8192}, {8191, 4001}};
    for (const auto& size : sizes) {
        const int right = size[0] - 1;
        const int bottom = size[1] - 1;
        int visits = 0;
        int outside = 0;
        int on_left = 0;
        int on_right = 0;
        int on_top = 0;
        int on_bottom = 0;
        minipaint::walk_ellipse(0, 0, right, bottom, [&](int x, int y) {
            ++visits;
            outside += x < 0 || y < 0 || x > right || y > bottom;
            on_left += x == 0;
            on_right += x == right;
            on_top += y == 0;
            on_bottom += y == bottom;
        });
        CHECK(outside == 0);
        CHECK(on_left > 0 && on_left == on_right);
        CHECK(on_top > 0 && on_top == on_bottom);
        // At least one pixel for each step along the longer side, and no more than the box's whole edge.
        CHECK(visits >= std::max(size[0], size[1]));
        CHECK(visits <= 2 * (size[0] + size[1]));
    }
}

static void filled_ellipse_is_the_outline_and_all_that_is_inside_it() {
    int stray = 0;
    int wrong_pixels = 0;
    int wrong_rows = 0;
    for (int width = 1; width <= 64; ++width) {
        for (int height = 1; height <= 64; ++height) {
            // What the outline shuts in: everything that cannot be reached from around it.
            std::vector<std::string> expected = ellipse_picture(width, height).rows;
            flood(expected, 0, 0, '.', 'o', false);

            std::vector<std::string> filled(static_cast<std::size_t>(height) + 2,
                                            std::string(static_cast<std::size_t>(width) + 2, '.'));
            minipaint::walk_filled_ellipse(1, 1, width, height, [&](int x, int y) {
                if (x < 1 || y < 1 || x > width || y > height || filled[y][x] == '#') {
                    ++stray;
                    return;
                }
                filled[y][x] = '#';
            });
            for (int y = 0; y < height + 2; ++y) {
                for (int x = 0; x < width + 2; ++x) {
                    wrong_pixels += (filled[y][x] == '#') != (expected[y][x] != 'o');
                }
            }

            // One span for each row of the box, from the outline's first pixel on it to its last.
            std::vector<int> spans(static_cast<std::size_t>(height) + 2, 0);
            minipaint::walk_ellipse_rows(1, 1, width, height, [&](int x_left, int x_right, int y) {
                if (y < 1 || y > height) {
                    ++stray;
                    return;
                }
                ++spans[y];
                const std::string& row = expected[y];
                wrong_rows += x_left != static_cast<int>(row.find('#')) || x_right != static_cast<int>(row.rfind('#'));
            });
            for (int y = 1; y <= height; ++y) {
                wrong_rows += spans[y] != 1;
            }
        }
    }
    CHECK(stray == 0);
    CHECK(wrong_pixels == 0);
    CHECK(wrong_rows == 0);
}

static void small_filled_ellipses_look_as_expected() {
    const auto picture = [](int width, int height) {
        std::vector<std::string> rows(static_cast<std::size_t>(height), std::string(static_cast<std::size_t>(width), '.'));
        minipaint::walk_filled_ellipse(width - 1, 0, 0, height - 1, [&](int x, int y) { rows[y][x] = '#'; });
        return rows;
    };
    const std::vector<std::string> circle = {
        "..###..",
        ".#####.",
        "#######",
        "#######",
        "#######",
        ".#####.",
        "..###..",
    };
    CHECK(picture(7, 7) == circle);

    const std::vector<std::string> wide = {
        ".....######.....",
        "..############..",
        ".##############.",
        "################",
        "################",
        "################",
        "################",
        ".##############.",
        "..############..",
        ".....######.....",
    };
    CHECK(picture(16, 10) == wide);

    const std::vector<std::string> diamond = {
        ".#.",
        "###",
        ".#.",
    };
    CHECK(picture(3, 3) == diamond);
    CHECK(picture(1, 1) == std::vector<std::string>{"#"});
    CHECK(picture(5, 2) == (std::vector<std::string>{"#####", "#####"}));
}

static void filled_ellipse_as_big_as_the_largest_canvas_is_cut_off_cheaply() {
    ShapeTool tool;
    tool.press(Shape::FilledEllipse, 0, 0, kBlack);
    tool.drag(8191, 8191);

    // A box in the middle is all inside; one in the corner is all outside.
    int visits = 0;
    tool.walk(4000, 4000, 4064, 4048, [&](int, int) { ++visits; });
    CHECK(visits == 64 * 48);
    visits = 0;
    tool.walk(0, 0, 64, 48, [&](int, int) { ++visits; });
    CHECK(visits == 0);

    // The topmost rows: a short run in the middle of the first, and longer ones below it.
    int first_row = 0;
    int second_row = 0;
    int outside = 0;
    tool.walk(0, 0, 8192, 2, [&](int x, int y) {
        first_row += y == 0;
        second_row += y == 1;
        outside += x < 3900 || x > 4291;
    });
    CHECK(first_row > 0);
    CHECK(second_row > first_row);
    CHECK(outside == 0);
}

static void shape_tool_drags_out_a_filled_ellipse() {
    Canvas canvas(64, 64);
    ShapeTool tool;
    tool.press(Shape::FilledEllipse, 30, 40, kBlack);
    CHECK(tool.shape() == Shape::FilledEllipse);
    CHECK(tool.drag(60, 60));
    CHECK(tool.drag(10, 12));
    CHECK(count_not_white(canvas) == 0);

    Canvas expected(64, 64);
    minipaint::walk_filled_ellipse(30, 40, 10, 12, [&](int x, int y) { expected.set(x, y, kBlack); });
    tool.release(canvas);
    CHECK(!tool.pending());
    int different = 0;
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            different += canvas.get(x, y) != expected.get(x, y);
        }
    }
    CHECK(different == 0);
    CHECK(canvas.get(20, 12) == kBlack);
    CHECK(canvas.get(10, 26) == kBlack);
    CHECK(canvas.get(20, 26) == kBlack);
    CHECK(canvas.get(10, 12) == kWhite);
    CHECK(canvas.get(30, 40) == kWhite);

    // Without a drag it is one pixel.
    Canvas dot(64, 64);
    tool.press(Shape::FilledEllipse, 9, 4, kBlack);
    tool.release(dot);
    CHECK(dot.get(9, 4) == kBlack);
    CHECK(count_not_white(dot) == 1);

    // Reaching outside the canvas, only the part on it is drawn.
    Canvas small(10, 10);
    tool.press(Shape::FilledEllipse, 4, 4, kBlack);
    tool.drag(24, 24);
    tool.release(small);
    CHECK(small.get(9, 9) == kBlack);
    CHECK(small.get(4, 4) == kWhite);
    CHECK(small.get(0, 9) == kWhite);
}

static void shape_tool_drags_out_an_ellipse() {
    Canvas canvas(64, 64);
    ShapeTool tool;
    tool.press(Shape::Ellipse, 30, 40, kBlack);
    CHECK(tool.shape() == Shape::Ellipse);
    CHECK(tool.drag(60, 60));
    CHECK(tool.drag(10, 12));
    CHECK(count_not_white(canvas) == 0);

    Canvas expected(64, 64);
    minipaint::walk_ellipse(30, 40, 10, 12, [&](int x, int y) { expected.set(x, y, kBlack); });
    tool.release(canvas);
    CHECK(!tool.pending());
    int different = 0;
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            different += canvas.get(x, y) != expected.get(x, y);
        }
    }
    CHECK(different == 0);
    CHECK(canvas.get(20, 12) == kBlack);
    CHECK(canvas.get(10, 26) == kBlack);
    CHECK(canvas.get(20, 26) == kWhite);

    // Reaching outside the canvas, only the part on it is drawn.
    Canvas small(10, 10);
    tool.press(Shape::Ellipse, 4, 4, kBlack);
    tool.drag(24, 24);
    tool.release(small);
    CHECK(small.get(4, 9) == kWhite);
    CHECK(small.get(9, 4) == kWhite);
    CHECK(count_not_white(small) > 0);
    CHECK(count_not_white(small) < 10);
}

static void shape_tool_takes_its_shape_from_each_press() {
    Canvas canvas(64, 64);
    ShapeTool tool;
    tool.press(Shape::Rectangle, 2, 2, kBlack);
    tool.drag(20, 20);
    tool.release(canvas);
    CHECK(count_not_white(canvas) == 72);

    tool.press(Shape::Line, 30, 30, kBlack);
    CHECK(tool.shape() == Shape::Line);
    tool.drag(50, 50);
    tool.release(canvas);
    CHECK(count_not_white(canvas) == 72 + 21);
    CHECK(canvas.get(40, 40) == kBlack);
    CHECK(canvas.get(50, 30) == kWhite);
}

int main() {
    rectangle_is_an_outline_through_both_corners();
    thin_rectangles_are_lines_and_points();
    shape_tool_drags_out_a_rectangle();
    shape_tool_rectangle_without_a_drag_marks_one_pixel();
    shape_tool_rectangle_reaching_outside_is_cut_off();
    shape_tool_takes_its_shape_from_each_press();
    filled_rectangle_covers_its_edges_and_everything_inside();
    shape_tool_drags_out_a_filled_rectangle();
    shape_tool_walks_only_the_part_inside_the_box();
    filled_rectangle_reaching_far_outside_is_cut_off();
    ellipse_fits_its_box_and_is_closed_at_every_size();
    small_ellipses_look_as_expected();
    ellipse_is_the_same_from_any_corner();
    ellipse_as_big_as_the_largest_canvas_is_still_exact();
    shape_tool_drags_out_an_ellipse();
    filled_ellipse_is_the_outline_and_all_that_is_inside_it();
    small_filled_ellipses_look_as_expected();
    filled_ellipse_as_big_as_the_largest_canvas_is_cut_off_cheaply();
    shape_tool_drags_out_a_filled_ellipse();
    walk_line_visits_each_pixel_once_from_the_first_point();
    line_tool_draws_nothing_until_release();
    line_tool_keeps_its_start_and_follows_only_the_last_position();
    line_tool_without_a_drag_marks_one_pixel();
    line_tool_does_nothing_unless_pressed();
    line_tool_may_end_outside_the_canvas();
    lines_are_unbroken_in_every_direction();
    line_uses_the_colour_given();
    line_leaving_the_canvas_is_cut_off();
    pencil_press_marks_one_pixel();
    pencil_joins_far_apart_positions();
    pencil_stroke_follows_each_position_in_turn();
    pencil_draws_nothing_unless_pressed();
    return check_result();
}
