//===- lib/freetype/draw_ftoption.h ---------------------------------------===//
//*   __ _              _   _              *
//*  / _| |_ ___  _ __ | |_(_) ___  _ __   *
//* | |_| __/ _ \| '_ \| __| |/ _ \| '_ \  *
//* |  _| || (_) | |_) | |_| | (_) | | | | *
//* |_|  \__\___/| .__/ \__|_|\___/|_| |_| *
//*              |_|                       *
//===----------------------------------------------------------------------===//
// SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
// Permission is hereby granted, free of charge, to any person obtaining
// a copy of this software and associated documentation files (the
// “Software”), to deal in the Software without restriction, including
// without limitation the rights to use, copy, modify, merge, publish,
// distribute, sublicense, and/or sell copies of the Software, and to
// permit persons to whom the Software is furnished to do so, subject to
// the following conditions:
//
// The above copyright notice and this permission notice shall be
// included in all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND,
// EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
// MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
// NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
// LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
// OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
// WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
//===----------------------------------------------------------------------===//
// The FreeType build options used by the draw library. It is named by FT_CONFIG_OPTIONS_H. It starts from FreeType's
// own options and then turns off the features that draw does not use: they would otherwise add code to the program
// or memory to FreeType's objects. None of them changes the pixels of a rendered glyph.
#ifndef DRAW_FTOPTION_H
#define DRAW_FTOPTION_H

#include <freetype/config/ftoption.h>

// Fonts are opened from memory, so FreeType never reads a file or the environment.
#define FT_CONFIG_OPTION_DISABLE_STREAM_SUPPORT
#undef FT_CONFIG_OPTION_ENVIRONMENT_PROPERTIES

// Compressed font files and non-TrueType font formats.
#undef FT_CONFIG_OPTION_USE_LZW
#undef FT_CONFIG_OPTION_USE_ZLIB
#undef FT_CONFIG_OPTION_MAC_FONTS
#undef FT_CONFIG_OPTION_GUESSING_EMBEDDED_RFORK
#undef FT_CONFIG_OPTION_INCREMENTAL
#undef FT_CONFIG_OPTION_SVG

// Glyph names.
#undef FT_CONFIG_OPTION_POSTSCRIPT_NAMES
#undef FT_CONFIG_OPTION_ADOBE_GLYPH_LIST
#undef TT_CONFIG_OPTION_POSTSCRIPT_NAMES
#undef TT_CONFIG_OPTION_SFNT_NAMES

// Glyphs are always rendered from their outlines (with FT_LOAD_NO_BITMAP), never from embedded bitmaps or color
// layers.
#undef TT_CONFIG_OPTION_EMBEDDED_BITMAPS
#undef TT_CONFIG_OPTION_COLOR_LAYERS
#undef TT_SUPPORT_COLRV1
#undef TT_CONFIG_OPTION_BDF

// Variable fonts.
#undef TT_CONFIG_OPTION_GX_VAR_SUPPORT

// Character maps other than the two formats that map Unicode code points to glyphs.
#undef TT_CONFIG_CMAP_FORMAT_0
#undef TT_CONFIG_CMAP_FORMAT_2
#undef TT_CONFIG_CMAP_FORMAT_6
#undef TT_CONFIG_CMAP_FORMAT_8
#undef TT_CONFIG_CMAP_FORMAT_10
#undef TT_CONFIG_CMAP_FORMAT_13
#undef TT_CONFIG_CMAP_FORMAT_14

// Only four modules are used (see draw_ftmodule.h).
#undef FT_MAX_MODULES
#define FT_MAX_MODULES 8

// The rasterizers' work area is an array of this many bytes on the stack. The FreeType default is 16 KiB, which is
// far larger than an embedded stack. FreeType uses at least 2 KiB. A smaller area means that large glyphs are rendered
// in more passes, but the result is the same.
#undef FT_RENDER_POOL_SIZE
#define FT_RENDER_POOL_SIZE 2048L

#endif  // DRAW_FTOPTION_H
