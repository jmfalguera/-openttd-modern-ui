/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file modern_ui_gui.h Fixed surfaces for the modern in-game layout. */

#ifndef MODERN_UI_GUI_H
#define MODERN_UI_GUI_H

#include "core/geometry_type.hpp"
#include "strings_type.h"
#include "town_type.h"

enum class ModernUIArea : uint8_t {
	Home, Lines, Fleet, Construction, Towns, Industries, Finances, Alerts, Settings, End,
};

enum class ModernMapLayer : uint8_t { Roads, Rails, Vehicles, Labels };

bool IsModernMapLayerHidden(ModernMapLayer layer);
struct Window;
void ShowModernMapLayers(Window *toolbar, int widget);
void SelectModernMapLayer(Window *toolbar, int row);
bool UseModernUILayout();
void StartModernUILayout();
void ShowModernNavigation();
void HideModernNavigation();
void RelayoutModernNavigation(int width);
Rect GetModernMapRect(int width, int height);
StringID GetModernAreaName(ModernUIArea area);
void SelectModernArea(ModernUIArea area);
void ToggleModernContext();
bool IsModernContextOpen();
void ShowModernActionPanel(ModernUIArea area);
void SetModernInspectedTown(TownID town);

#endif /* MODERN_UI_GUI_H */
