/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ui_theme.h Palette roles for the Modern UI pilot. */

/** @file modern_ui_gui.cpp Navigation and work area for the modern layout. */

#include "stdafx.h"
#include "company_base.h"
#include "company_func.h"
#include "transport_line_gui.h"
#include "modern_ui_icons.h"
#include "modern_ui_gui.h"
#include "ui_theme.h"
#include "settings_type.h"
#include "strings_func.h"
#include "tilehighlight_func.h"
#include "window_func.h"
#include "window_gui.h"
#include "zoom_func.h"
#include "table/sprites.h"
#include "table/strings.h"

#include "safeguards.h"

namespace {

struct AreaInfo {
	StringID name;
	SpriteID icon;
};

constexpr std::array<AreaInfo, to_underlying(ModernUIArea::End)> areas{{
	{STR_MODERN_UI_HOME, SPR_IMG_SMALLMAP},
	{STR_MODERN_UI_LINES, SPR_IMG_BUILDRAIL},
	{STR_MODERN_UI_FLEET, SPR_IMG_TRAINLIST},
	{STR_MODERN_UI_CONSTRUCTION, SPR_IMG_LANDSCAPING},
	{STR_MODERN_UI_TOWNS, SPR_IMG_TOWN},
	{STR_MODERN_UI_INDUSTRIES, SPR_IMG_INDUSTRY},
	{STR_MODERN_UI_FINANCES, SPR_IMG_COMPANY_FINANCE},
	{STR_MODERN_UI_ALERTS, SPR_IMG_MESSAGES},
	{STR_MODERN_UI_SETTINGS, SPR_IMG_SETTINGS},
}};

bool modern_layout = false;
ModernUIArea selected_area = ModernUIArea::Home;

constexpr WidgetID navigation_widget = 0;

constexpr std::initializer_list<NWidgetPart> navigation_widgets = {
	NWidget(WWT_EMPTY, Colours::Invalid, navigation_widget), SetMinimalSize(1, 1), SetResize(1, 1),
};

WindowDesc navigation_desc(
	WindowPosition::Manual, {}, 0, 0, WindowClass::ModernNavigation, WindowClass::None,
	{WindowDefaultFlag::NoFocus, WindowDefaultFlag::NoClose}, navigation_widgets
);

class ModernNavigationWindow : public Window {
public:
	ModernNavigationWindow() : Window(navigation_desc)
	{
		this->InitNested(0);
		this->flags.Reset(WindowFlag::WhiteBorder);
	}

	void DrawWidget(const Rect &r, WidgetID) const override
	{
		GfxFillRect(r, UITheme::Background);
		const int row_height = this->RowHeight();
		const int icon_width = std::min<int>(r.Width(), ScaleGUITrad(24));
		for (size_t i = 0; i < areas.size(); ++i) {
			const Rect row = r.Translate(0, static_cast<int>(i) * row_height).WithHeight(row_height);
			if (row.bottom > r.bottom) break;
			const bool disabled = i == to_underlying(ModernUIArea::Lines) && !Company::IsValidID(_local_company);
			if (IsModernContextOpen() && i == to_underlying(selected_area)) {
				GfxFillRect(row, UITheme::Selection);
				GfxFillRect(row.WithWidth(ScaleGUITrad(2), false), UITheme::Positive);
			}
			const Rect icon = row.WithWidth(icon_width, false).Shrink(ScaleGUITrad(3), 2);
			if (!DrawModernUIIcon(icon, areas[i].icon, disabled ? UITheme::Muted : UITheme::Foreground)) {
				DrawSpriteIgnorePadding(areas[i].icon, PAL_NONE, icon, {AlignmentH::Centre, AlignmentV::Middle});
			}
			if (r.Width() > icon_width * 2) {
				const Rect text = row.Indent(icon_width, false).CentreToHeight(GetCharacterHeight(FontSize::Normal));
				DrawString(text, areas[i].name, UITheme::Text(disabled ? UITheme::IconDisabled : UITheme::Foreground), AlignmentH::ForceLeft);
			}
		}
	}

	void OnClick(Point pt, WidgetID, int) override
	{
		const auto area = this->AreaAt(pt);
		if (area == ModernUIArea::End || (area == ModernUIArea::Lines && !Company::IsValidID(_local_company))) return;
		SelectModernArea(area);
		if (area == ModernUIArea::Lines) ShowTransportLines();
	}

	bool OnTooltip(Point pt, WidgetID, TooltipCloseCondition close_cond) override
	{
		const auto area = this->AreaAt(pt);
		if (area == ModernUIArea::End) return false;
		GuiShowTooltips(this, GetEncodedString(GetModernAreaName(area)), close_cond);
		return true;
	}

private:
	int RowHeight() const
	{
		return std::max(1, std::min(ScaleGUITrad(26), static_cast<int>(this->height) / static_cast<int>(areas.size())));
	}

	ModernUIArea AreaAt(Point pt) const
	{
		const int index = pt.y / this->RowHeight();
		return index >= 0 && index < static_cast<int>(areas.size()) ? static_cast<ModernUIArea>(index) : ModernUIArea::End;
	}
};

void ResizeDock(Window &w, int x, int y, int width, int height)
{
	w.SetDirty();
	w.left = x;
	w.top = y;
	ResizeWindow(&w, width - w.width, height - w.height, false, false);
}

} // namespace

bool UseModernUILayout()
{
	return modern_layout && _game_mode == GameMode::Normal;
}

void StartModernUILayout()
{
	modern_layout = _game_mode == GameMode::Normal && _settings_client.gui.interface_layout == 1;
	selected_area = ModernUIArea::Home;
	SetModernInspectedTown(TownID::Invalid());
}

StringID GetModernAreaName(ModernUIArea area)
{
	return areas[to_underlying(area)].name;
}

void ShowModernNavigation()
{
	new ModernNavigationWindow();
	ShowModernActionPanel(selected_area);
}

void HideModernNavigation()
{
	CloseWindowByClass(WindowClass::ModernContext);
	CloseWindowByClass(WindowClass::ModernNavigation);
	modern_layout = false;
}

bool IsModernContextOpen()
{
	return FindWindowById(WindowClass::ModernContext, 0) != nullptr;
}

void RelayoutModernNavigation(int width)
{
	const int top = GetMainViewTop();
	const int dock_height = std::max(1, GetMainViewBottom() - top);
	const int wide = ScaleGUITrad(116);
	const int rail_width = width >= wide + ScaleGUITrad(360) ? wide : std::min(width / 3, ScaleGUITrad(28));
	if (auto *nav = FindWindowById(WindowClass::ModernNavigation, 0); nav != nullptr) {
		ResizeDock(*nav, 0, top, rail_width, dock_height);
	}
	if (auto *panel = FindWindowById(WindowClass::ModernContext, 0); panel != nullptr) {
		const int panel_width = std::min(width - rail_width, std::max<int>(panel->nested_root->smallest_x, ScaleGUITrad(184)));
		ResizeDock(*panel, width - panel_width, top, panel_width, dock_height);
	}
}

Rect GetModernMapRect(int width, int height)
{
	const auto *nav = FindWindowById(WindowClass::ModernNavigation, 0);
	const auto *panel = FindWindowById(WindowClass::ModernContext, 0);
	const int left = nav != nullptr ? std::min<int>(nav->width, width - 1) : 0;
	const int top = std::clamp(GetMainViewTop(), 0, height - 1);
	const int bottom = std::clamp(GetMainViewBottom() - 1, top, height - 1);
	int right = width - 1;
	/* A narrow window uses an overlay instead of reducing the map to a strip. */
	if (panel != nullptr && panel->left - left >= ScaleGUITrad(240)) right = panel->left - 1;
	return {left, top, right, bottom};
}

void SelectModernArea(ModernUIArea area)
{
	CloseWindowByClass(WindowClass::DropdownMenu);
	ResetObjectToPlace();
	CloseWindowByClass(WindowClass::ModernContext);
	selected_area = area;
	ShowModernActionPanel(area);
	RelocateAllWindows(_screen.width, _screen.height);
	SetWindowDirty(WindowClass::ModernNavigation, 0);
	SetWindowDirty(WindowClass::MainToolbar, 0);
}

void ToggleModernContext()
{
	if (!IsModernContextOpen()) {
		SelectModernArea(selected_area);
		return;
	}
	CloseWindowByClass(WindowClass::DropdownMenu);
	ResetObjectToPlace();
	CloseWindowByClass(WindowClass::ModernContext);
	RelocateAllWindows(_screen.width, _screen.height);
	SetWindowDirty(WindowClass::ModernNavigation, 0);
	SetWindowDirty(WindowClass::MainToolbar, 0);
}
