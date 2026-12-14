/*
 * Copyright (C) OpenTX
 *
 * Source:
 *  https://github.com/opentx/libopenui
 *
 * This file is a part of libopenui library.
 *
 * This library is free software; you can redistribute it and/or
 * modify it underresult the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 */

#include <math.h>
#include <algorithm>
#include "bitmapbuffer.h"
#include "libopenui_depends.h"
#include "libopenui_helpers.h"
#include "libopenui_file.h"
#include "font.h"
#include "file_reader.h"
#include "intconversions.h"

#if !defined(SIMULATION)
#pragma GCC push_options
#pragma GCC optimize("O3")
#endif

void BitmapBuffer::drawBitmap(coord_t x, coord_t y, const Bitmap * bitmap, coord_t srcx, coord_t srcy, coord_t srcw, coord_t srch, float scale)
{
  if (!data || !bitmap)
    return;

  APPLY_OFFSET();

  if (x >= xmax || y >= ymax)
    return;

  coord_t bmpw = bitmap->width();
  coord_t bmph = bitmap->height();

  if (srcw == 0)
    srcw = bmpw;
  if (srch == 0)
    srch = bmph;
  if (srcx + srcw > bmpw)
    srcw = bmpw - srcx;
  if (srcy + srch > bmph)
    srch = bmph - srcy;

  if (scale == 0) {
    if (x < xmin) {
      srcw += x - xmin;
      srcx -= x - xmin;
      x = xmin;
    }
    if (y < ymin) {
      srch += y - ymin;
      srcy -= y - ymin;
      y = ymin;
    }
    if (x + srcw > xmax) {
      srcw = xmax - x;
    }
    if (y + srch > ymax) {
      srch = ymax - y;
    }

    if (srcw <= 0 || srch <= 0) {
      return;
    }

    if (bitmap->getFormat() == BMP_ARGB4444)
      DMACopyAlphaBitmap(data, DEST_FORMAT_ARGUMENT(_format == BMP_ARGB4444) _width, _height, x, y, bitmap->getData(), DEST_FORMAT_ARGUMENT(true) bmpw, bmph, srcx, srcy, srcw, srch);
#if defined(DEST_FORMAT_ARGB4444_SUPPORT)
    else if (_format == BMP_ARGB4444)
      DMACopyAlphaBitmap(data, true, _width, _height, x, y, bitmap->getData(), bitmap->getFormat() == BMP_ARGB4444, bmpw, bmph, srcx, srcy, srcw, srch);
#endif
    else
      DMACopyBitmap(data, _width, _height, x, y, bitmap->getData(), bmpw, bmph, srcx, srcy, srcw, srch);
  }
  else {
    if (x < xmin) {
      srcw += (x - xmin) / scale;
      srcx -= (x - xmin) / scale;
      x = xmin;
    }
    if (y < ymin) {
      srch += (y - ymin) / scale;
      srcy -= (y - ymin) / scale;
      y = ymin;
    }
    if (x + srcw * scale > xmax) {
      srcw = int(ceil((xmax - x) / scale));
    }
    if (y + srch * scale > ymax) {
      srch = int(ceil((ymax - y) / scale));
    }

    if (srcw <= 0 || srch <= 0) {
      return;
    }

    auto scaledw = min<int>(xmax - xmin, ceil(scale * srcw));
    auto scaledh = min<int>(ymax - ymin, ceil(scale * srch));

    if (x + scaledw > xmax)
      scaledw = xmax - x;
    if (y + scaledh > ymax)
      scaledh = ymax - y;

    if (getFormat() == BMP_ARGB4444)  {
      for (int i = 0; i < scaledh; i++) {
        pixel_t * p = getPixelPtrAbs(x, y + i);
        const pixel_t * qstart = bitmap->getPixelPtrAbs(srcx, srcy + int(i / scale));
        for (int j = 0; j < scaledw; j++) {
          const pixel_t * q = qstart;
          q = bitmap->getNextPixel(q, j / scale);
          if (bitmap->getFormat() == BMP_RGB565) {
            RGB_SPLIT(*q, r, g, b);
            drawPixel(p, ARGB_JOIN(0xF, r>>1, g>>2, b>>1));
          }
          else {  // bmp->getFormat() == BMP_ARGB4444
            drawPixel(p, *q);
          }
          p = getNextPixel(p);
        }
      }
    }
    else {
      for (int i = 0; i < scaledh; i++) {
        pixel_t * p = getPixelPtrAbs(x, y + i);
        const pixel_t * qstart = bitmap->getPixelPtrAbs(srcx, srcy + min<int>(bmph - 1, int(i / scale)));
        for (int j = 0; j < scaledw; j++) {
          const pixel_t * q = qstart;
          q = bitmap->getNextPixel(q, j / scale);
          if (bitmap->getFormat() == BMP_ARGB4444) {
            ARGB_SPLIT(*q, a, r, g, b);
            drawAlphaPixel(p, a, RGB_JOIN(r<<1, g<<2, b<<1));
          }
          else {
            drawPixel(p, *q);
          }
          p = getNextPixel(p);
        }
      }
    }
  }
}

void BitmapBuffer::drawScaledBitmap(const Bitmap * bitmap, coord_t x, coord_t y, coord_t w, coord_t h)
{
  if (bitmap) {
    auto scale = bitmap->getScale(w, h);
    int xshift = (w - (bitmap->width() * scale)) / 2;
    int yshift = (h - (bitmap->height() * scale)) / 2;
    drawBitmap(x + xshift, y + yshift, bitmap, 0, 0, 0, 0, scale);
  }
}

void BitmapBuffer::drawAlphaPixel(pixel_t * p, uint8_t alpha, Color565 color)
{
  if (_format == BMP_RGB565) {
    if (alpha == ALPHA_MAX) {
      drawPixel(p, color);
    }
    else if (alpha != 0) {
      uint8_t bgAlpha = ALPHA_MAX - alpha;
      RGB_SPLIT(color, red, green, blue);
      RGB_SPLIT(*p, bgRed, bgGreen, bgBlue);
      uint16_t r = (bgRed * bgAlpha + red * alpha) / ALPHA_MAX;
      uint16_t g = (bgGreen * bgAlpha + green * alpha) / ALPHA_MAX;
      uint16_t b = (bgBlue * bgAlpha + blue * alpha) / ALPHA_MAX;
      drawPixel(p, RGB_JOIN(r, g, b));
    }
  }
  else if (_format == BMP_ARGB4444) {
    if (alpha == ALPHA_MAX) {
      drawPixel(p, RGB565_TO_ARGB4444(color, 0xFF));
    }
    else if (alpha != 0) {
      // https://en.wikipedia.org/wiki/Alpha_compositing
      ARGB_SPLIT(*p, bgAlpha, bgRed, bgGreen, bgBlue);
      if (bgAlpha == 0) {
        drawPixel(p, RGB565_TO_ARGB4444(color, alpha << 4));
      }
      else {
        RGB_SPLIT(color, red, green, blue);
        red >>= 1;
        green >>= 2;
        blue >>= 1;
        uint16_t a = alpha + (bgAlpha * (ALPHA_MAX - alpha)) / ALPHA_MAX;
        uint16_t r = min<uint8_t>(0x0F, (red * alpha + bgRed * bgAlpha) / a);
        uint16_t g = min<uint8_t>(0x0F, (green * alpha + bgGreen * bgAlpha) / a);
        uint16_t b = min<uint8_t>(0x0F, (blue * alpha + bgBlue * bgAlpha) / a);
        drawPixel(p, ARGB_JOIN(a, r, g, b));
      }
    }
  }
}

void BitmapBuffer::drawHorizontalLine(coord_t x, coord_t y, coord_t w, LcdColor color, uint8_t pat)
{
  APPLY_OFFSET();

  coord_t h = 1;
  if (!applyClippingRect(x, y, w, h))
    return;

  drawHorizontalLineAbs(x, y, w, color, pat);
}

void BitmapBuffer::drawHorizontalLineAbs(coord_t x, coord_t y, coord_t w, LcdColor color, uint8_t pat)
{
  pixel_t * p = getPixelPtrAbs(x, y);
  auto rgb565 = COLOR_TO_RGB565(color);
  uint8_t alpha = GET_COLOR_ALPHA(color);

  if (pat == SOLID) {
    while (w--) {
      drawAlphaPixel(p, alpha, rgb565);
      p = getNextPixel(p, 1);
    }
  }
  else {
    while (w--) {
      if (pat & 1) {
        drawAlphaPixel(p, alpha, rgb565);
        pat = (pat >> 1) | 0x80;
      }
      else {
        pat = pat >> 1;
      }
      p = getNextPixel(p, 1);
    }
  }
}

template <class T>
T ror(T n, unsigned d)
{
   return (n >> d) | (n << (sizeof(n) * 8 - d));
}

void BitmapBuffer::drawVerticalLine(coord_t x, coord_t y, coord_t h, LcdColor color, uint8_t pat)
{
  APPLY_OFFSET();

  coord_t w = 1;
  coord_t h0 = h;
  if (!applyClippingRect(x, y, w, h))
    return;

  if (h0 != h) {
    pat = ror<uint8_t>(pat, (h0 - h) & 7);
  }

  auto rgb565 = COLOR_TO_RGB565(color);
  uint8_t alpha = GET_COLOR_ALPHA(color);

  if (pat == SOLID) {
    while (h--) {
      drawAlphaPixelAbs(x, y, alpha, rgb565);
      y++;
    }
  }
  else {
    if (pat == DOTTED && !(y & 1)) {
      pat = ~pat;
    }
    while (h--) {
      if (pat & 1) {
        drawAlphaPixelAbs(x, y, alpha, color);
        pat = (pat >> 1) | 0x80;
      }
      else {
        pat = pat >> 1;
      }
      y++;
    }
  }
}

// Anti-aliased line (Wu), the offsets are already applied. The end points are pixel centers, so the line is fully
// opaque there; the coverage of the 2 pixels crossed by the line on each column (row if steep) is split by the
// fractional part of the intercept.
void BitmapBuffer::drawAntialiasedLine(coord_t x1, coord_t y1, coord_t x2, coord_t y2, Color565 color, uint8_t alpha)
{
  const bool steep = abs(y2 - y1) > abs(x2 - x1);
  if (steep) {
    std::swap(x1, y1);
    std::swap(x2, y2);
  }
  if (x1 > x2) {
    std::swap(x1, x2);
    std::swap(y1, y2);
  }

  const float gradient = float(y2 - y1) / (x2 - x1);   // x2 > x1: the line is not a point

  // only the part of the line inside the clipping area on the main axis
  const int from = std::max<int>(x1, steep ? ymin : xmin);
  const int to = std::min<int>(x2, (steep ? ymax : xmax) - 1);

  auto plot = [&](coord_t major, coord_t minor, float coverage) {
    auto a = uint8_t(coverage * alpha + 0.5f);
    if (a) {
      coord_t px = steep ? minor : major;
      coord_t py = steep ? major : minor;
      if (applyPixelClippingRect(px, py)) {
        drawAlphaPixelAbs(px, py, a, color);
      }
    }
  };

  for (int m = from; m <= to; m++) {
    float v = y1 + gradient * (m - x1);
    float fl = floorf(v);
    float fraction = v - fl;
    plot(m, coord_t(fl), 1 - fraction);
    if (fraction > 0) {
      plot(m, coord_t(fl) + 1, fraction);
    }
  }
}

void BitmapBuffer::drawLine(coord_t x1, coord_t y1, coord_t x2, coord_t y2, LcdColor color, uint8_t pat, bool antialias)
{
// ----------------------------------------------------------------------------
// Bresenham Line Drawing with Built-In Clipping
//
// This C++ implementation is based on the algorithm described in the paper:
//   "Bresenham's Line Generation Algorithm with Built-in Clipping"
//   by Yevgeny P. Kuzmin
//
// It also derives from the Python implementation by Campbell Barton (ideasman42):
//   https://gitlab.com/ideasman42/bresenham-line-plot-clip-py
//
// The original Python version is licensed under the Apache License 2.0,
// which is compatible with the LGPLv3 license used by the libopenui project.
//
// This C++ translation and adaptation for use in libopenui was developed by:
//   luftruepel, 2025
//
// ----------------------------------------------------------------------------
// Apache License, Version 2.0:
// ----------------------------------------------------------------------------
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at:
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
// ----------------------------------------------------------------------------


  // Offsets
  x1 += offsetX;
  y1 += offsetY;
  x2 += offsetX;
  y2 += offsetY;

  auto rgb565 = COLOR_TO_RGB565(color);
  uint8_t alpha = GET_COLOR_ALPHA(color);

  // ------------------
  // Case: single point
  // ------------------
  if (x1 == x2 && y1 == y2) {
    if (x1 >= xmin && x1 < xmax && y1 >= ymin && y1 < ymax) {
      drawAlphaPixelAbs(x1, y1, alpha, rgb565);
    }
    return;
  }

  // -------------------
  // Case: vertical line
  // -------------------
  if (x1 == x2) {
    // Case: vertical line completely outside of the clipping area (left or right)
    if (x1 < xmin || x1 >= xmax) {
      return;
    }

    // Sorting the coordinates to avoid further case differentiation
    if (y1 > y2) {
      std::swap(y1, y2);
    }

    // Case: vertical line completely outside of the clipping area (top or bottom)
    if (y2 < ymin || y1 >= ymax) {
      return;
    }

    // If necessary, adjust the y-coordinates to fit within the clipping area
    y1 = std::max(y1, ymin);
    y2 = std::min<coord_t>(y2, ymax - 1);

    // Loop through the y-coordinates and draw pixels
    for (int y = y1; y <= y2; ++y) {
      if ((1 << (y % 8)) & pat) {
        drawAlphaPixelAbs(x1, y, alpha, rgb565);
      }
    }

    return;
  }
  
  // ---------------------
  // Case: horizontal line
  // ---------------------
  if (y1 == y2) {
    // Case: horizontal line completely outside of the clipping area (top or bottom)
    if (y1 < ymin || y1 >= ymax) {
      return;
    }

    // Sorting the coordinates to avoid further case differentiation
    if (x1 > x2) {
      std::swap(x1, x2);
    }

    // Case: horizontal line completely outside of the clipping area (left or right)
    if (x2 < xmin || x1 >= xmax) {
      return;
    }

    // If necessary, adjust the x-coordinates to fit within the clipping area
    x1 = std::max(x1, xmin);
    x2 = std::min<coord_t>(x2, xmax - 1);

    // Loop through the x-coordinates and draw pixels
    for (int x = x1; x <= x2; ++x) {
      if ((1 << (x % 8)) & pat) {
        drawAlphaPixelAbs(x, y1, alpha, rgb565);
      }
    }

    return;
  }

  // the patterns are not anti-aliased
  if (antialias && pat == SOLID) {
    drawAntialiasedLine(x1, y1, x2, y2, rgb565, alpha);
    return;
  }

  // ------------------
  // Case: general line
  //   Check whether the line lies outside the clipping area, or if not, transform the coordinates if necessary to simplify the clipping logic
  // ------------------
  int sign_x, sign_y;

  // Use local copies of the clipping bounds to avoid modifying the original global values during coordinate transformations.
  // xmax/ymax are exclusive (== width/height); the algorithm below treats these bounds as the last drawable coordinate.
  int clip_xmin = xmin;
  int clip_xmax = xmax - 1;
  int clip_ymin = ymin;
  int clip_ymax = ymax - 1;

  if (x1 < x2) {
    // Case: line completely outside the clipping area (left or right)
    if (x1 > clip_xmax || x2 < clip_xmin) {
      return;
    }

    sign_x = 1;
  } 
  else {
    // Case: line completely outside the clipping area (left or right)
    if (x2 > clip_xmax || x1 < clip_xmin) {
      return;
    }

    sign_x = -1;

    // Transformation of the cooordinates. Due to the transformation delta_x and delta_y are allways positive, so the same logic can be used for both cases.
    x1 = -x1;
    x2 = -x2;
    clip_xmin = -clip_xmin;
    clip_xmax = -clip_xmax;
    std::swap(clip_xmin, clip_xmax);
  }

  if (y1 < y2) {
    // Case: line completely outside of the clipping area (top or bottom)
    if (y1 > clip_ymax || y2 < clip_ymin) {
      return;
    }

    sign_y = 1;
  } 
  else {
    // Case: line completely outside of the clipping area (top or bottom)
    if (y2 > clip_ymax || y1 < clip_ymin) {
      return;
    }

    sign_y = -1;

    // Transformation of the cooordinates. Due to the transformation delta_x and delta_y are allways positive, so the same logic can be used for both cases.
    y1 = -y1;
    y2 = -y2;
    clip_ymin = -clip_ymin;
    clip_ymax = -clip_ymax;
    std::swap(clip_ymin, clip_ymax);
  }

  // Calculation of parameters for Bresenham's line algorithm
  int delta_x = x2 - x1;
  int delta_y = y2 - y1;
  int delta_x_step = 2*delta_x;
  int delta_y_step = 2*delta_y;

  int x_pos = x1;
  int y_pos = y1;
  
  // --------------
  // Case: 45° line
  // --------------
  if (delta_x == delta_y) {
    
    bool set_exit = false;

    // Step 1: Apply clipping to the line starting point (x1, y1)

    // Check if the line intersects the top clipping boundary at y=clip_ymin
    if (y1 < clip_ymin) {
      // Determine the x-coordinate where the line (or its infinite extension) intersects y=clip_ymin
      x_pos += clip_ymin - y1;

      // Case: The computed intersection at y=clip_ymin lies beyond the right clipping boundary at x=clip_xmax, so the line is completely outside the clipping area
      if (x_pos > clip_xmax) {
        return;
      }

      // Case: The computed intersection at y=clip_ymin lies on the top clipping boundary (clip_xmin=<x=<clip_xmax), so the line enters at the top edge of the clipping area. If the computed intersection at y=clip_ymin lies on the left of the clipping area (x<clip_xmin), then the line does not intersects the top edge of the clipping area, but possibly intersects the left edge of the clipping area, which is checked in the next step.
      if (x_pos >= clip_xmin) {
        y_pos = clip_ymin;

        // If the line intersects the top edge of the clipping area, then the line cannot intersect the left edge of the clipping area, so the check in the next step is not necessary
        set_exit = true;
      }  
    }
   
    // Check if the line intersects the left clipping boundary at x=clip_xmin
    if (!set_exit && x1 < clip_xmin) {
      // Determine the y-coordinate where the line (or its infinite extension) intersects x=clip_xmin
      y_pos += clip_xmin - x1;

      // Case: The computed intersection at x=clip_xmin lies below the bottom clipping boundary at y=clip_ymax, so the line is completely outside the clipping area. The second condition checks whether the intersection lies exactly on the bottom boundary at y=clip_ymax, but with the residual error in the Bresenham algorithm is large enough to cause a downward step. In this case, the point will not be drawn, and the line is effectively outside the visible area.
      if (y_pos > clip_ymax) {
        return;
      }

      x_pos = clip_xmin;
    }

    // Step 2: Apply clipping to the line end point (x2, y2)
    int x_pos_end = x2;
  
    // Case: The line end point lies below the bottom clipping boundary at y=clip_ymax
    if (y2 > clip_ymax) {
      // Determine the y-coordinate where the line intersects y=clip_ymax
      x_pos_end = x1 + clip_ymax - y1;
    }

    // Ensure the end point does not exceed the clipping area. The +1 is needed because the line drawing loop below uses an exclusive condition (x_pos != x_pos_end), so we must go one step beyond the actual last drawable x position to include it. This adjustment must be applied before the sign-based coordinate back transformation,since applying +1 afterwards would shift the coordinate in the wrong direction when sign_x == -1.
    x_pos_end = std::min(x_pos_end, clip_xmax) + 1; 

    // Back transformation of the line coordinates
    if (sign_y == -1) {
      y_pos = -y_pos;
    }

    if (sign_x == -1) {
      x_pos = -x_pos;
      x_pos_end = -x_pos_end;
    }

    // Line drawing
    while (x_pos != x_pos_end) {
      if ((1 << (x_pos % 8)) & pat) {
        drawAlphaPixelAbs(x_pos, y_pos, alpha, rgb565);
      }
    
      y_pos += sign_y;
      x_pos += sign_x;
    }

  // -----------------------------------------------
  // Case: the line is more horizontal than vertical
  // -----------------------------------------------
  } 
  else if (delta_x > delta_y) {
    int temp;
    int msd;
    int rem;

    int error = delta_y_step - delta_x;
    bool set_exit = false;

    // Step 1: Apply clipping to the line starting point (x1, y1)

    // Check if the line intersects the top clipping boundary at y=clip_ymin
    if (y1 < clip_ymin) {
      // Determine the x-coordinate where the line (or its infinite extension) intersects y=clip_ymin, using Bresenham-style error handling
      temp = (2*(clip_ymin - y1) - 1)*delta_x;
      msd = temp/delta_y_step;
      x_pos += msd;

      // Case: The computed intersection at y=clip_ymin lies beyond the right clipping boundary at x=clip_xmax, so the line is completely outside the clipping area
      if (x_pos > clip_xmax) {
        return;
      }

      // Case: The computed intersection at y=clip_ymin lies on the top clipping boundary (clip_xmin=<x=<clip_xmax), so the line enters at the top edge of the clipping area. If the computed intersection at y=clip_ymin lies on the left of the clipping area (x<clip_xmin), then the line does not intersects the top edge of the clipping area, but possibly intersects the left edge of the clipping area, which is checked in the next step.
      if (x_pos >= clip_xmin) {
        rem = temp - msd*delta_y_step;

        y_pos = clip_ymin;
        error -= rem + delta_x;

        if (rem > 0) {
          x_pos += 1;
          error += delta_y_step;
        }

        // If the line intersects the top edge of the clipping area, then the line cannot intersect the left edge of the clipping area, so the check in the next step is not necessary
        set_exit = true;
      }  
    }
   
    // Check if the line intersects the left clipping boundary at x=clip_xmin
    if (!set_exit && x1 < clip_xmin) {
      // Determine the y-coordinate where the line (or its infinite extension) intersects x=clip_xmin, using Bresenham-style error handling
      temp = delta_y_step*(clip_xmin - x1);
      msd = temp/delta_x_step;
      y_pos += msd;
      rem = temp % delta_x_step;

      // Case: The computed intersection at x=clip_xmin lies below the bottom clipping boundary at y=clip_ymax, so the line is completely outside the clipping area. The second condition checks whether the intersection lies exactly on the bottom boundary at y=clip_ymax, but with the residual error in the Bresenham algorithm is large enough to cause a downward step. In this case, the point will not be drawn, and the line is effectively outside the visible area.
      if (y_pos > clip_ymax || (y_pos == clip_ymax && rem >= delta_x)) {
        return;
      }

      // The computed intersection at x=clip_xmin lies on the left clipping boundary (clip_ymin=<y=<clip_ymax), so the line enters at the left edge of the clipping area.
      x_pos = clip_xmin;
      error += rem;

      if (rem >= delta_x) {
        y_pos += 1;
        error -= delta_x_step;
      }
    }

    // Step 2: Apply clipping to the line end point (x2, y2)
    int x_pos_end = x2;
  
    // Case: The line end point lies below the bottom clipping boundary at y=clip_ymax
    if (y2 > clip_ymax) {
      // Determine the y-coordinate where the line intersects y=clip_ymax, using Bresenham-style error handling
      temp = delta_x_step*(clip_ymax - y1) + delta_x;
      msd = temp/delta_y_step;
      x_pos_end = x1 + msd;

    // Case: The computed intersection at y=clip_ymax lies exactly on the pixel grid (with no residual error remains).
      if ((temp - msd*delta_y_step) == 0) {
        x_pos_end -= 1;
      }
    }

    // Ensure the end point does not exceed the clipping area. The +1 is needed because the Bresenham loop below uses an exclusive condition (x_pos != x_pos_end), so we must go one step beyond the actual last drawable x position to include it. This adjustment must be applied before the sign-based coordinate back transformation,since applying +1 afterwards would shift the coordinate in the wrong direction when sign_x == -1.
    x_pos_end = std::min(x_pos_end, clip_xmax) + 1; 

    // Back transformation of the line coordinates
    if (sign_y == -1) {
      y_pos = -y_pos;
    }

    if (sign_x == -1) {
      x_pos = -x_pos;
      x_pos_end = -x_pos_end;
    }

    // Bresenham's line algorithm
    delta_x_step -= delta_y_step;

    while (x_pos != x_pos_end) {
      if ((1 << (x_pos % 8)) & pat) {
        drawAlphaPixelAbs(x_pos, y_pos, alpha, rgb565);
      }
    
      if (error >= 0) {
        y_pos += sign_y;
        error -= delta_x_step;
      } 
      else {
        error += delta_y_step;
      }

      x_pos += sign_x;
    }

  // --------------------------------------------------------------------------------------------------------------
  // Case:  the line is more vertical than horizontal (same as previous case, but with swapped x and y coordinates)
  // --------------------------------------------------------------------------------------------------------------
  } 
  else {
    int temp;
    int msd;
    int rem;

    int error = delta_x_step - delta_y;
    bool set_exit = false;

    // Step 1: Apply clipping to the line starting point (x1, y1)

    // Check if the line intersects the left clipping boundary at x=clip_xmin
    if (x1 < clip_xmin) {
      // Determine the y-coordinate where the line (or its infinite extension) intersects x=clip_xmin, using Bresenham-style error handling
      temp = (2*(clip_xmin - x1) - 1)*delta_y;
      msd = temp/delta_x_step;
      y_pos += msd;

      // Case: The computed intersection at x=clip_xmin lies below the bottom clipping boundary at y=clip_ymax, so the line is completely outside the clipping area
      if (y_pos > clip_ymax) {
        return;
      }

      // Case: The computed intersection at x=clip_xmin lies on the left clipping boundary (clip_ymin=<y=<clip_ymax), so the line enters at the left edge of the clipping area. If the computed intersection at x=clip_xmin lies above the clipping area (y<clip_ymin), then the line does not intersects the left edge of the clipping area, but possibly intersects the top edge of the clipping area, which is checked in the next step.
      if (y_pos >= clip_ymin) {
        rem = temp - msd*delta_x_step;

        x_pos = clip_xmin;
        error -= rem + delta_y;

        if (rem > 0) {
          y_pos += 1;
          error += delta_x_step;
        }

        // If the line intersects the left edge of the clipping area, then the line cannot intersect the top edge of the clipping area, so the check in the next step is not necessary
        set_exit = true;
      }  
    }
   
    // Check if the line intersects the top clipping boundary at y=clip_ymin
    if (!set_exit && y1 < clip_ymin) {
      // Determine the x-coordinate where the line (or its infinite extension) intersects y=clip_ymin, using Bresenham-style error handling
      temp = delta_x_step*(clip_ymin - y1);
      msd = temp/delta_y_step;
      x_pos += msd;
      rem = temp % delta_y_step;

      // Case: The computed intersection at y=clip_ymin lies on the right of the clipping boundary at x=clip_xmax, so the line is completely outside the clipping area. The second condition checks whether the intersection lies exactly on the right boundary at x=clip_xmax, but with the residual error in the Bresenham algorithm is large enough to cause a rightward step. In this case, the point will not be drawn, and the line is effectively outside the visible area.
      if (x_pos > clip_xmax || (x_pos == clip_xmax && rem >= delta_y)) {
        return;
      }

      // The computed intersection at y=clip_ymin lies on the top clipping boundary (clip_xmin=<x=<clip_xmax), so the line enters at the top edge of the clipping area.
      y_pos = clip_ymin;
      error += rem;

      if (rem >= delta_y) {
        x_pos += 1;
        error -= delta_y_step;
      }
    }

    // Step 2: Apply clipping to the line end point (x2, y2)
    int y_pos_end = y2;
  
    // Case: The line end point lies beyond the right clipping boundary at x=clip_xmax
    if (x2 > clip_xmax) {
      // Determine the y-coordinate where the line intersects x=clip_xmax, using Bresenham-style error handling
      temp = delta_y_step*(clip_xmax - x1) + delta_y;
      msd = temp/delta_x_step;
      y_pos_end = y1 + msd;

    // Case: The computed intersection at x=clip_xmax lies exactly on the pixel grid (with no residual error remains).
      if ((temp - msd*delta_x_step) == 0) {
        y_pos_end -= 1;
      }
    }

    // Ensure the end point does not exceed the clipping area. The +1 is needed because the Bresenham loop below uses an exclusive condition (y_pos != y_pos_end), so we must go one step beyond the actual last drawable y position to include it. This adjustment must be applied before the sign-based coordinate back transformation,since applying +1 afterwards would shift the coordinate in the wrong direction when sign_y == -1.
    y_pos_end = std::min(y_pos_end, clip_ymax) + 1; 

    // Back transformation of the line coordinates
    if (sign_x == -1) {
      x_pos = -x_pos;
    }

    if (sign_y == -1) {
      y_pos = -y_pos;
      y_pos_end = -y_pos_end;
    }

    // Bresenham's line algorithm
    delta_y_step -= delta_x_step;

    while (y_pos != y_pos_end) {
      if ((1 << (y_pos % 8)) & pat) {
        drawAlphaPixelAbs(x_pos, y_pos, alpha, rgb565);
      }
    
      if (error >= 0) {
        x_pos += sign_x;
        error -= delta_y_step;
      } 
      else {
        error += delta_x_step;
      }

      y_pos += sign_y;
    }
  }
}

void BitmapBuffer::fillHorizontalLineWithAlphaOnEnds(coord_t y, float x, float w, LcdColor color, bool antialias)
{
  auto xstart = x;
  auto xend   = x + w;

  if (!antialias) {
    // the pixels whose center is inside, at least one
    auto first = (int)lroundf(xstart);
    auto count = std::max(1, (int)lroundf(xend) - first);
    drawHorizontalLine(first, y, count, color, SOLID);
    return;
  }

  auto xi0 = (int)ceilf(xstart);
  auto xi1 = (int)floorf(xend);

  auto rgb565 = COLOR_TO_RGB565(color);
  uint8_t opacity = GET_COLOR_ALPHA(color);

  // left pixel (alpha)
  if (xi0 > xstart) {
    drawAlphaPixel(xi0 - 1, y, int(round((xi0 - xstart) * opacity)), rgb565);
  }

  // plain line (no alpha)
  if (xi1 >= xi0) {
    drawHorizontalLine(xi0, y, xi1 - xi0 + 1, color, SOLID);
  }

  // right pixel (alpha)
  if (xend > xi1) {
    drawAlphaPixel(xi1 + 1, y, int(round((xend - xi1) * opacity)), rgb565);
  }
}

void BitmapBuffer::fillBottomFlatTriangle(coord_t x0, coord_t y0, coord_t x1, coord_t y12, coord_t x2, LcdColor color, bool antialias)
{
  if (x1 > x2) {
    std::swap(x1, x2);
  }

  auto dy = y12 - y0;
  auto slopex = float(x1 - x0) / dy;
  auto slopew = float(x2 - x1) / dy;

  float x = x0;
  float w = 1;

  for (int y = y0; y <= y12; y++) {
    fillHorizontalLineWithAlphaOnEnds(y, x, w, color, antialias);
    x += slopex;
    w += slopew;
  }
}

void BitmapBuffer::fillTopFlatTriangle(coord_t x0, coord_t y01, coord_t x1, coord_t x2, coord_t y2, LcdColor color, bool antialias)
{
  if (x0 > x1) {
    std::swap(x0, x1);
  }

  auto dy = y2 - y01;
  auto slopex = float(x0 - x2) / dy;
  auto slopew = float(x1 - x0) / dy;

  float x = x2;
  float w = 1;

  for (int y = y2; y >= y01; y--) {
    fillHorizontalLineWithAlphaOnEnds(y, x, w, color, antialias);
    x += slopex;
    w += slopew;
  }
}

void BitmapBuffer::drawFilledTriangle(coord_t x0, coord_t y0, coord_t x1, coord_t y1, coord_t x2, coord_t y2, LcdColor color, bool antialias)
{
  // Sort the points so that y0 <= y1 <= y2
  if (y1 < y0) {
    std::swap(x1, x0);
    std::swap(y1, y0);
  }
  if (y2 < y0) {
    std::swap(x2, x0);
    std::swap(y2, y0);
  }
  if (y2 < y1) {
    std::swap(x2, x1);
    std::swap(y2, y1);
  }

  if (y1 == y2) {
    fillBottomFlatTriangle(x0, y0, x1, y1, x2, color, antialias);
  }
  else if (y0 == y1) {
    fillTopFlatTriangle(x0, y0, x1, x2, y2, color, antialias);
  }
  else {
    coord_t x4 = x0 + multDivRoundClosest(x2 - x0, y1 - y0, y2 - y0);
    fillBottomFlatTriangle(x0, y0, x1, y1, x4, color, antialias);
    fillTopFlatTriangle(x1, y1 + 1, x4, x2, y2, color, antialias);
  }
}

void BitmapBuffer::drawRectangle(coord_t x, coord_t y, coord_t w, coord_t h, LcdColor color, uint8_t thickness, uint8_t pat)
{
  for (unsigned i = 0; i < thickness; i++) {
    drawVerticalLine(x + i, y, h, color, pat);
    drawVerticalLine(x + w - 1 - i, y, h, color, pat);
    drawHorizontalLine(x, y + h - 1 - i, w, color, pat);
    drawHorizontalLine(x, y + i, w, color, pat);
  }
}

void BitmapBuffer::fillRectangle(coord_t x, coord_t y, coord_t w, coord_t h, pixel_t pixel)
{
  APPLY_OFFSET();

  if (!applyClippingRect(x, y, w, h))
    return;

  DMAFillRect(data, DEST_FORMAT_ARGUMENT(_format == BMP_ARGB4444) _width, _height, x, y, w, h, pixel);
}

void BitmapBuffer::drawPlainFilledRectangle(coord_t x, coord_t y, coord_t w, coord_t h, Color565 color)
{
  if (_format == BMP_RGB565)
    fillRectangle(x, y, w, h, color);
  else
    fillRectangle(x, y, w, h, RGB565_TO_ARGB4444(color, 0xFF));
}

void BitmapBuffer::drawMaskFilledRectangle(coord_t x, coord_t y, coord_t w, coord_t h, const Mask * mask, Color565 color)
{
  coord_t maskHeight = mask->height();
  while (h > 0) {
    if (maskHeight > h)
      maskHeight = h;
    coord_t rowx = x;
    coord_t roww = w;
    coord_t maskWidth = mask->width();
    while (roww > 0) {
      if (maskWidth > roww)
        maskWidth = roww;
      drawMask(rowx, y, mask, color, 0, 0, maskWidth, maskHeight);
      rowx += maskWidth;
      roww -= maskWidth;
    }
    y += maskHeight;
    h -= maskHeight;
  }
}

void BitmapBuffer::drawFilledRectangle(coord_t x, coord_t y, coord_t w, coord_t h, LcdColor color, uint8_t pat)
{
  APPLY_OFFSET();

  if (!applyClippingRect(x, y, w, h))
    return;

  if (pat == SOLID) {
    auto rgb565 = COLOR_TO_RGB565(color);
    uint8_t alpha = GET_COLOR_ALPHA(color);
    if (alpha == ALPHA_MAX) {
      DMAFillRect(data, DEST_FORMAT_ARGUMENT(_format == BMP_ARGB4444) _width, _height, x, y, w, h, _format == BMP_RGB565 ? rgb565 : RGB565_TO_ARGB4444(rgb565, 0xFF));
    }
    else if (alpha != 0) {
      DMABlendRect(data, DEST_FORMAT_ARGUMENT(_format == BMP_ARGB4444) _width, _height, x, y, w, h, rgb565, alpha);
    }
  }
  else {
    for (coord_t i = y; i < y + h; i++) {
      drawHorizontalLineAbs(x, i, w, color, pat);
    }
  }
}

// Anti-aliased circle (radius >= 1): the pixel coverage is computed from the distance d between the pixel center and
// the center of the circle.
// - filled: the disc of radius + 0.5, coverage = radius + 1 - d (the pixels with d <= radius are solid, drawn by
//   horizontal runs)
// - outline: a 1 pixel ring centered on radius, coverage = 1 - |d - radius|
// alpha is the opacity of the color (ALPHA_MAX when opaque)
void BitmapBuffer::drawAntialiasedCircle(coord_t x, coord_t y, coord_t radius, Color565 color, uint8_t alpha, bool filled)
{
  auto plot = [&](coord_t px, coord_t py, float coverage) {
    auto a = uint8_t(coverage * alpha + 0.5f);
    if (a) {
      drawAlphaPixel(px, py, a, color);
    }
  };

  // the 4 symmetric pixels (the ones on the axes are drawn once)
  auto plot4 = [&](int dx, int dy, float coverage) {
    plot(x + dx, y + dy, coverage);
    if (dx > 0)
      plot(x - dx, y + dy, coverage);
    if (dy > 0)
      plot(x + dx, y - dy, coverage);
    if (dx > 0 && dy > 0)
      plot(x - dx, y - dy, coverage);
  };

  auto run = [&](coord_t rx, coord_t ry, coord_t w) {
    if (alpha == ALPHA_MAX) {
      drawPlainHorizontalLine(rx, ry, w, color);
    }
    else {
      for (coord_t i = 0; i < w; i++) {
        plot(rx + i, ry, 1);
      }
    }
  };

  const float r = radius;
  if (filled) {
    for (int dy = 0; dy <= radius; dy++) {
      int solid = int(sqrtf(float(radius * radius - dy * dy)));   // |dx| <= solid: d <= radius
      run(x - solid, y + dy, 2 * solid + 1);
      if (dy > 0) {
        run(x - solid, y - dy, 2 * solid + 1);
      }
      for (int dx = solid + 1; ; dx++) {
        float coverage = r + 1 - sqrtf(float(dx * dx + dy * dy));
        if (coverage <= 0)
          break;
        plot4(dx, dy, coverage);
      }
    }
  }
  else {
    const float inner = std::max(0.0f, r - 1);
    const float outer = r + 1;
    for (int dy = 0; dy <= radius + 1; dy++) {
      float innerSquare = inner * inner - float(dy * dy);
      int dx = innerSquare > 0 ? int(sqrtf(innerSquare)) : 0;
      for (; ; dx++) {
        float d = sqrtf(float(dx * dx + dy * dy));
        if (d >= outer)
          break;
        float coverage = 1 - fabsf(d - r);
        if (coverage > 0) {
          plot4(dx, dy, coverage);
        }
      }
    }
  }
}

void BitmapBuffer::drawCircle(coord_t x, coord_t y, coord_t radius, LcdColor color, bool antialias)
{
  if (antialias && radius > 0) {
    drawAntialiasedCircle(x, y, radius, COLOR_TO_RGB565(color), GET_COLOR_ALPHA(color), false);
    return;
  }

  int x1 = radius;
  int y1 = 0;
  int decisionOver2 = 1 - x1;
  auto rgb565 = COLOR_TO_RGB565(color);
  uint8_t alpha = GET_COLOR_ALPHA(color);

  while (y1 <= x1) {
    drawAlphaPixel(x1 + x, y1 + y, alpha, color);
    drawAlphaPixel(y1 + x, x1 + y, alpha, rgb565);
    drawAlphaPixel(-x1 + x, y1 + y, alpha, rgb565);
    drawAlphaPixel(-y1 + x, x1 + y, alpha, rgb565);
    drawAlphaPixel(-x1 + x, -y1 + y, alpha, rgb565);
    drawAlphaPixel(-y1 + x, -x1 + y, alpha, rgb565);
    drawAlphaPixel(x1 + x, -y1 + y, alpha, rgb565);
    drawAlphaPixel(y1 + x, -x1 + y, alpha, rgb565);
    y1++;
    if (decisionOver2 <= 0) {
      decisionOver2 += 2 * y1 + 1;
    }
    else {
      x1--;
      decisionOver2 += 2 * (y1 - x1) + 1;
    }
  }
}

void BitmapBuffer::drawPlainFilledCircle(coord_t x, coord_t y, coord_t radius, Color565 color, bool antialias)
{
  if (antialias && radius > 0) {
    drawAntialiasedCircle(x, y, radius, color, ALPHA_MAX, true);
    return;
  }

  coord_t imax = (radius * 707) / 1000 + 1;
  coord_t sqmax = radius * radius + radius / 2;
  coord_t x1 = radius;
  drawPlainHorizontalLine(x - radius, y, radius * 2 + 1, color);
  for (coord_t i = 1; i <= imax; i++) {
    if ((i * i + x1 * x1) > sqmax) {
      // Draw lines from outside
      if (x1 > imax) {
        drawPlainHorizontalLine(x - i + 1, y + x1, (i - 1) * 2 + 1, color);
        drawPlainHorizontalLine(x - i + 1, y - x1, (i - 1) * 2 + 1, color);
      }
      x1--;
    }
    // Draw lines from inside (center)
    drawPlainHorizontalLine(x - x1, y + i, x1 * 2 + 1, color);
    drawPlainHorizontalLine(x - x1, y - i, x1 * 2 + 1, color);
  }
}

void BitmapBuffer::drawFilledCircle(coord_t x, coord_t y, coord_t radius, LcdColor color, uint8_t pat, bool antialias)
{
  // the patterns are not anti-aliased
  if (antialias && pat == SOLID && radius > 0) {
    drawAntialiasedCircle(x, y, radius, COLOR_TO_RGB565(color), GET_COLOR_ALPHA(color), true);
    return;
  }

  coord_t imax = ((coord_t)((coord_t)radius * 707)) / 1000 + 1;
  coord_t sqmax = (coord_t)radius * (coord_t)radius + (coord_t)radius / 2;
  coord_t x1 = radius;
  drawHorizontalLine(x - radius, y, radius * 2, color, pat);
  for (coord_t i = 1; i <= imax; i++) {
    if ((i * i + x1 * x1) > sqmax) {
      // Draw lines from outside
      if (x1 > imax) {
        drawHorizontalLine(x - i + 1, y + x1, (i - 1) * 2, color, pat);
        drawHorizontalLine(x - i + 1, y - x1, (i - 1) * 2, color, pat);
      }
      x1--;
    }
    // Draw lines from inside (center)
    drawHorizontalLine(x - x1, y + i, x1 * 2, color, pat);
    drawHorizontalLine(x - x1, y - i, x1 * 2, color, pat);
  }
}

class AngularSector
{
  public:
    AngularSector(float startAngle, float endAngle)
    {
      if (endAngle == startAngle) {
        endAngle += 1;
      }

      sweep = fmodf(endAngle - startAngle, 360);
      if (sweep < 0)
        sweep += 360;

      angleToVector(startAngle, sx, sy);
      angleToVector(endAngle, ex, ey);
    }

    // (px, py) relative to the center, Y upwards
    bool contains(int px, int py) const
    {
      if (sweep == 0 /* full circle */ || (px == 0 && py == 0))
        return true;

      // Clockwise from `a` to `b` in a Y-up frame <=> cross(a, b) < 0
      float crossStart = sx * py - sy * px; // cross(start, p)
      float crossEnd = px * ey - py * ex;   // cross(p, end)
      if (sweep < 180) {
        return crossStart <= 0 && crossEnd < 0;
      }
      else if (sweep == 180) {
        return crossStart < 0 || (crossStart == 0 && sx * px + sy * py > 0);
      }
      else {
        // outside the complementary sector [endAngle, startAngle[
        float crossComplementStart = ex * py - ey * px; // cross(end, p)
        float crossComplementEnd = px * sy - py * sx;   // cross(p, start)
        return !(crossComplementStart <= 0 && crossComplementEnd < 0);
      }
    }

    // Fraction (0..1) of the pixel centered on (px, py) covered by the sector, for anti-aliasing:
    // cross(start, p) and cross(p, end) are the signed distances (in pixels) to the start and end
    // rays, as the vectors are unit ones
    float coverage(float px, float py) const
    {
      if (sweep == 0 /* full circle */)
        return 1;

      float crossStart = sx * py - sy * px;
      float crossEnd = px * ey - py * ex;
      if (sweep < 180) {
        return std::min(edgeCoverage(crossStart), edgeCoverage(crossEnd));
      }
      else if (sweep == 180) {
        return edgeCoverage(crossStart);
      }
      else {
        float crossComplementStart = ex * py - ey * px;
        float crossComplementEnd = px * sy - py * sx;
        return 1 - std::min(edgeCoverage(crossComplementStart), edgeCoverage(crossComplementEnd));
      }
    }

  protected:
    float sweep;
    float sx, sy; // start unit vector
    float ex, ey; // end unit vector

    // Pixel coverage against a straight edge, `distance` being negative inside
    static float edgeCoverage(float distance)
    {
      return std::clamp(0.5f - distance, 0.0f, 1.0f);
    }

    static void angleToVector(float angle, float & vx, float & vy)
    {
      angle = fmodf(angle, 360);
      if (angle < 0)
        angle += 360;

      if (angle == 0) {
        vx = 0; vy = 1;
      }
      else if (angle == 90) {
        vx = 1; vy = 0;
      }
      else if (angle == 180) {
        vx = 0; vy = -1;
      }
      else if (angle == 270) {
        vx = -1; vy = 0;
      }
      else {
        auto radians = degrees2radians<float>(angle);
        vx = sinf(radians);
        vy = cosf(radians);
      }
    }
};

void BitmapBuffer::drawBitmapPatternPie(coord_t x, coord_t y, const Mask * mask, LcdColor color, float startAngle, float endAngle)
{
  AngularSector sector(startAngle, endAngle);

  auto rgb565 = COLOR_TO_RGB565(color);

  coord_t width = mask->width();
  coord_t height = mask->height();
  const uint8_t * q = mask->getData();

  int w2 = width / 2;
  int h2 = height / 2;

  for (int y1 = h2 - 1; y1 >= 0; y1--) {
    for (int x1 = w2 - 1; x1 >= 0; x1--) {
      if (sector.contains(x1, y1)) {
        drawAlphaPixel(x + w2 + x1, y + h2 - y1, q[(h2 - y1) * width + w2 + x1] >> 4, rgb565);
      }
      if (y1 > 0 && sector.contains(x1, -y1)) {
        drawAlphaPixel(x + w2 + x1, y + h2 + y1, q[(h2 + y1) * width + w2 + x1] >> 4, rgb565);
      }
      if (x1 > 0 && y1 > 0 && sector.contains(-x1, -y1)) {
        drawAlphaPixel(x + w2 - x1, y + h2 + y1, q[(h2 + y1) * width + w2 - x1] >> 4, rgb565);
      }
      if (x1 > 0 && sector.contains(-x1, y1)) {
        drawAlphaPixel(x + w2 - x1, y + h2 - y1, q[(h2 - y1) * width + w2 - x1] >> 4, rgb565);
      }
    }
  }
}

void BitmapBuffer::drawAnnulusSector(coord_t x, coord_t y, coord_t internalRadius, coord_t externalRadius, LcdColor color, float startAngle, float endAngle, bool antialias)
{
  AngularSector sector(startAngle, endAngle);

  auto rgb565 = COLOR_TO_RGB565(color);
  APPLY_OFFSET();

  // Anti-aliased edges: the circles are at internalRadius - 0.5 and externalRadius + 0.5, so
  // that the sector keeps the same size as the aliased version (pixels centers within
  // [internalRadius, externalRadius]), with a 1 pixel ramp on each side
  int maxRadius = externalRadius + 1;
  int minRadius = std::max(0, internalRadius - 1);
  coord_t minDist = minRadius * minRadius;
  coord_t maxDist = maxRadius * maxRadius;

  // The color alpha is ignored (callers may pass a Color565 without alpha), only the coverage is
  auto drawCoveredPixel = [&](coord_t px, coord_t py, float radialCoverage, int dx, int dy) {
    // without anti-aliasing: the pixels whose center is inside the annulus and the sector
    float coverage = antialias ? radialCoverage * sector.coverage(dx, dy) : (sector.contains(dx, dy) ? radialCoverage : 0.0f);
    auto alpha = uint8_t(coverage * ALPHA_MAX + 0.5f);
    if (alpha && applyPixelClippingRect(px, py)) {
      drawAlphaPixelAbs(px, py, alpha, rgb565);
    }
  };

  for (int y1 = 0; y1 <= maxRadius; y1++) {
    for (int x1 = 0; x1 <= maxRadius; x1++) {
      auto dist = x1 * x1 + y1 * y1;
      if (dist < minDist || dist > maxDist)
        continue;

      float d = sqrtf(dist);
      float radialCoverage;
      if (antialias) {
        radialCoverage = std::clamp(externalRadius + 1 - d, 0.0f, 1.0f);
        if (internalRadius > 0) {
          radialCoverage = std::min(radialCoverage, std::clamp(d - internalRadius + 1, 0.0f, 1.0f));
        }
      }
      else {
        radialCoverage = (d >= internalRadius && d <= externalRadius) ? 1.0f : 0.0f;
      }
      if (radialCoverage <= 0)
        continue;

      drawCoveredPixel(x + x1, y - y1, radialCoverage, x1, y1);
      if (y1 > 0)
        drawCoveredPixel(x + x1, y + y1, radialCoverage, x1, -y1);
      if (x1 > 0 && y1 > 0)
        drawCoveredPixel(x - x1, y + y1, radialCoverage, -x1, -y1);
      if (x1 > 0)
        drawCoveredPixel(x - x1, y - y1, radialCoverage, -x1, y1);
    }
  }
}

void BitmapBuffer::drawMask(coord_t x, coord_t y, const Mask * mask, Color565 color, coord_t srcx, coord_t srcy, coord_t srcw, coord_t srch)
{
  if (!mask)
    return;

  APPLY_OFFSET();

  coord_t maskWidth = mask->width();
  coord_t maskHeight = mask->height();

  if (!srcw) {
    srcw = maskWidth;
  }

  if (!srch) {
    srch = maskHeight;
  }

  if (srcx + srcw > maskWidth) {
    srcw = maskWidth - srcx;
  }

  if (srcy + srch > maskHeight) {
    srch = maskHeight - srcy;
  }

  if (x < xmin) {
    srcw += x - xmin;
    srcx -= x - xmin;
    x = xmin;
  }
  if (y < ymin) {
    srch += y - ymin;
    srcy -= y - ymin;
    y = ymin;
  }
  if (x + srcw > xmax) {
    srcw = xmax - x;
  }
  if (y + srch > ymax) {
    srch = ymax - y;
  }

  if (srcw <= 0 || srch <= 0) {
    return;
  }

  DMACopyAlphaMask(data, DEST_FORMAT_ARGUMENT(_format == BMP_ARGB4444) _width, _height, x, y, mask->getData(), maskWidth, maskHeight, srcx, srcy, srcw, srch, color);
}

void BitmapBuffer::drawMask(coord_t x, coord_t y, const Mask * mask, const Bitmap * srcBitmap, coord_t offsetX, coord_t offsetY, coord_t width, coord_t height)
{
  if (!mask || !srcBitmap)
    return;

  APPLY_OFFSET();

  coord_t maskWidth = mask->width();
  coord_t maskHeight = mask->height();

  if (!width || width > maskWidth) {
    width = maskWidth;
  }

  if (!height || height > maskHeight) {
    height = maskHeight;
  }

  if (x + width > xmax) {
    width = xmax - x;
  }

  if (x < xmin) {
    width += x - xmin;
    offsetX -= x - xmin;
    x = xmin;
  }

  if (y >= ymax || x >= xmax || width <= 0 || x + width < xmin || y + height < ymin)
    return;

  for (coord_t yCur = 0; yCur < height; yCur++) {
    if (y + yCur < ymin || y + yCur >= ymax)
      continue;
    auto * p = getPixelPtrAbs(x, y + yCur);
    const auto * q = mask->getPixelPtrAbs(offsetX, offsetY + yCur);
    for (coord_t xCur = 0; xCur < width; xCur++) {
      drawAlphaPixel(p, (*q) >> 4, *srcBitmap->getPixelPtrAbs(xCur, yCur));
      p = getNextPixel(p);
      q = mask->getNextPixel(q);
    }
  }
}

void BitmapBuffer::drawChar(coord_t x, coord_t y, const FontGlyph & glyph, LcdColor color)
{
  drawMask(x, y, glyph.data, color, glyph.offset, 0, glyph.width);
}

#define INCREMENT_POS(delta)    do { if (flags & VERTICAL) y -= delta; else x += delta; } while(0)

coord_t BitmapBuffer::drawSizedText(coord_t x, coord_t y, const char * s, uint8_t len, LcdColor color, LcdFlags flags)
{
  MOVE_OFFSET();

  auto font = getFont(flags);
  int height = font->getHeight();

  if (y + height <= ymin || y >= ymax) {
    RESTORE_OFFSET();
    return x;
  }

  if (flags & (RIGHT | CENTERED)) {
    int width = font->getTextWidth(s, len);
    if (flags & RIGHT) {
      INCREMENT_POS(-width);
    }
    else if (flags & CENTERED) {
      INCREMENT_POS(-width / 2);
    }
  }

  coord_t & pos = (flags & VERTICAL) ? y : x;
  const coord_t orig_pos = pos;

  auto curr = s;
  while (len == 0 || curr - s < len) {
    auto c = getNextUnicodeChar(curr);

    if (!c) {
      break;
    }

    if (c == ' ') {
      INCREMENT_POS(font->getSpaceWidth());
      continue;
    }

    if (c == '\r') {
      continue;
    }

    if (c == '\n') {
      pos = orig_pos;
      if (flags & VERTICAL)
        x += height;
      else
        y += height;
      continue;
    }

    auto glyph = font->getGlyph(c);
    // TRACE("c = '%lc' 0x%X offset=%d width=%d", c, c, glyph.offset, glyph.width);
    if (glyph.width) {
      drawChar(x, y, glyph, color);
      INCREMENT_POS(glyph.width + font->getSpacing());
    }
    else {
      TRACE("Missing glyph '%lc' hex=0x%X", c, c);
      INCREMENT_POS(font->getSpacing());
    }
  }

  RESTORE_OFFSET();

  return ((flags & RIGHT) ? orig_pos : pos) - offsetX;
}


coord_t BitmapBuffer::drawSizedText(coord_t x, coord_t y, const wchar_t * s, uint8_t len, LcdColor color, LcdFlags flags)
{
  MOVE_OFFSET();

  auto font = getFont(flags);
  int height = font->getHeight();

  if (y + height <= ymin || y >= ymax) {
    RESTORE_OFFSET();
    return x;
  }

  if (flags & (RIGHT | CENTERED)) {
    int width = font->getTextWidth(s, len);
    if (flags & RIGHT) {
      INCREMENT_POS(-width);
    }
    else if (flags & CENTERED) {
      INCREMENT_POS(-width / 2);
    }
  }

  coord_t & pos = (flags & VERTICAL) ? y : x;
  const coord_t orig_pos = pos;

  auto curr = s;
  while (len == 0 || curr - s < len) {
    auto c = *curr++;

    if (!c) {
      break;
    }

    if (c == ' ') {
      INCREMENT_POS(font->getSpaceWidth());
      continue;
    }

    if (c == '\n') {
      pos = orig_pos;
      if (flags & VERTICAL)
        x += height;
      else
        y += height;
      continue;
    }

    auto glyph = font->getGlyph(c);
    // TRACE("c = '%lc' 0x%X offset=%d width=%d", c, c, glyph.offset, glyph.width);
    if (glyph.width) {
      drawChar(x, y, glyph, color);
      INCREMENT_POS(glyph.width + font->getSpacing());
    }
    else {
      TRACE("Missing glyph '%lc' hex=0x%X", c, c);
      INCREMENT_POS(font->getSpacing());
    }
  }

  RESTORE_OFFSET();

  return ((flags & RIGHT) ? orig_pos : pos) - offsetX;
}

char * numberToString(int32_t val, uint8_t len, const char * prefix, const char * suffix, LcdFlags flags)
{
  static char str[48+1]; // max=16 for the prefix, 16 chars for the number, 16 chars for the suffix
  char * s = str + 32;
  *s = '\0';
  int idx = 0;
  int prec = FLAGS_TO_DECIMALS(flags);
  bool neg = false;
  if (val < 0) {
    val = -val;
    neg = true;
  }
  do {
    *--s = '0' + (val % 10);
    ++idx;
    val /= 10;
    if (prec != 0 && idx == prec) {
      prec = 0;
      *--s = '.';
      if (val == 0)
        *--s = '0';
    }
  } while (val != 0 || prec > 0);
  if (neg) *--s = '-';

  // TODO needs check on all string lengths ...
  if (prefix) {
    int len = strlen(prefix);
    if (len <= 16) {
      s -= len;
      memcpy(s, prefix, len);
    }
  }
  if (suffix) {
    strncpy(&str[32], suffix, 16);
  }
  return s;
}

coord_t BitmapBuffer::drawNumber(coord_t x, coord_t y, int32_t val, LcdColor color, LcdFlags flags, uint8_t len, const char * prefix, const char * suffix)
{
  auto s = numberToString(val, len, prefix, suffix, flags);
  return drawText(x, y, s, color, flags);
}

//void BitmapBuffer::drawBitmapPie(int x0, int y0, const uint16_t * img, int startAngle, int endAngle)
//{
//  const uint16_t * q = img;
//  coord_t width = *q++;
//  coord_t height = *q++;
//
//  int slopes[4];
//  if (!evalSlopes(slopes, startAngle, endAngle))
//    return;
//
//  int w2 = width/2;
//  int h2 = height/2;
//
//  for (int y=h2-1; y>=0; y--) {
//    for (int x=w2-1; x>=0; x--) {
//      int slope = (x==0 ? 99000 : y*100/x);
//      if (slope >= slopes[0] && slope < slopes[1]) {
//        *getPixelPtr(x0+w2+x, y0+h2-y) = q[(h2-y)*width + w2+x];
//      }
//      if (-slope >= slopes[0] && -slope < slopes[1]) {
//        *getPixelPtr(x0+w2+x, y0+h2+y) = q[(h2+y)*width + w2+x];
//      }
//      if (slope >= slopes[2] && slope < slopes[3]) {
//        *getPixelPtr(x0+w2-x, y0+h2-y) = q[(h2-y)*width + w2-x];
//      }
//      if (-slope >= slopes[2] && -slope < slopes[3]) {
//        *getPixelPtr(x0+w2-x, y0+h2+y)  = q[(h2+y)*width + w2-x];
//      }
//    }
//  }
//}
//

Bitmap * Bitmap::load(const char * path, int maxSize)
{
  auto ext = getFileExtension(path);
  if (ext) {
    if (!strcmp(ext, ".bmp")) {
#if !defined(SIMULATION)
      auto start = ticksNow();
#endif
      auto result = load_bmp(path, maxSize);
#if !defined(SIMULATION)
      TRACE("load_bmp(%s) took %ldus", path, (ticksNow() - start) / SYSTEM_TICKS_1US);
#endif
      return result;
    }
#if defined(LIBOPENUI_EXTERNAL_LOAD_JPEG)
    else if (!strcmp(ext, ".jpg")) {
#if !defined(SIMULATION)
      auto start = ticksNow();
#endif
      auto result = load_jpeg(path, maxSize);
#if !defined(SIMULATION)
      TRACE("load_jpeg(%s) took %ldus", path, (ticksNow() - start) / SYSTEM_TICKS_1US);
#endif
      return result;
    }
#endif
  }

#if !defined(SIMULATION)
  auto start = ticksNow();
#endif

  auto result = load_stb(path, maxSize);

#if !defined(SIMULATION)
  TRACE("load_stb(%s) took %ldus", path, (ticksNow() - start) / SYSTEM_TICKS_1US);
#endif

  return result;
}

Mask * Mask::load(const char * path, int maxSize)
{
  auto bitmap = Bitmap::load(path, maxSize);
  if (bitmap) {
    Mask * result = Mask::allocate(bitmap->width(), bitmap->height());
    if (result) {
      auto * q = result->getData();
      bool alpha = bitmap->getFormat() == BMP_ARGB4444;
      for (const auto * p = bitmap->getData(); p < bitmap->getDataEnd(); p++) {
        if (alpha) {
          // 4 bits alpha expanded to 8 bits
          *q++ = 255 - ((*p) >> 12) * 0x11;
        }
        else {
          // grayscale: green has the most bits (6) in RGB565, expanded to 8 bits
          uint8_t g = ((*p) >> 5) & 0x3F;
          *q++ = 255 - ((g << 2) | (g >> 4));
        }
      }
    }
    delete bitmap;
    return result;
  }
  return nullptr;
}

Mask * Mask::decodeRle(const uint8_t * data)
{
  auto width = *((uint16_t *)data);
  auto height = *((uint16_t *)(data + 2));

  auto result = Mask::allocate(width, height);
  if (!result) {
    return nullptr;
  }

  uint8_t prevByte = 0;
  bool prevByteValid = false;

  auto d = result->getData();
  auto destDataEnd = result->getDataEnd();

  data += 4;
  
  while (d < destDataEnd) {
    uint8_t byte = *data++;
    *d++ = byte;

    if (prevByteValid && byte == prevByte) {
      uint8_t count = *data++;

      if (d + count > destDataEnd) {
        TRACE("RLE decode error: destination overflow!");
        delete result;
        return nullptr;
      }

      memset(d, byte, count);
      d += count;
      prevByteValid = false;
    }
    else {
      prevByte = byte;
      prevByteValid = true;
    }
  }

  return result;
}

BitmapBuffer * BitmapBuffer::loadMaskOnBackground(const char * filename, Color565 foreground, Color565 background, int maxSize)
{
  BitmapBuffer * result = nullptr;
  const auto * mask = Mask::load(filename, maxSize);
  if (mask) {
    result = BitmapBuffer::allocate(BMP_RGB565, mask->width(), mask->height());
    if (result) {
      result->clear(background);
      result->drawMask(0, 0, mask, foreground);
    }
    delete mask;
  }
  return result;
}

Bitmap * Bitmap::load_bmp(const char * filename, int maxSize)
{
  uint8_t palette[16];
  
  FileReader fileReader(filename);
  auto dataSize = fileReader.size();
  if (maxSize >= 0 && (int)dataSize > maxSize) {
    TRACE_ERROR("Bitmap::load(%s) failed: malloc refused", filename);
    return nullptr;
  }

  auto data = fileReader.read();
  if (!data) {
    TRACE_ERROR("Bitmap::load(%s) failed: read error", filename);
    return nullptr;
  }

  auto buf = data;
  if (dataSize < 18 || buf[0] != 'B' || buf[1] != 'M') {
    TRACE_ERROR("Bitmap::load(%s) failed: invalid file format", filename);
    return nullptr;
  }

  uint32_t fsize = UINT32LE(buf + 2);
  uint32_t hsize = UINT32LE(buf + 10); /* header size */
  uint32_t ihsize = UINT32LE(buf + 14); /* extra header size */

  /* invalid extra header size */
  if (ihsize + 14 > hsize) {
    TRACE_ERROR("Bitmap::load(%s) failed: invalid header size", filename);
    return nullptr;
  }

  /* sometimes file size is set to some headers size, set a real size in that case */
  if (fsize == 14 || fsize == ihsize + 14) {
    fsize = dataSize - 2;
  }

  /* declared file size less than header size */
  if (fsize <= hsize) {
    TRACE_ERROR("Bitmap::load(%s) failed: invalid file size", filename);
    return nullptr;
  }

  buf += 14;
  uint32_t w, h;

  switch (ihsize) {
    case 40: // windib
    case 56: // windib v3
    case 64: // OS/2 v2
    case 108: // windib v4
    case 124: // windib v5
      w = UINT32LE(buf + 4);
      h = UINT32LE(buf + 8);
      buf += 12;
      break;
    case 12: // OS/2 v1
      w = UINT16LE(buf + 4);
      h = UINT16LE(buf + 6);
      buf += 8;
      break;
    default:
      TRACE_ERROR("Bitmap::load(%s) failed: unsupported bitmap format (ihsize=%u)", filename, ihsize);
      return nullptr;
  }

  if (UINT16LE(buf) != 1) { /* planes */
    TRACE_ERROR("Bitmap::load(%s) failed: invalid planes", filename);
    return nullptr;
  }

  uint16_t depth = UINT16LE(buf + 2);

  if (depth == 4) {
    buf = data + hsize - 64;
    for (uint8_t i = 0; i < 16; i++) {
      palette[i] = buf[4 * i];
    }
  }

  buf = data + hsize;

  if (w == 0 || h == 0 || w > UINT16_MAX || h > UINT16_MAX) {
    TRACE_ERROR("Bitmap::load(%s) failed: invalid dimensions %ux%u", filename, w, h);
    return nullptr;
  }

  if (maxSize >= 0 && int(w * h * 2) > maxSize) {
    TRACE_ERROR("Bitmap::load(%s) failed: malloc refused", filename);
    return nullptr;
  }

  auto bmp = Bitmap::allocate(BMP_RGB565, w, h);
  if (!bmp) {
    TRACE_ERROR("Bitmap::load(%s) failed: malloc error", filename);
    return nullptr;
  }

  uint32_t rowSize;
  bool hasAlpha = false;

  switch (depth) {
    case 16:
      for (int i = h - 1; i >= 0; i--) {
        pixel_t * dest = bmp->getPixelPtrAbs(0, i);
        for (unsigned int j = 0; j < w; j++) {
          *dest = UINT16LE(buf);
          buf += 2;
          dest = bmp->getNextPixel(dest);
        }
        if (w & 1) {
          buf += 2;
        }
      }
      break;

    case 32:
      for (int i = h - 1; i >= 0; i--) {
        pixel_t * dest = bmp->getPixelPtrAbs(0, i);
        for (unsigned int j = 0; j < w; j++) {
          uint32_t pixel = UINT32LE(buf);
          buf += 4;
          // result = f_read(imgFile, (uint8_t *)&pixel, 4, &read);
          // if (result != FR_OK || read != 4) {
          //   f_close(imgFile);
          //   free(imgFile);
          //   delete bmp;
          //   return nullptr;
          // }
          if (hasAlpha) {
            *dest = ARGB4444((pixel >> 24) & 0xFF, (pixel >> 16) & 0xFF, (pixel >> 8) & 0xFF, (pixel >> 0) & 0xFF);
          }
          else {
            if ((pixel & 0xFF) == 0xFF) {
              *dest = RGB565(pixel >> 24, (pixel >> 16) & 0xFF, (pixel >> 8) & 0xFF);
            }
            else {
              hasAlpha = true;
              bmp->setFormat(BMP_ARGB4444);
              for (pixel_t * p = bmp->getPixelPtrAbs(j, i); p != dest; p = bmp->getNextPixel(p)) {
                pixel_t tmp = *p;
                *p = ((tmp >> 1) & 0x0f) + (((tmp >> 7) & 0x0f) << 4) + (((tmp >> 12) & 0x0f) << 8);
              }
              *dest = ARGB4444(pixel & 0xFF, (pixel >> 24) & 0xFF, (pixel >> 16) & 0xFF, (pixel >> 8) & 0xFF);
            }
          }
          dest = bmp->getNextPixel(dest);
        }
      }
      break;

    case 1:
      break;

    case 4:
      rowSize = ((4*w+31)/32)*4;
      for (int32_t i = h - 1; i >= 0; i--) {
        // result = f_read(imgFile, buf, rowSize, &read);
        // if (result != FR_OK || read != rowSize) {
        //   f_close(imgFile);
        //   free(imgFile);
        //   delete bmp;
        //   return nullptr;
        // }
        pixel_t * dest = bmp->getPixelPtrAbs(0, i);
        for (uint32_t j = 0; j < w; j++) {
          uint8_t index = (buf[j/2] >> ((j & 1) ? 0 : 4)) & 0x0F;
          uint8_t val = palette[index];
          *dest = RGB565(val, val, val);
          dest = bmp->getNextPixel(dest);
        }
        buf += rowSize;
      }
      break;

    default:
      delete bmp;
      TRACE_ERROR("Bitmap::load(%s) failed: unsupported bitmap format (depth=%d)", filename, depth);
      return nullptr;
  }

  return bmp;
}

#define STBI_MALLOC(sz)                     stb_malloc(sz)
#define STBI_REALLOC_SIZED(p,oldsz,newsz)   stb_realloc(p,oldsz,newsz)
#define STBI_FREE(p)                        stb_free(p)

#if !defined(TRACE_STB_MALLOC)
#define TRACE_STB_MALLOC(...)
#endif

void * stb_malloc(unsigned int size)
{
#if defined(STB_MALLOC_MAXSIZE)
  if (size > STB_MALLOC_MAXSIZE) {
    TRACE("malloc size %d refused", size);
    return nullptr;
  }
#endif
  void * res = malloc(size);
  TRACE_STB_MALLOC("malloc %d = %p", size, res);
  return res;
}

void stb_free(void *ptr)
{
  TRACE_STB_MALLOC("free %p", ptr);
  free(ptr);
}

void * stb_realloc(void *ptr, unsigned int oldsz, unsigned int newsz)
{
#if defined(STB_MALLOC_MAXSIZE)
  if (newsz > STB_MALLOC_MAXSIZE) {
    TRACE("realloc size %d refused", newsz);
    return nullptr;
  }
#endif
  void * res = realloc(ptr, newsz);
  TRACE_STB_MALLOC("realloc %p, %d -> %d = %p", ptr, oldsz, newsz, res);
  return res;
}

#if !defined(_MSC_VER)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#endif

#undef __I

#define STBI_ONLY_PNG
#if !defined(LIBOPENUI_EXTERNAL_LOAD_JPEG)
#define STBI_ONLY_JPEG
#endif
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STB_IMAGE_IMPLEMENTATION

#include "thirdparty/stb/stb_image.h"

#if !defined(_MSC_VER)
#pragma GCC diagnostic pop
#endif

// Files smaller than this are read in one shot in RAM then decoded from memory (fast).
// Bigger files are decoded while streaming them from the file, so that the compressed
// data doesn't need to be held in RAM along with the decoded image.
#if !defined(STB_STREAM_MIN_FILE_SIZE)
#define STB_STREAM_MIN_FILE_SIZE  (128 * 1024)
#endif

// fill 'data' with 'size' bytes.  return number of bytes actually read
static int stb_read(void * user, char * data, int size)
{
  auto fp = (FIL *)user;
  UINT br = 0;
  if (f_read(fp, data, size, &br) == FR_OK) {
    return (int)br;
  }
  return 0;
}

// skip the next 'n' bytes, or 'unget' the last -n bytes if negative
static void stb_skip(void * user, int n)
{
  auto fp = (FIL *)user;
  f_lseek(fp, f_tell(fp) + n);
}

// returns nonzero if we are at end of file/data
static int stb_eof(void * user)
{
  return f_eof((FIL *)user);
}

static const stbi_io_callbacks stbCallbacks = {
  stb_read,
  stb_skip,
  stb_eof
};

// Converts rows of 8-bit RGB (pixelBytes = 3) or RGBA (pixelBytes = 4) pixels to the bitmap
// format: ARGB4444 if alpha, else RGB565. 'src' points to the first of the 'rows' rows to convert,
// they are the rows firstRow... of the image.
static void stbConvertRows(Bitmap * bmp, const uint8_t * src, int pixelBytes, int srcStride, bool alpha, int w, int firstRow, int rows)
{
#if LCD_ORIENTATION == 270
  // The destination is transposed: pixel (col, row) is stored at index col * height + row.
  // The source is read by rows, the destination written by columns: a plain loop would
  // write each pixel in a different cache line. We process tiles of TILE x TILE pixels so
  // that both the source lines and the destination lines are fully used while they are in the cache.
  constexpr int TILE = 8;
  const int stride = bmp->height();
  pixel_t * base = bmp->getPixelPtrAbs(0, 0) + firstRow;
  for (int row0 = 0; row0 < rows; row0 += TILE) {
    const int rowEnd = std::min(row0 + TILE, rows);
    for (int col0 = 0; col0 < w; col0 += TILE) {
      const int colEnd = std::min(col0 + TILE, w);
      for (int col = col0; col < colEnd; ++col) {
        pixel_t * dest = base + col * stride + row0;
        const uint8_t * p = src + row0 * srcStride + col * pixelBytes;
        if (alpha) {
          for (int row = row0; row < rowEnd; ++row) {
            *dest++ = ARGB4444(p[3], p[0], p[1], p[2]);
            p += srcStride;
          }
        }
        else {
          for (int row = row0; row < rowEnd; ++row) {
            *dest++ = RGB565(p[0], p[1], p[2]);
            p += srcStride;
          }
        }
      }
    }
  }
#else
  for (int row = 0; row < rows; ++row) {
    pixel_t * dest = bmp->getPixelPtrAbs(0, firstRow + row);
    const uint8_t * p = src + row * srcStride;
    for (int col = 0; col < w; ++col) {
      *dest = alpha ? ARGB4444(p[3], p[0], p[1], p[2]) : RGB565(p[0], p[1], p[2]);
      dest = bmp->getNextPixel(dest);
      p += pixelBytes;
    }
  }
#endif
}

// State of a decoding straight to a bitmap (stbi_sink)
struct StbSink
{
  int maxSize;
  Bitmap * bmp;
  int comp;
  int w;
};

static int stbSinkBegin(void * user, int w, int h, int comp)
{
  auto sink = (StbSink *)user;

  if (w <= 0 || h <= 0 || w > UINT16_MAX || h > UINT16_MAX) {
    TRACE_ERROR("Bitmap::load failed: invalid dimensions %dx%d", w, h);
    return 0;
  }

  if (sink->maxSize >= 0 && w * h * 2 > sink->maxSize) {
    TRACE_ERROR("Bitmap::load malloc not allowed");
    return 0;
  }

  sink->bmp = Bitmap::allocate(comp == 4 ? BMP_ARGB4444 : BMP_RGB565, w, h);
  sink->comp = comp;
  sink->w = w;
  return sink->bmp != nullptr;
}

static void stbSinkRows(void * user, int y, int count, const stbi_uc * data, int stride)
{
  auto sink = (StbSink *)user;
  stbConvertRows(sink->bmp, data, sink->comp, stride, sink->comp == 4, sink->w, y, count);
}

Bitmap * Bitmap::load_stb(const char * filename, int maxSize)
{
  int w, h, n;
  size_t dataSize;
  unsigned char * img = nullptr;

  {
    FILINFO fno;
    if (f_stat(filename, &fno) != FR_OK || fno.fsize == 0) {
      TRACE_ERROR("Bitmap::load(%s) failed: empty or missing file", filename);
      return nullptr;
    }
    dataSize = fno.fsize;

    if (maxSize >= 0 && (int)dataSize > maxSize) {
      TRACE_ERROR("Bitmap::load(%s) failed: malloc refused", filename);
      return nullptr;
    }
  }

  // The image is decoded straight to the bitmap by strips of rows (no intermediate RGBA image).
  // It is not possible for all the PNG (palette, 16 bits, interlaced ...), in this case we
  // fall back to the regular decoding below.
  StbSink sinkState = { maxSize, nullptr, 0, 0 };
  const stbi_sink sink = { &sinkState, stbSinkBegin, stbSinkRows };

  if (dataSize < STB_STREAM_MIN_FILE_SIZE) {
    FileReader fileReader(filename);
    auto data = fileReader.read();
    if (!data) {
      TRACE_ERROR("Bitmap::load(%s) failed: read error", filename);
      return nullptr;
    }

    if (stbi_sink_from_memory(data, dataSize, &sink, &w, &h, &n)) {
      return sinkState.bmp;
    }
    delete sinkState.bmp;
    sinkState.bmp = nullptr;

    img = stbi_load_from_memory(data, dataSize, &w, &h, &n, 4);
    if (!img) {
      TRACE_ERROR("Bitmap::load(%s) failed: %s", filename, stbi_failure_reason());
      return nullptr;
    }
  }
  else {
    // FIL is big, don't put it on the stack
    auto imgFile = (FIL *)malloc(sizeof(FIL));
    if (!imgFile) {
      TRACE_ERROR("Bitmap::load(%s) failed: malloc error", filename);
      return nullptr;
    }

    if (f_open(imgFile, filename, FA_OPEN_EXISTING | FA_READ) != FR_OK) {
      TRACE_ERROR("Bitmap::load(%s) failed: read error", filename);
      free(imgFile);
      return nullptr;
    }

    if (stbi_sink_from_callbacks(&stbCallbacks, imgFile, &sink, &w, &h, &n)) {
      f_close(imgFile);
      free(imgFile);
      return sinkState.bmp;
    }
    delete sinkState.bmp;
    sinkState.bmp = nullptr;
    f_lseek(imgFile, 0);

    if (!stbi_info_from_callbacks(&stbCallbacks, imgFile, &w, &h, &n)) {
      TRACE_ERROR("Bitmap::load(%s) failed: %s", filename, stbi_failure_reason());
    }
    else if (w <= 0 || h <= 0 || w > UINT16_MAX || h > UINT16_MAX) {
      TRACE_ERROR("Bitmap::load(%s) failed: invalid dimensions %dx%d", filename, w, h);
    }
    else if (maxSize >= 0 && w * h * 2 > maxSize) {
      TRACE_ERROR("Bitmap::load(%s) malloc not allowed", filename);
    }
    else {
      // stbi_info_from_callbacks() consumed the header, restart from the beginning
      f_lseek(imgFile, 0);
      img = stbi_load_from_callbacks(&stbCallbacks, imgFile, &w, &h, &n, 4);
      if (!img) {
        TRACE_ERROR("Bitmap::load(%s) failed: %s", filename, stbi_failure_reason());
      }
    }
    f_close(imgFile);
    free(imgFile);

    if (!img) {
      return nullptr;
    }
  }

  if (maxSize >= 0 && w * h * 2 > maxSize) {
    TRACE_ERROR("Bitmap::load(%s) malloc not allowed", filename);
    stbi_image_free(img);
    return nullptr;
  }

  if (w <= 0 || h <= 0 || w > UINT16_MAX || h > UINT16_MAX) {
    TRACE_ERROR("Bitmap::load(%s) failed: invalid dimensions %dx%d", filename, w, h);
    stbi_image_free(img);
    return nullptr;
  }

  // convert to RGB565 or ARGB4444 format
  auto bmp = Bitmap::allocate(n == 4 ? BMP_ARGB4444 : BMP_RGB565, w, h);
  if (!bmp) {
    TRACE_ERROR("Bitmap::load(%s) malloc failed", filename);
    stbi_image_free(img);
    return nullptr;
  }

  stbConvertRows(bmp, img, 4, w * 4, n == 4, w, 0, h);

  stbi_image_free(img);
  return bmp;
}

#if !defined(SIMULATION)
#pragma GCC pop_options
#endif
