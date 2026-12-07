#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/canvas.h"

namespace minipaint {

// The picture as the bytes of a PNG file. There is one format: red, green,
// blue and alpha at 8 bits each, not interlaced. Every pixel is written
// exactly as it is on the canvas, the colour of fully transparent pixels
// included.
std::vector<std::uint8_t> encode_png(const Canvas& canvas);

// Writes the picture to a PNG file, replacing any file already there. Returns
// false, with the reason in `error`, if the file could not be written in full.
bool save_png(const Canvas& canvas, const std::string& path, std::string& error);

// Turns the bytes of a PNG file into a picture: the canvas takes the file's
// size and pixels. So far every kind of file of 8 bits or fewer that is not
// interlaced can be read, whichever program wrote it: the one encode_png
// writes; the same without alpha, whose pixels are all opaque; palette
// pictures at 1, 2, 4 or 8 bits a pixel, with the alphas of the palette's
// colours if the file gives them; and greyscale pictures at 1, 2, 4 or 8
// bits, or at 8 bits with alpha, whose shades become colours with red, green
// and blue alike. Pixels that are fully transparent all become kTransparent,
// whatever colour the file gave them.
//
// Returns false, with the reason in `error` and the canvas left as it was, if
// the bytes are not a PNG file, the file is damaged or cut off, it is of
// another format, or the picture is larger than a canvas can be.
bool decode_png(const std::uint8_t* data, std::size_t size, Canvas& canvas, std::string& error);

// Reads a PNG file into the canvas, in the same way.
bool load_png(const std::string& path, Canvas& canvas, std::string& error);

}  // namespace minipaint
