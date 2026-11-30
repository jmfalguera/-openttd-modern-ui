/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ui_theme.h Indexed palette roles for the modern interface. */

#ifndef UI_THEME_H
#define UI_THEME_H

#include "gfx_func.h"

struct Window;

namespace UITheme {

inline constexpr PixelColour Background{2};      ///< #202020
inline constexpr PixelColour Panel{3};           ///< #303030
inline constexpr PixelColour Control{16};        ///< #343C48
inline constexpr PixelColour Selection{17};      ///< #444C5C
inline constexpr PixelColour Border{18};         ///< #586070
inline constexpr PixelColour Foreground{14};     ///< #E8E8E8
inline constexpr PixelColour Muted{23};          ///< #CCD0DC
inline constexpr PixelColour Positive{103};      ///< #B8DCC8
inline constexpr PixelColour Error{48};          ///< #EC9CA4
inline constexpr PixelColour Alert{196};         ///< #FCC464
inline constexpr PixelColour IconBackground{21}; ///< #9CA0AC
inline constexpr PixelColour IconDisabled{20};   ///< #848C98

/** Medium-contrast separators and selected rows without changing hit boxes. */
inline void DrawListRow(const Rect &row, bool selected = false)
{
	if (selected) GfxFillRect(row, Selection);
	GfxFillRect(row.WithY(row.bottom, row.bottom), Control);
}

/** Whether a window uses the indexed dark theme. */
bool AppliesTo(const Window &w);

/** Preserve the chosen foreground even when a localized string embeds a colour. */
inline constexpr ExtendedTextColour Text(PixelColour colour = Foreground)
{
	return {static_cast<TextColour>(colour.p), {ExtendedTextColourFlag::IsPaletteColour, ExtendedTextColourFlag::NoShade, ExtendedTextColourFlag::Forced}};
}

inline void DrawSurface(const Rect &r, PixelColour fill, PixelColour border = Border)
{
	GfxFillRect(r, border);
	GfxFillRect(r.Shrink(1), fill);
}

} // namespace UITheme

#endif /* UI_THEME_H */
