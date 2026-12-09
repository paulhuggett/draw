//===- lib/freetype/draw_ftmodule.h ---------------------------------------===//
//*   __ _                       _       _       *
//*  / _| |_ _ __ ___   ___   __| |_   _| | ___  *
//* | |_| __| '_ ` _ \ / _ \ / _` | | | | |/ _ \ *
//* |  _| |_| | | | | | (_) | (_| | |_| | |  __/ *
//* |_|  \__|_| |_| |_|\___/ \__,_|\__,_|_|\___| *
//*                                              *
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
// The FreeType modules used by the draw library, in place of FreeType's own list of every module. It is named by
// FT_CONFIG_MODULES_H. Each module that is not listed here is left out of the program by the linker.
//
// draw only renders outline glyphs from TrueType fonts, so it needs:
// - sfnt: the SFNT container format which TrueType and OpenType fonts use.
// - truetype: the TrueType font driver, which includes the bytecode interpreter that hints glyphs using the font's
//   own instructions.
// - smooth: the anti-aliasing rasterizer.
// - raster: the monochrome rasterizer.
//
// FreeType's auto-hinter (autofit) is left out. Besides adding about 47 KiB of code, it needs about 15 KiB of stack
// to load a glyph: far more than an embedded program usually has.
//
// This file has no include guard: FreeType includes it several times with different definitions of FT_USE_MODULE.

FT_USE_MODULE( FT_Driver_ClassRec, tt_driver_class )
FT_USE_MODULE( FT_Module_Class, sfnt_module_class )
FT_USE_MODULE( FT_Renderer_Class, ft_smooth_renderer_class )
FT_USE_MODULE( FT_Renderer_Class, ft_raster1_renderer_class )
