#include "ui/toolbox.h"

namespace minipaint {

namespace {

using Icon = char[Toolbox::kIconSize][Toolbox::kIconSize + 1];

constexpr Icon kPencilIcon = {
    ".............##.",
    "............####",
    "...........####.",
    "..........####..",
    ".........####...",
    "........####....",
    ".......####.....",
    "......####......",
    ".....####.......",
    "....####........",
    "...####.........",
    "..####..........",
    ".#.##...........",
    ".#..#...........",
    ".###............",
    "#...............",
};

constexpr Icon kEyedropperIcon = {
    "...........####.",
    "..........######",
    "..........######",
    "........########",
    ".........######.",
    "........#.####..",
    ".......#...##...",
    "......#...#.....",
    ".....#...#......",
    "....#...#.......",
    "...#...#........",
    "..#...#.........",
    ".#...#..........",
    ".#..#...........",
    "#.##............",
    "##..............",
};

constexpr Icon kLineIcon = {
    "................",
    ".##.............",
    ".###............",
    "..###...........",
    "...###..........",
    "....###.........",
    ".....###........",
    "......###.......",
    ".......###......",
    "........###.....",
    ".........###....",
    "..........###...",
    "...........###..",
    "............###.",
    ".............##.",
    "................",
};

constexpr Icon kRectangleIcon = {
    "................",
    "................",
    "................",
    ".##############.",
    ".##############.",
    ".##..........##.",
    ".##..........##.",
    ".##..........##.",
    ".##..........##.",
    ".##..........##.",
    ".##..........##.",
    ".##############.",
    ".##############.",
    "................",
    "................",
    "................",
};

constexpr Icon kEllipseIcon = {
    "................",
    "................",
    "................",
    "....########....",
    "..############..",
    ".####......####.",
    ".##..........##.",
    ".##..........##.",
    ".##..........##.",
    ".##..........##.",
    ".####......####.",
    "..############..",
    "....########....",
    "................",
    "................",
    "................",
};

constexpr Icon kSelectIcon = {
    "................",
    ".###..####..###.",
    ".###..####..###.",
    ".##..........##.",
    "................",
    "................",
    ".##..........##.",
    ".##..........##.",
    ".##..........##.",
    ".##..........##.",
    "................",
    "................",
    ".##..........##.",
    ".###..####..###.",
    ".###..####..###.",
    "................",
};

// A tipped bucket with paint running out of it.
constexpr Icon kFillIcon = {
    "................",
    "......##........",
    ".....#.##.......",
    "....#...##......",
    "...#.....##.....",
    "..#.......##....",
    ".#.........##...",
    "#############...",
    ".###########.##.",
    "..#########..##.",
    "...#######...##.",
    "....#####....##.",
    ".....###.....##.",
    "......#......##.",
    "..............#.",
    "................",
};

constexpr Icon kFilledRectangleIcon = {
    "................",
    "................",
    "................",
    ".##############.",
    ".##############.",
    ".##############.",
    ".##############.",
    ".##############.",
    ".##############.",
    ".##############.",
    ".##############.",
    ".##############.",
    ".##############.",
    "................",
    "................",
    "................",
};

// Two sheets, one lying on the other, and a plus sign.
constexpr Icon kAddLayerIcon = {
    "................",
    "...........##...",
    "...........##...",
    ".........######.",
    ".........######.",
    "...........##...",
    "...........##...",
    "................",
    "....##########..",
    "....#........#..",
    ".##########..#..",
    ".#........#..#..",
    ".#........####..",
    ".#........#.....",
    ".##########.....",
    "................",
};

// The same two sheets and a minus sign.
constexpr Icon kDeleteLayerIcon = {
    "................",
    "................",
    "................",
    ".........######.",
    ".........######.",
    "................",
    "................",
    "................",
    "....##########..",
    "....#........#..",
    ".##########..#..",
    ".#........#..#..",
    ".#........####..",
    ".#........#.....",
    ".##########.....",
    "................",
};

// The same two sheets and an arrow pointing up.
constexpr Icon kMoveLayerUpIcon = {
    "................",
    "...........##...",
    "..........####..",
    ".........######.",
    "...........##...",
    "...........##...",
    "...........##...",
    "................",
    "....##########..",
    "....#........#..",
    ".##########..#..",
    ".#........#..#..",
    ".#........####..",
    ".#........#.....",
    ".##########.....",
    "................",
};

// The same two sheets and an arrow pointing down.
constexpr Icon kMoveLayerDownIcon = {
    "................",
    "...........##...",
    "...........##...",
    "...........##...",
    ".........######.",
    "..........####..",
    "...........##...",
    "................",
    "....##########..",
    "....#........#..",
    ".##########..#..",
    ".#........#..#..",
    ".#........####..",
    ".#........#.....",
    ".##########.....",
    "................",
};

const Icon& icon_of(LayerButton button) {
    switch (button) {
    case LayerButton::Add:
        return kAddLayerIcon;
    case LayerButton::Delete:
        return kDeleteLayerIcon;
    case LayerButton::MoveUp:
        return kMoveLayerUpIcon;
    case LayerButton::MoveDown:
        return kMoveLayerDownIcon;
    }
    return kAddLayerIcon;
}

const Icon& icon_of(Tool tool) {
    switch (tool) {
    case Tool::Pencil:
        return kPencilIcon;
    case Tool::Eyedropper:
        return kEyedropperIcon;
    case Tool::Line:
        return kLineIcon;
    case Tool::Rectangle:
        return kRectangleIcon;
    case Tool::Ellipse:
        return kEllipseIcon;
    case Tool::Select:
        return kSelectIcon;
    case Tool::Fill:
        return kFillIcon;
    }
    return kPencilIcon;
}

const Icon& icon_of(ShapeStyle style) {
    return style == ShapeStyle::Filled ? kFilledRectangleIcon : kRectangleIcon;
}

// The button under a window position in a stack of `count` buttons whose first
// one has its top at `first_top`, or -1. A button that would reach below row
// `height` is not there.
int stacked_button_at(int x, int y, int first_top, int count, int height) {
    if (x < Toolbox::kButtonLeft || x >= Toolbox::kButtonLeft + Toolbox::kButtonSize || y < first_top) {
        return -1;
    }
    const int index = (y - first_top) / Toolbox::kButtonPitch;
    const bool in_gap = (y - first_top) % Toolbox::kButtonPitch >= Toolbox::kButtonSize;
    if (index >= count || in_gap || first_top + index * Toolbox::kButtonPitch + Toolbox::kButtonSize > height) {
        return -1;
    }
    return index;
}

// Paints one button with its top at `top`, its icon in `ink`. A button that
// would reach below row `height` is left out rather than cut off; false is
// returned for it.
bool paint_button(PixelBuffer& out, int top, int height, bool selected, const Icon& icon,
                  std::uint32_t ink = Toolbox::kIconPixel) {
    if (top + Toolbox::kButtonSize > height) {
        return false;
    }
    const int left = Toolbox::kButtonLeft;
    const int size = Toolbox::kButtonSize;
    const int icon_inset = (size - Toolbox::kIconSize) / 2;
    fill_rect(out, left, top, size, size, Toolbox::kFramePixel);
    fill_rect(out, left + 1, top + 1, size - 2, size - 2,
              selected ? Toolbox::kSelectedFacePixel : Toolbox::kFacePixel);
    for (int y = 0; y < Toolbox::kIconSize; ++y) {
        for (int x = 0; x < Toolbox::kIconSize; ++x) {
            if (icon[y][x] == '#') {
                fill_rect(out, left + icon_inset + x, top + icon_inset + y, 1, 1, ink);
            }
        }
    }
    return true;
}

}  // namespace

int Toolbox::button_at(int x, int y, int height) {
    return stacked_button_at(x, y, kFirstButtonTop, kToolCount, height);
}

int Toolbox::style_at(int x, int y, int height) {
    return stacked_button_at(x, y, kFirstStyleTop, kStyleCount, height);
}

int Toolbox::layer_button_at(int x, int y, int height) {
    return stacked_button_at(x, y, kFirstLayerButtonTop, kLayerButtonCount, height);
}

bool Toolbox::layer_button_works(LayerButton button, const Layers& layers) {
    switch (button) {
    case LayerButton::Add:
        return true;
    case LayerButton::Delete:
        return layers.count() > 1;
    case LayerButton::MoveUp:
        return layers.active_index() < layers.count() - 1;
    case LayerButton::MoveDown:
        return layers.active_index() > 0;
    }
    return false;
}

int Toolbox::layer_mark_at(int x, int y, int height, int layers) {
    if (x < kButtonLeft || x >= kButtonLeft + kButtonSize || y < kFirstLayerMarkTop) {
        return -1;
    }
    const int place = (y - kFirstLayerMarkTop) / kLayerMarkPitch;
    const bool in_gap = (y - kFirstLayerMarkTop) % kLayerMarkPitch >= kLayerMarkHeight;
    if (place >= layers || in_gap || layer_mark_top(place) + kLayerMarkHeight > height) {
        return -1;
    }
    return place;
}

bool Toolbox::layer_icon_has_ink(LayerButton button, int x, int y) {
    if (x < 0 || y < 0 || x >= kIconSize || y >= kIconSize) {
        return false;
    }
    return icon_of(button)[y][x] == '#';
}

bool Toolbox::icon_has_ink(Tool tool, int x, int y) {
    if (x < 0 || y < 0 || x >= kIconSize || y >= kIconSize) {
        return false;
    }
    return icon_of(tool)[y][x] == '#';
}

bool Toolbox::style_icon_has_ink(ShapeStyle style, int x, int y) {
    if (x < 0 || y < 0 || x >= kIconSize || y >= kIconSize) {
        return false;
    }
    return icon_of(style)[y][x] == '#';
}

void Toolbox::paint(PixelBuffer& out, int height, Tool selected, ShapeStyle style, const Layers& layers) {
    fill_rect(out, 0, 0, kWidth, height, kBackgroundPixel);
    for (int index = 0; index < kToolCount; ++index) {
        const Tool button_tool = tool(index);
        if (!paint_button(out, button_top(button_tool), height, button_tool == selected, icon_of(button_tool))) {
            return;
        }
    }
    // The dividing line is there only when at least the first style button is.
    if (has_styles(selected) && kFirstStyleTop + kButtonSize <= height) {
        fill_rect(out, kButtonLeft, kDividerTop, kButtonSize, 1, kFramePixel);
        for (int index = 0; index < kStyleCount; ++index) {
            const ShapeStyle button_style = Toolbox::style(index);
            if (!paint_button(out, style_top(button_style), height, button_style == style, icon_of(button_style))) {
                break;
            }
        }
    }
    // The same goes for the second dividing line and the first layer button.
    if (kFirstLayerButtonTop + kButtonSize > height) {
        return;
    }
    fill_rect(out, kButtonLeft, kLayerDividerTop, kButtonSize, 1, kFramePixel);
    for (int index = 0; index < kLayerButtonCount; ++index) {
        const LayerButton button = layer_button(index);
        if (!paint_button(out, layer_button_top(button), height, false, icon_of(button),
                          layer_button_works(button, layers) ? kIconPixel : kDimIconPixel)) {
            return;
        }
    }
    for (int place = 0; place < layers.count(); ++place) {
        const int top = layer_mark_top(place);
        if (top + kLayerMarkHeight > height) {
            return;
        }
        const int layer = layers.count() - 1 - place;
        fill_rect(out, kButtonLeft, top, kButtonSize, kLayerMarkHeight, kFramePixel);
        fill_rect(out, kButtonLeft + 1, top + 1, kButtonSize - 2, kLayerMarkHeight - 2,
                  layer == layers.active_index() ? kSelectedFacePixel : kFacePixel);
        if (!layers.hidden(layer)) {
            continue;
        }
        // A hidden layer's frame is dashed: the gaps are painted over it.
        for (int y = 0; y < kLayerMarkHeight; ++y) {
            for (int x = 0; x < kButtonSize; ++x) {
                const bool frame = x == 0 || y == 0 || x == kButtonSize - 1 || y == kLayerMarkHeight - 1;
                if (frame && !hidden_mark_frame_has_ink(x, y)) {
                    fill_rect(out, kButtonLeft + x, top + y, 1, 1, kBackgroundPixel);
                }
            }
        }
    }
}

}  // namespace minipaint
