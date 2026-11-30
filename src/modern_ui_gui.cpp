/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ui_theme.h Palette roles for the Modern UI pilot. */

/** @file modern_ui_gui.cpp Navigation and work area for the modern layout. */

#include "stdafx.h"
#include "smallmap_gui.h"
#include "dropdown_func.h"
#include "transparency.h"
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
	ClearHighlightedTransportLine();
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
	ShowModernMinimap();
}

void HideModernNavigation()
{
	CloseWindowByClass(WindowClass::ModernContext);
	CloseWindowByClass(WindowClass::ModernNavigation);
	CloseWindowByClass(WindowClass::ModernMinimap);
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
		const int right_aligned = std::max(0, width - static_cast<int>(panel->width));
		if (panel->left != right_aligned) {
			panel->SetDirty();
			panel->left = right_aligned;
			panel->SetDirty();
		}
	}
	RelayoutModernMinimap();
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

namespace {

enum LayerWidget : WidgetID { LL_PRESET, LL_RESET, LL_FIRST };

struct Layer {
	StringID label;
	TransparencyOption native = TransparencyOption::Invalid;
	ModernMapLayer extra = ModernMapLayer::Roads;
};

constexpr std::array layers{
	Layer{STR_TERRITORY_TREES, TransparencyOption::Trees},
	Layer{STR_TERRITORY_HOUSES, TransparencyOption::Houses},
	Layer{STR_TERRITORY_INDUSTRIES, TransparencyOption::Industries},
	Layer{STR_TERRITORY_ROADS, TransparencyOption::Invalid, ModernMapLayer::Roads},
	Layer{STR_TERRITORY_RAILS, TransparencyOption::Invalid, ModernMapLayer::Rails},
	Layer{STR_TERRITORY_BRIDGES, TransparencyOption::Bridges},
	Layer{STR_TERRITORY_STATIONS, TransparencyOption::Buildings},
	Layer{STR_TERRITORY_VEHICLES, TransparencyOption::Invalid, ModernMapLayer::Vehicles},
	Layer{STR_TERRITORY_POWER, TransparencyOption::Catenary},
	Layer{STR_TERRITORY_LABELS, TransparencyOption::Invalid, ModernMapLayer::Labels},
};

enum class LayerState : uint8_t { Visible, Transparent, Hidden };

using LayerPreset = std::array<LayerState, layers.size()>;
constexpr auto V = LayerState::Visible;
constexpr auto T = LayerState::Transparent;
constexpr auto H = LayerState::Hidden;

constexpr std::array<LayerPreset, 7> presets{{
	{V,V,V,V,V,V,V,V,V,V}, // Normal
	{H,T,T,V,V,T,T,V,V,V}, // Construction
	{H,H,T,V,V,V,T,V,V,V}, // Network
	{H,T,T,H,V,V,T,V,V,V}, // Rail
	{H,T,T,V,H,V,T,V,H,V}, // Road
	{H,H,H,H,H,H,H,H,H,H}, // Emphasize native terrain relief
	{H,T,V,V,V,V,T,V,V,V}, // Industry
}};

constexpr std::array preset_names{
	STR_TERRITORY_NORMAL, STR_TERRITORY_BUILD, STR_TERRITORY_NETWORK, STR_TERRITORY_RAIL_MODE,
	STR_TERRITORY_ROAD_MODE, STR_TERRITORY_RELIEF, STR_TERRITORY_INDUSTRIAL, STR_TERRITORY_CUSTOM,
};

LayerState GetLayerState(Layer layer)
{
	if (layer.native == TransparencyOption::Invalid) return IsModernMapLayerHidden(layer.extra) ? H : V;
	if (IsInvisibilitySet(layer.native)) return H;
	return IsTransparencySet(layer.native) ? T : V;
}

void SetLayerState(Layer layer, LayerState state)
{
	if (layer.native == TransparencyOption::Invalid) {
		SB(_settings_client.gui.modern_map_hidden, to_underlying(layer.extra), 1, state == H ? 1 : 0);
	} else {
		_transparency_opt.Set(layer.native, state != V);
		_invisibility_opt.Set(layer.native, state == H);
	}
}

size_t FindPreset()
{
	for (size_t i = 0; i < presets.size(); ++i) {
		if (std::ranges::equal(layers, presets[i], {}, GetLayerState)) return i;
	}
	return presets.size();
}

std::unique_ptr<NWidgetBase> MakeLayerRows()
{
	auto column = std::make_unique<NWidgetVertical>();
	for (size_t i = 0; i < layers.size(); ++i) {
		auto row = std::make_unique<NWidgetLeaf>(WWT_EMPTY, Colours::Invalid, LL_FIRST + i, WidgetData{}, STR_TERRITORY_LAYERS);
		row->SetMinimalSize(238, 17);
		row->SetFill(1, 0);
		column->Add(std::move(row));
	}
	return column;
}

constexpr std::initializer_list<NWidgetPart> layer_widgets{
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_CLOSEBOX, Colours::Grey),
		NWidget(WWT_CAPTION, Colours::Grey), SetStringTip(STR_TERRITORY_LAYERS),
	EndContainer(),
	NWidget(WWT_DROPDOWN, Colours::Grey, LL_PRESET), SetMinimalSize(170, 17), SetStringTip(STR_TERRITORY_PRESET), SetFill(1, 0),
	NWidgetFunction(MakeLayerRows),
	NWidget(WWT_PUSHTXTBTN, Colours::Grey, LL_RESET), SetStringTip(STR_TERRITORY_RESET), SetFill(1, 0),
};

WindowDesc layer_desc(WindowPosition::Automatic, {}, 0, 0, WindowClass::ModernLayers, WindowClass::None, {}, layer_widgets);

class ModernLayersWindow : public Window {
public:
	ModernLayersWindow(WindowDesc &desc, WindowNumber number) : Window(desc) { this->InitNested(number); }

	void OnPaint() override
	{
		GfxFillRect(0, 0, this->width - 1, this->height - 1, UITheme::Background);
		this->DrawWidgets();
	}

	std::string GetWidgetString(WidgetID widget, StringID id) const override
	{
		if (widget == LL_PRESET) return GetString(preset_names[FindPreset()]);
		return this->Window::GetWidgetString(widget, id);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget < LL_FIRST || widget >= LL_FIRST + static_cast<WidgetID>(layers.size())) return;
		const auto &layer = layers[widget - LL_FIRST];
		const LayerState state = GetLayerState(layer);
		const StringID label = state == V ? STR_TERRITORY_VISIBLE : state == T ? STR_TERRITORY_TRANSPARENT : STR_TERRITORY_HIDDEN;
		UITheme::DrawListRow(r, state != V);
		DrawString(r.Shrink(ScaleGUITrad(4), 0).CentreToHeight(GetCharacterHeight(FontSize::Normal)),
				GetString(STR_TERRITORY_ROW, layer.label, label), UITheme::Text());
	}

	void OnDropdownSelect(WidgetID widget, int index, int) override
	{
		if (widget != LL_PRESET || index < 0 || static_cast<size_t>(index) >= presets.size()) return;
		for (size_t i = 0; i < layers.size(); ++i) SetLayerState(layers[i], presets[index][i]);
		MarkWholeScreenDirty();
	}

	void OnClick(Point, WidgetID widget, int) override
	{
		if (widget == LL_RESET) {
			this->OnDropdownSelect(LL_PRESET, 0, 0);
		} else if (widget == LL_PRESET) {
			DropDownList options;
			for (size_t i = 0; i < preset_names.size(); ++i) options.push_back(MakeDropDownListStringItem(preset_names[i], i, i == presets.size()));
			ShowDropDownList(this, std::move(options), FindPreset(), widget);
		} else if (widget >= LL_FIRST && widget < LL_FIRST + static_cast<WidgetID>(layers.size())) {
			const auto &layer = layers[widget - LL_FIRST];
			const auto current = GetLayerState(layer);
			SetLayerState(layer, current == H ? V : current == T || layer.native == TransparencyOption::Invalid ? H : T);
			MarkWholeScreenDirty();
		}
	}
};

} // namespace

bool IsModernMapLayerHidden(ModernMapLayer layer)
{
	return UseModernUILayout() && HasBit(_settings_client.gui.modern_map_hidden, to_underlying(layer));
}

void ShowModernMapLayers()
{
	AllocateWindowDescFront<ModernLayersWindow>(layer_desc, 0);
}
