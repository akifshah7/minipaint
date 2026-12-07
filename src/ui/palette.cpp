#include "ui/palette.h"

namespace minipaint {

namespace {

constexpr Colour kColours[Palette::kSwatchCount] = {
    {0, 0, 0, 255},       // black
    {255, 255, 255, 255}, // white
    {128, 128, 128, 255}, // dark grey
    {192, 192, 192, 255}, // light grey
    {128, 0, 0, 255},     // dark red
    {255, 0, 0, 255},     // red
    {128, 128, 0, 255},   // olive
    {255, 255, 0, 255},   // yellow
    {0, 128, 0, 255},     // dark green
    {0, 255, 0, 255},     // green
    {0, 128, 128, 255},   // teal
    {0, 255, 255, 255},   // cyan
    {0, 0, 128, 255},     // navy
    {0, 0, 255, 255},     // blue
    {128, 0, 128, 255},   // purple
    {255, 0, 255, 255},   // magenta
    {0, 0, 0, 0},         // transparent
};

void paint_box(PixelBuffer& out, int left, int top, int size, Colour colour) {
    fill_rect(out, left, top, size, size, Palette::kFramePixel);
    fill_rect_shown(out, left + 1, top + 1, size - 2, size - 2, colour);
}

}  // namespace

Colour Palette::colour(int index) {
    return kColours[index];
}

int Palette::swatch_at(int x, int y) {
    if (y < kSwatchTop || y >= kSwatchTop + kSwatchSize || x < kFirstSwatchLeft) {
        return -1;
    }
    const int index = (x - kFirstSwatchLeft) / kSwatchPitch;
    const bool in_gap = (x - kFirstSwatchLeft) % kSwatchPitch >= kSwatchSize;
    if (index >= kSwatchCount || in_gap) {
        return -1;
    }
    return index;
}

void Palette::paint(PixelBuffer& out, int top, Colour primary, Colour secondary) {
    fill_rect(out, 0, top, out.width, kHeight, kBackgroundPixel);
    paint_box(out, kSecondaryLeft, top + kSecondaryTop, kCurrentSize, secondary);
    paint_box(out, kPrimaryLeft, top + kPrimaryTop, kCurrentSize, primary);
    for (int index = 0; index < kSwatchCount; ++index) {
        paint_box(out, swatch_left(index), top + kSwatchTop, kSwatchSize, colour(index));
    }
}

}  // namespace minipaint
