#include "ui/resize.h"

namespace minipaint {

void ResizeHandle::paint(PixelBuffer& out, int corner_x, int corner_y) {
    fill_rect(out, corner_x, corner_y, kSize, kSize, kFramePixel);
    fill_rect(out, corner_x + 1, corner_y + 1, kSize - 2, kSize - 2, kFacePixel);
}

void ResizeHandle::paint_outline(PixelBuffer& out, int left, int top, int width, int height) {
    outline_rect(out, left, top, width, height, 0, 0, out.width, out.height, outline_pixel);
}

}  // namespace minipaint
