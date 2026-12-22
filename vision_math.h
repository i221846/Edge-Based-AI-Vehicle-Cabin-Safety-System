// =============================================================================
// vision_math.h  -  Tiny picture maths for the camera (no AI needed).
// We only need: "how bright is the picture?" and "did something move?".
// =============================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace cabin {

// Average brightness (0..255) of n grey pixels.
float meanLuma(const uint8_t* pixels, size_t n);

// How different two pictures are, ignoring overall brightness changes
// (so switching the IR light on does not look like movement). Result 0..255.
float meanAbsDiffNormalized(const uint8_t* a, const uint8_t* b, size_t n);

// Converts RGB565 (2 bytes per pixel, high byte first) into 8-bit brightness.
void rgb565ToLuma(const uint8_t* src, size_t pixel_count, uint8_t* dst);

}  // namespace cabin
