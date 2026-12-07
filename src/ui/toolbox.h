#pragma once

#include <cstdint>

#include "core/layers.h"
#include "core/tools.h"
#include "ui/pixels.h"

namespace minipaint {

// The column of tool buttons down the left edge of the window. Each button
// shows an icon only; the current tool's button has a white face.
//
// Below the tool buttons, under a dividing line, come the style buttons: the
// ways the current tool can draw, with the one in use on a white face. They
// are there only while the current tool has styles: the rectangle and the
// ellipse, each outline or filled.
//
// Below the place of the style buttons, under a second dividing line that is
// always there, come the four layer buttons. A click on the first puts a new
// layer on top of the picture, a click on the second deletes the layer the
// tools draw on, and a click on the third or the fourth moves that layer one
// place up or down among the others. They are not tools, so their faces are
// never white. The icon of one that would do nothing just now is dim: the
// second while the picture has one layer, which cannot be deleted, the third
// while the layer the tools draw on is the top one, and the fourth while it
// is the bottom one. Under them is one flat mark for each layer of the
// picture, the
// top layer's first; the mark of the layer the tools draw on has a white
// face, and a click on another layer's mark makes that the layer they draw
// on. A right click on a mark hides its layer, or shows it again; the mark
// of a hidden layer has a dashed frame.
// What the layer buttons do, in the order they are stacked.
enum class LayerButton { Add, Delete, MoveUp, MoveDown };

struct Toolbox {
    static constexpr int kWidth = 36;
    static constexpr int kToolCount = 7;

    // Buttons are squares, a one-pixel frame included, stacked from the top.
    static constexpr int kButtonSize = 28;
    static constexpr int kButtonLeft = 4;
    static constexpr int kFirstButtonTop = 4;
    static constexpr int kButtonPitch = 32;

    // Style buttons look like tool buttons and are stacked the same way. The
    // one-pixel dividing line has five clear rows above and below it.
    static constexpr int kStyleCount = 2;
    static constexpr int kDividerTop = kFirstButtonTop + (kToolCount - 1) * kButtonPitch + kButtonSize + 5;
    static constexpr int kFirstStyleTop = kDividerTop + 6;

    // The second dividing line, the layer buttons, which are stacked like the
    // tool buttons, and the layer marks, which are as wide as a button and
    // stacked the same way, only flatter.
    static constexpr int kLayerButtonCount = 4;
    static constexpr int kLayerDividerTop = kFirstStyleTop + (kStyleCount - 1) * kButtonPitch + kButtonSize + 5;
    static constexpr int kFirstLayerButtonTop = kLayerDividerTop + 6;
    static constexpr int kLayerMarkHeight = 6;
    static constexpr int kLayerMarkPitch = 8;
    static constexpr int kFirstLayerMarkTop =
        kFirstLayerButtonTop + (kLayerButtonCount - 1) * kButtonPitch + kButtonSize + 6;

    // Icons are squares, centred on their button.
    static constexpr int kIconSize = 16;

    static constexpr std::uint32_t kBackgroundPixel = 0xFFC0C0C0;
    static constexpr std::uint32_t kFramePixel = 0xFF404040;
    static constexpr std::uint32_t kFacePixel = 0xFFC0C0C0;
    static constexpr std::uint32_t kSelectedFacePixel = 0xFFFFFFFF;
    static constexpr std::uint32_t kIconPixel = 0xFF000000;
    // The icon of a button that would do nothing just now.
    static constexpr std::uint32_t kDimIconPixel = 0xFF808080;

    // The tool on button 0..kToolCount-1.
    static constexpr Tool tool(int index) { return static_cast<Tool>(index); }

    static constexpr int button_top(Tool tool) {
        return kFirstButtonTop + static_cast<int>(tool) * kButtonPitch;
    }

    // The button under a window position, or -1 when there is none. `height` is
    // how far down the column reaches; buttons that do not fit are not there.
    static int button_at(int x, int y, int height);

    // True where the tool's icon has ink; x and y are 0..kIconSize-1.
    static bool icon_has_ink(Tool tool, int x, int y);

    static constexpr bool has_styles(Tool tool) { return tool == Tool::Rectangle || tool == Tool::Ellipse; }

    // The style on style button 0..kStyleCount-1.
    static constexpr ShapeStyle style(int index) { return static_cast<ShapeStyle>(index); }

    static constexpr int style_top(ShapeStyle style) {
        return kFirstStyleTop + static_cast<int>(style) * kButtonPitch;
    }

    // The style button under a window position, or -1 when there is none,
    // under the same rules as button_at. This is where the buttons are when
    // they are shown; whether they are is up to has_styles.
    static int style_at(int x, int y, int height);

    static bool style_icon_has_ink(ShapeStyle style, int x, int y);

    // The layer button 0..kLayerButtonCount-1.
    static constexpr LayerButton layer_button(int index) { return static_cast<LayerButton>(index); }

    static constexpr int layer_button_top(LayerButton button) {
        return kFirstLayerButtonTop + static_cast<int>(button) * kButtonPitch;
    }

    // The layer button under a window position, or -1 when there is none,
    // under the same rules as button_at.
    static int layer_button_at(int x, int y, int height);

    static bool layer_icon_has_ink(LayerButton button, int x, int y);

    // True when a click on the button would do something with the picture
    // as it is. Its icon is dim when not.
    static bool layer_button_works(LayerButton button, const Layers& layers);

    // The top of a layer's mark: place 0 is the top layer's, place 1 that of
    // the layer under it, and so on down the column.
    static constexpr int layer_mark_top(int place) { return kFirstLayerMarkTop + place * kLayerMarkPitch; }

    // The place of the layer mark under a window position, or -1 when there
    // is none, under the same rules as button_at. `layers` is how many
    // layers the picture has, and so how many marks there are. The layer at
    // a place is layers - 1 - place, counted from the bottom one as 0.
    static int layer_mark_at(int x, int y, int height, int layers);

    // Paints the column from the top of the window down to row `height`.
    // `style` is the style in use, shown when the selected tool has styles.
    // `layers` is the picture: how many layers it has, which of them the
    // tools draw on and which are hidden. Marks that do not fit are left
    // out, the lowest layers' first.
    static void paint(PixelBuffer& out, int height, Tool selected, ShapeStyle style, const Layers& layers);

    // True where the frame of a hidden layer's mark is painted: dashes of
    // two pixels with gaps of two, which show the toolbox behind them. x and
    // y are measured from the mark's top-left corner, and are on its frame.
    static constexpr bool hidden_mark_frame_has_ink(int x, int y) { return (x + y) % 4 < 2; }
};

}  // namespace minipaint
