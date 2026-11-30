/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file transport_line_gui.cpp Management of company-owned shared schedules. */

#include "stdafx.h"
#include "command_func.h"
#include "company_base.h"
#include "company_func.h"
#include "dropdown_func.h"
#include "depot_map.h"
#include "rail_map.h"
#include "road_map.h"
#include "water_map.h"
#include "waypoint_base.h"
#include "viewport_type.h"
#include "tilehighlight_func.h"
#include "vehicle_func.h"
#include "vehicle_gui.h"
#include "zoom_func.h"
#include "gui.h"
#include "order_cmd.h"
#include "operations_gui.h"
#include "palette_func.h"
#include "textbuf_gui.h"
#include "roadveh.h"
#include "station_base.h"
#include "station_map.h"
#include "string_func.h"
#include "strings_func.h"
#include "timer/timer_game_realtime.h"
#include "transport_line_gui.h"
#include "ui_theme.h"
#include "vehicle_base.h"
#include "viewport_func.h"
#include "window_func.h"
#include "window_gui.h"

#include "table/sprites.h"
#include "table/strings.h"

#include "safeguards.h"

namespace {

using LineAction = TransportLineAction;
OrderListID highlighted_line = OrderListID::Invalid();

constexpr std::array line_types{
	STR_LINES_TRAIN, STR_LINES_TRUCK, STR_LINES_BUS, STR_LINES_SHIP, STR_LINES_AIR,
};

int LineTypeIndex(VehicleType type, bool bus)
{
	return to_underlying(type) + (type > VehicleType::Road || bus ? 1 : 0);
}

const OrderList *LocalLine(OrderListID id)
{
	const OrderList *line = OrderList::GetIfValid(id);
	return line != nullptr && line->IsTransportLine() && line->line_owner == _local_company ? line : nullptr;
}

enum LineWidget : WidgetID {
	LW_FILTER, LW_SORT, LW_SEARCH, LW_CREATE, LW_IMPORT, LW_LINES, LW_LINE_SCROLL,
	LW_INFO, LW_RENAME, LW_COLOUR, LW_DELETE, LW_ASSIGN, LW_DETACH,
	LW_ROUTE, LW_ROUTE_SCROLL, LW_ORDERS, LW_MAP, LW_REMOVE, LW_UP, LW_DOWN, LW_LOCATE, LW_LOAD, LW_UNLOAD, LW_DIAGRAM, LW_HIGHLIGHT, LW_PICK_HINT, LW_FLEET, LW_FLEET_SCROLL,
};

constexpr std::initializer_list<NWidgetPart> line_widgets{
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_CLOSEBOX, Colours::Grey),
		NWidget(WWT_CAPTION, Colours::Grey), SetStringTip(STR_LINES_TITLE),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_DROPDOWN, Colours::Grey, LW_FILTER), SetMinimalSize(95, 17), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_DROPDOWN, Colours::Grey, LW_SORT), SetMinimalSize(110, 17), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, LW_SEARCH), SetStringTip(STR_LINES_SEARCH), SetFill(1, 0), SetResize(1, 0), SetPadding(0, 4, 0, 2),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, LW_CREATE), SetMinimalSize(97, 17), SetStringTip(STR_TERRITORY_CREATE), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_DROPDOWN, Colours::Grey, LW_IMPORT), SetMinimalSize(95, 17), SetStringTip(STR_LINES_IMPORT), SetFill(1, 0), SetResize(1, 0),
	EndContainer(),
	NWidget(WWT_LABEL, Colours::Invalid), SetStringTip(STR_TERRITORY_LINE_HEADER), SetFill(1, 0),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, LW_LINES), SetMinimalSize(572, 72), SetFill(1, 1), SetResize(1, 1),
			SetScrollbar(LW_LINE_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, LW_LINE_SCROLL),
	EndContainer(),
	NWidget(WWT_LABEL, Colours::Invalid), SetStringTip(STR_TERRITORY_FLEET_HEADER), SetFill(1, 0),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, LW_FLEET), SetMinimalSize(1, 35), SetFill(1, 0), SetResize(1, 0),
			SetScrollbar(LW_FLEET_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, LW_FLEET_SCROLL),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey, LW_INFO), SetMinimalSize(1, 47), SetFill(1, 0), SetResize(1, 0), EndContainer(),
	NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, LW_RENAME), SetStringTip(STR_LINES_RENAME), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_DROPDOWN, Colours::Grey, LW_COLOUR), SetStringTip(STR_LINES_COLOUR), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, LW_DELETE), SetStringTip(STR_LINES_DELETE), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_DROPDOWN, Colours::Grey, LW_ASSIGN), SetStringTip(STR_LINES_ASSIGN), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_DROPDOWN, Colours::Grey, LW_DETACH), SetStringTip(STR_LINES_DETACH), SetFill(1, 0), SetResize(1, 0),
	EndContainer(),
	NWidget(WWT_LABEL, Colours::Invalid), SetStringTip(STR_TERRITORY_ROUTE_HEADER), SetFill(1, 0),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, LW_ROUTE), SetMinimalSize(1, 78), SetFill(1, 1), SetResize(1, 1),
			SetScrollbar(LW_ROUTE_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, LW_ROUTE_SCROLL),
	EndContainer(),
	NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize),
		NWidget(WWT_DROPDOWN, Colours::Grey, LW_LOAD), SetStringTip(STR_LINES_LOAD), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_DROPDOWN, Colours::Grey, LW_UNLOAD), SetStringTip(STR_LINES_UNLOAD), SetFill(1, 0), SetResize(1, 0),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey, LW_DIAGRAM), SetMinimalSize(1, 62), SetFill(1, 0), SetResize(1, 0), EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, LW_ORDERS), SetStringTip(STR_LINES_NATIVE_ORDERS), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_TEXTBTN, Colours::Grey, LW_MAP), SetStringTip(STR_LINES_ADD_STATION), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, LW_REMOVE), SetStringTip(STR_LINES_REMOVE_STOP), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, LW_UP), SetStringTip(STR_LINES_UP), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, LW_DOWN), SetStringTip(STR_LINES_DOWN), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, LW_HIGHLIGHT), SetStringTip(STR_TERRITORY_LINE_MARK), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, LW_LOCATE), SetStringTip(STR_OPERATIONS_LOCATE), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_RESIZEBOX, Colours::Grey),
	EndContainer(),
	NWidget(WWT_LABEL, Colours::Invalid, LW_PICK_HINT), SetMinimalSize(1, 13), SetStringTip(STR_TERRITORY_PICK), SetFill(1, 0),
};

WindowDesc lines_desc(WindowPosition::Automatic, {}, 0, 0, WindowClass::TransportLines, WindowClass::None, {}, line_widgets);

class TransportLinesWindow : public Window {
	Scrollbar *line_scroll;
	Scrollbar *route_scroll;
	Scrollbar *fleet_scroll;
	std::vector<OrderListID> lines;
	std::vector<VehicleID> assigned;
	OrderListID selected = OrderListID::Invalid();
	VehicleOrderID stop = INVALID_VEH_ORDER_ID;
	CompanyID company = _local_company;
	std::string search;
	int filter = 0;
	int sort = 0;
	struct Metrics {
		uint active = 0;
		uint inactive = 0;
		uint64_t capacity = 0;
		Money current = 0;
		Money previous = 0;
		unsigned alerts = 0;
	} metrics;

	enum class TextAction { Search, Create, Import, Rename };
	TextAction text_action = TextAction::Search;
	OrderListID pending_line = OrderListID::Invalid();
	VehicleID pending_vehicle = VehicleID::Invalid();
	int pending_type = 0;

	int RowHeight() const { return GetCharacterHeight(FontSize::Normal) + ScaleGUITrad(6); }

	void Post(LineAction action, OrderListID line, VehicleID vehicle = VehicleID::Invalid(),
			uint16_t value = 0, uint16_t extra = 0, const std::string &name = {})
	{
		Command<Commands::ManageTransportLine>::Post(STR_LINES_COMMAND_ERROR, action, line, vehicle, value, extra, name);
		if (line != OrderListID::Invalid() && line == GetHighlightedTransportLine()) MarkWholeScreenDirty();
		this->RefreshList();
	}

	void UpdateSelection()
	{
		const auto *line = LocalLine(this->selected);
		const bool own = Company::IsValidID(_local_company);
		const bool has_line = line != nullptr;
		const auto count = has_line ? line->GetNumOrders() : 0;
		if (this->stop >= count) this->stop = INVALID_VEH_ORDER_ID;
		const bool has_stop = this->stop != INVALID_VEH_ORDER_ID;
		this->route_scroll->SetCount(count);
		this->metrics = {};
		this->assigned.clear();
		if (line != nullptr) {
			for (const Vehicle *v = line->GetFirstSharedVehicle(); v != nullptr; v = v->NextShared()) {
				this->assigned.push_back(v->index);
				if (!v->vehstatus.Any({VehState::Stopped, VehState::Crashed}) && !v->IsChainInDepot()) ++this->metrics.active;
				this->metrics.current += v->GetDisplayProfitThisYear();
				this->metrics.previous += v->GetDisplayProfitLastYear();
				for (const Vehicle *part = v; part != nullptr; part = part->Next()) this->metrics.capacity += part->cargo_cap;
			}
			this->metrics.inactive = line->GetNumVehicles() - this->metrics.active;
			this->metrics.alerts = GetPendingTransportLineAlerts(line->index);
		}
		this->fleet_scroll->SetCount(this->assigned.size());
		this->SetWidgetsDisabledState(!own, LW_CREATE, LW_IMPORT);
		this->SetWidgetsDisabledState(!has_line, LW_RENAME, LW_COLOUR, LW_DELETE, LW_ASSIGN, LW_MAP, LW_HIGHLIGHT);
		this->SetWidgetsDisabledState(!has_line || line->GetNumVehicles() == 0, LW_DETACH, LW_ORDERS);
		this->SetWidgetsDisabledState(!has_stop, LW_REMOVE);
		this->SetWidgetsDisabledState(!has_stop || !line->GetOrderAt(this->stop)->IsType(OT_GOTO_STATION) ||
				line->GetOrderAt(this->stop)->GetNonStopType().Test(OrderNonStopFlag::GoVia), LW_LOAD, LW_UNLOAD);
		this->SetWidgetsDisabledState(!has_stop || this->stop == 0, LW_UP);
		this->SetWidgetsDisabledState(!has_stop || this->stop + 1 >= count, LW_DOWN);
		this->SetWidgetsDisabledState(!has_stop || line->GetOrderAt(this->stop)->GetLocation(line->line_type) == INVALID_TILE, LW_LOCATE);
		this->SetDirty();
	}

	void RefreshList()
	{
		if (this->company != _local_company) {
			this->company = _local_company;
			this->selected = OrderListID::Invalid();
		}
		this->lines.clear();
		if (Company::IsValidID(_local_company)) {
			for (const auto *line : OrderList::Iterate()) {
				if (!line->IsTransportLine() || line->line_owner != _local_company) continue;
				if (this->filter != 0 && LineTypeIndex(line->line_type, line->line_bus) != this->filter - 1) continue;
				if (!this->search.empty() && !StrContainsIgnoreCase(line->line_name, this->search)) continue;
				this->lines.push_back(line->index);
			}
		}
		std::ranges::stable_sort(this->lines, [this](OrderListID a, OrderListID b) {
			const auto *left = OrderList::Get(a);
			const auto *right = OrderList::Get(b);
			if (this->sort == 1 && left->GetNumVehicles() != right->GetNumVehicles()) return left->GetNumVehicles() > right->GetNumVehicles();
			return StrNaturalCompare(left->line_name, right->line_name) < 0;
		});
		if (std::ranges::find(this->lines, this->selected) == this->lines.end()) {
			this->selected = OrderListID::Invalid();
			this->stop = INVALID_VEH_ORDER_ID;
		}
		this->line_scroll->SetCount(this->lines.size());
		this->UpdateSelection();
	}

	void Input(TextAction action, StringID title, const std::string &initial = {})
	{
		this->text_action = action;
		ShowQueryString(initial, title, 64, this, CS_ALPHANUMERAL, {QueryStringFlag::LengthIsInChars, QueryStringFlag::AcceptUnchanged});
	}

	void VehicleMenu(WidgetID widget)
	{
		const auto *line = LocalLine(this->selected);
		DropDownList options;
		for (const Vehicle *v : Vehicle::Iterate()) {
			if (v->owner != _local_company || !IsCompanyBuildableVehicleType(v) || !v->IsPrimaryVehicle()) continue;
			if (widget == LW_IMPORT) {
				if (v->orders == nullptr || v->GetNumManualOrders() == 0 || v->orders->IsTransportLine() || v->FirstShared() != v) continue;
			} else {
				if (line == nullptr || v->type != line->line_type) continue;
				if (v->type == VehicleType::Road && RoadVehicle::From(v)->IsBus() != line->line_bus) continue;
				if ((v->orders == line) != (widget == LW_DETACH)) continue;
			}
			options.push_back(MakeDropDownListStringItem(GetString(STR_VEHICLE_NAME, v->index), v->index.base()));
		}
		if (options.empty()) options.push_back(MakeDropDownListStringItem(STR_LINES_NO_VEHICLES, -1, true));
		ShowDropDownList(this, std::move(options), -1, widget, 0, DropDownOption::Filterable);
	}

public:
	TransportLinesWindow(WindowDesc &desc, WindowNumber number) : Window(desc)
	{
		this->CreateNestedTree();
		this->line_scroll = this->GetScrollbar(LW_LINE_SCROLL);
		this->route_scroll = this->GetScrollbar(LW_ROUTE_SCROLL);
		this->fleet_scroll = this->GetScrollbar(LW_FLEET_SCROLL);
		this->FinishInitNested(number);
		this->RefreshList();
	}

	void Select(OrderListID id)
	{
		this->filter = 0;
		this->search.clear();
		this->selected = id;
		this->stop = INVALID_VEH_ORDER_ID;
		this->route_scroll->SetPosition(0);
		this->RefreshList();
		const auto it = std::ranges::find(this->lines, id);
		if (it != this->lines.end()) this->line_scroll->ScrollTowards(std::distance(this->lines.begin(), it));
	}

	void OnPaint() override
	{
		GfxFillRect(0, 0, this->width - 1, this->height - 1, UITheme::Background);
		this->DrawWidgets();
	}

	void OnResize() override
	{
		this->line_scroll->SetCapacity(this->GetWidget<NWidgetBase>(LW_LINES)->GetCurrentRect().Height() / this->RowHeight());
		this->route_scroll->SetCapacity(this->GetWidget<NWidgetBase>(LW_ROUTE)->GetCurrentRect().Height() / this->RowHeight());
		this->fleet_scroll->SetCapacity(this->GetWidget<NWidgetBase>(LW_FLEET)->GetCurrentRect().Height() / this->RowHeight());
	}

	std::string GetWidgetString(WidgetID widget, StringID str) const override
	{
		if (widget == LW_PICK_HINT && !this->IsWidgetLowered(LW_MAP)) return {};
		if (widget == LW_HIGHLIGHT && this->selected == GetHighlightedTransportLine() && this->selected != OrderListID::Invalid()) {
			return GetString(STR_TERRITORY_LINE_UNMARK);
		}
		if (widget == LW_FILTER) return GetString(this->filter == 0 ? STR_LINES_ALL_TYPES : line_types[this->filter - 1]);
		if (widget == LW_SORT) return GetString(this->sort == 0 ? STR_LINES_SORT_NAME : STR_LINES_SORT_VEHICLES);
		return this->Window::GetWidgetString(widget, str);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		const auto *line = LocalLine(this->selected);
		Rect row = r.WithHeight(this->RowHeight());
		const auto text = [](const Rect &area) { return area.Shrink(ScaleGUITrad(5), 0).CentreToHeight(GetCharacterHeight(FontSize::Normal)); };
		if (widget == LW_LINES) {
			if (this->lines.empty()) {
				DrawString(text(row), this->filter == 0 && this->search.empty() ? STR_TERRITORY_EMPTY : STR_LINES_NONE, UITheme::Text(UITheme::Muted));
				return;
			}
			const auto [first, last] = this->line_scroll->GetVisibleRangeIterators(this->lines);
			for (auto it = first; it != last; ++it, row = row.Translate(0, this->RowHeight())) {
				const auto *candidate = LocalLine(*it);
				if (candidate == nullptr) continue;
				UITheme::DrawListRow(row, *it == this->selected);
				GfxFillRect(row.WithWidth(ScaleGUITrad(3), false), GetColourGradient(candidate->line_colour, Shade::Lighter));
				const auto stops = std::ranges::count_if(candidate->GetOrders(), [](const Order &order) { return order.IsType(OT_GOTO_STATION); });
				DrawString(text(row), GetString(STR_LINES_ROW, candidate->line_name, line_types[LineTypeIndex(candidate->line_type, candidate->line_bus)],
						candidate->GetNumVehicles(), stops), UITheme::Text());
			}
		}
		if (widget == LW_FLEET && line != nullptr) {
			if (this->assigned.empty()) DrawString(text(row), STR_LINES_NO_VEHICLES, UITheme::Text(UITheme::Muted));
			const auto [first, last] = this->fleet_scroll->GetVisibleRangeIterators(this->assigned);
			for (auto it = first; it != last; ++it, row = row.Translate(0, this->RowHeight())) {
				const auto *v = Vehicle::GetIfValid(*it);
				if (v == nullptr || v->orders != line) continue;
				UITheme::DrawListRow(row, false);
				DrawString(text(row), GetString(STR_VEHICLE_NAME, v->index), UITheme::Text());
			}
		}
		if (widget == LW_INFO && line != nullptr) {
			DrawString(text(row), GetString(STR_LINES_ACTIVITY, this->metrics.active, this->metrics.inactive, this->metrics.capacity, this->metrics.alerts), UITheme::Text());
			row = row.Translate(0, GetCharacterHeight(FontSize::Normal) + ScaleGUITrad(2));
			DrawString(text(row), GetString(STR_LINES_FINANCES, this->metrics.current, this->metrics.previous), UITheme::Text());
			row = row.Translate(0, GetCharacterHeight(FontSize::Normal) + ScaleGUITrad(2));
			DrawString(text(row), STR_LINES_PROFIT_NOTE, UITheme::Text(UITheme::Muted));
		}
		if (widget == LW_DIAGRAM && line != nullptr) {
			const int label_height = GetCharacterHeight(FontSize::Normal);
			DrawString(text(row), STR_LINES_DIAGRAM, UITheme::Text(UITheme::Muted));
			std::vector<Point> points;
			for (const Order &order : line->GetOrders()) {
				if (order.IsType(OT_IMPLICIT)) continue;
				const auto tile = order.GetLocation(line->line_type);
				if (tile != INVALID_TILE) points.emplace_back(static_cast<int>(TileX(tile)), static_cast<int>(TileY(tile)));
			}
			if (points.empty()) return;
			const auto [min_x, max_x] = std::ranges::minmax_element(points, {}, &Point::x);
			const auto [min_y, max_y] = std::ranges::minmax_element(points, {}, &Point::y);
			const Rect diagram = r.Shrink(ScaleGUITrad(8), ScaleGUITrad(5)).WithY(r.top + label_height + ScaleGUITrad(5), r.bottom - ScaleGUITrad(5));
			const auto plot = [&](Point point) {
				const int dx = max_x->x - min_x->x;
				const int dy = max_y->y - min_y->y;
				return Point{
					dx != 0 ? diagram.left + (point.x - min_x->x) * (diagram.Width() - 1) / dx : (diagram.left + diagram.right) / 2,
					dy != 0 ? diagram.top + (point.y - min_y->y) * (diagram.Height() - 1) / dy : (diagram.top + diagram.bottom) / 2,
				};
			};
			const PixelColour colour = GetColourGradient(line->line_colour, Shade::Lightest);
			Point previous = plot(points.front());
			for (Point p : points) {
				const Point next = plot(p);
				GfxDrawLine(previous.x, previous.y, next.x, next.y, colour);
				previous = next;
			}
			for (Point p : points) {
				const Point next = plot(p);
				GfxFillRect(next.x - 2, next.y - 2, next.x + 2, next.y + 2, colour);
			}
		}
		if (widget == LW_ROUTE && line != nullptr) {
			if (line->GetNumOrders() == 0) DrawString(text(row), STR_LINES_EMPTY_ROUTE, UITheme::Text(UITheme::Muted));
			const uint end = std::min<uint>(line->GetNumOrders(), this->route_scroll->GetPosition() + this->route_scroll->GetCapacity());
			for (uint i = this->route_scroll->GetPosition(); i < end; ++i, row = row.Translate(0, this->RowHeight())) {
				const auto *order = line->GetOrderAt(i);
				UITheme::DrawListRow(row, i == this->stop);
				std::string label;
				switch (order->GetType()) {
					case OT_GOTO_STATION: label = GetString(STR_STATION_NAME, order->GetDestination().ToStationID()); break;
					case OT_IMPLICIT: label = GetString(STR_LINES_IMPLICIT, order->GetDestination().ToStationID()); break;
					case OT_GOTO_WAYPOINT: label = GetString(STR_ORDER_GO_TO_WAYPOINT, order->GetDestination().ToStationID()); break;
					case OT_GOTO_DEPOT: label = GetString(STR_LINES_DEPOT); break;
					case OT_CONDITIONAL: label = GetString(STR_ORDER_CONDITIONAL_UNCONDITIONAL, order->GetConditionSkipToOrder() + 1); break;
					default: label = GetString(STR_LINES_OTHER_ORDER); break;
				}
				DrawString(text(row), GetString(STR_LINES_ORDER_ROW, i + 1, label), UITheme::Text());
			}
		}
	}

	void OnQueryTextFinished(std::optional<std::string> value) override
	{
		if (!value.has_value() || this->company != _local_company) return;
		switch (this->text_action) {
			case TextAction::Search: this->search = *value; this->RefreshList(); break;
			case TextAction::Rename: this->Post(LineAction::Rename, this->pending_line, VehicleID::Invalid(), 0, 0, *value); break;
			case TextAction::Import: this->Post(LineAction::Adopt, OrderListID::Invalid(), this->pending_vehicle, 0, 0, *value); break;
			case TextAction::Create: {
				const int type = this->pending_type > 1 ? this->pending_type - 1 : this->pending_type;
				this->Post(LineAction::Create, OrderListID::Invalid(), VehicleID::Invalid(), type, this->pending_type == 2, *value);
				break;
			}
		}
	}

	void OnDropdownSelect(WidgetID widget, int index, int) override
	{
		if (index < 0) return;
		if (widget == LW_FILTER) { this->filter = index; this->RefreshList(); }
		if (widget == LW_SORT) { this->sort = index; this->RefreshList(); }
		if (widget == LW_COLOUR) this->Post(LineAction::Colour, this->selected, VehicleID::Invalid(), index);
		if (widget == LW_CREATE) { this->pending_type = index; this->Input(TextAction::Create, STR_LINES_CREATE); }
		if (widget == LW_IMPORT) {
			this->pending_vehicle = VehicleID(index);
			this->Input(TextAction::Import, STR_LINES_IMPORT);
		}
		if (widget == LW_LOAD || widget == LW_UNLOAD) {
			this->Post(widget == LW_LOAD ? LineAction::Load : LineAction::Unload, this->selected, VehicleID::Invalid(), this->stop, index);
		}
		if (widget == LW_DETACH) this->Post(LineAction::Detach, this->selected, VehicleID(index));
		if (widget == LW_ASSIGN) {
			const auto *v = Vehicle::GetIfValid(VehicleID(index));
			if (v == nullptr) return;
			if (v->GetNumOrders() == 0) {
				this->Post(LineAction::Assign, this->selected, v->index);
				return;
			}
			this->pending_line = this->selected;
			this->pending_vehicle = v->index;
			ShowQuery(GetEncodedString(STR_LINES_ASSIGN), GetEncodedString(STR_LINES_REPLACE_QUERY), this,
					[](Window *parent, bool yes) {
						if (!yes) return;
						auto *self = static_cast<TransportLinesWindow *>(parent);
						if (self == nullptr || self->company != _local_company) return;
						self->Post(LineAction::Assign, self->pending_line, self->pending_vehicle, 1);
					});
		}
	}

	void OnClick(Point pt, WidgetID widget, int click_count) override
	{
		const auto *line = LocalLine(this->selected);
		switch (widget) {
			case LW_LINES: {
				const auto it = this->line_scroll->GetScrolledItemFromWidget(this->lines, pt.y, this, widget, 0, this->RowHeight());
				if (it == this->lines.end()) break;
				this->selected = *it;
				this->stop = INVALID_VEH_ORDER_ID;
				this->route_scroll->SetPosition(0);
				this->UpdateSelection();
				line = LocalLine(this->selected);
				if (click_count > 1 && line != nullptr && line->GetFirstSharedVehicle() != nullptr) ShowOrdersWindow(line->GetFirstSharedVehicle());
				break;
			}
			case LW_FLEET: {
				if (line == nullptr) break;
				const auto it = this->fleet_scroll->GetScrolledItemFromWidget(this->assigned, pt.y, this, widget, 0, this->RowHeight());
				if (it == this->assigned.end()) break;
				const auto *v = Vehicle::GetIfValid(*it);
				if (v != nullptr && v->orders == line) ShowVehicleViewWindow(v);
				break;
			}
			case LW_ROUTE: {
				if (line == nullptr) break;
				const auto y = this->GetWidget<NWidgetBase>(widget)->GetCurrentRect().top;
				this->stop = this->route_scroll->GetPosition() + (pt.y - y) / this->RowHeight();
				this->UpdateSelection();
				if (click_count > 1 && this->stop < line->GetNumOrders()) this->OnClick(pt, LW_LOCATE, 1);
				break;
			}
			case LW_LOAD:
			case LW_UNLOAD: {
				if (line == nullptr || this->stop >= line->GetNumOrders()) break;
				const auto *order = line->GetOrderAt(this->stop);
				DropDownList options;
				int selected_item;
				if (widget == LW_LOAD) {
					options.push_back(MakeDropDownListStringItem(STR_LINES_IF_POSSIBLE, OrderLoadType::LoadIfPossible));
					options.push_back(MakeDropDownListStringItem(STR_ORDER_FULL_LOAD, OrderLoadType::FullLoad));
					options.push_back(MakeDropDownListStringItem(STR_ORDER_FULL_LOAD_ANY, OrderLoadType::FullLoadAny));
					options.push_back(MakeDropDownListStringItem(STR_ORDER_NO_LOAD, OrderLoadType::NoLoad));
					selected_item = to_underlying(order->GetLoadType());
				} else {
					options.push_back(MakeDropDownListStringItem(STR_LINES_IF_POSSIBLE, OrderUnloadType::UnloadIfPossible));
					options.push_back(MakeDropDownListStringItem(STR_ORDER_UNLOAD, OrderUnloadType::Unload));
					options.push_back(MakeDropDownListStringItem(STR_ORDER_TRANSFER, OrderUnloadType::Transfer));
					options.push_back(MakeDropDownListStringItem(STR_ORDER_NO_UNLOAD, OrderUnloadType::NoUnload));
					selected_item = to_underlying(order->GetUnloadType());
				}
				ShowDropDownList(this, std::move(options), selected_item, widget);
				break;
			}
			case LW_FILTER:
			case LW_CREATE:
			case LW_SORT:
			case LW_COLOUR: {
				DropDownList options;
				int selected_item = -1;
				if (widget == LW_SORT) {
					options.push_back(MakeDropDownListStringItem(STR_LINES_SORT_NAME, 0));
					options.push_back(MakeDropDownListStringItem(STR_LINES_SORT_VEHICLES, 1));
					selected_item = this->sort;
				} else if (widget == LW_COLOUR && line != nullptr) {
					for (Colours colour = Colours::Begin; colour < Colours::End; ++colour) {
						options.push_back(MakeDropDownListStringItem(STR_COLOUR_DARK_BLUE + to_underlying(colour), to_underlying(colour)));
					}
					selected_item = to_underlying(line->line_colour);
				} else {
					const int offset = widget == LW_FILTER ? 1 : 0;
					if (offset != 0) options.push_back(MakeDropDownListStringItem(STR_LINES_ALL_TYPES, 0));
					for (size_t i = 0; i < line_types.size(); ++i) options.push_back(MakeDropDownListStringItem(line_types[i], i + offset));
					if (offset != 0) selected_item = this->filter;
				}
				ShowDropDownList(this, std::move(options), selected_item, widget);
				break;
			}
			case LW_IMPORT:
			case LW_ASSIGN:
			case LW_DETACH: this->VehicleMenu(widget); break;
			case LW_SEARCH: this->Input(TextAction::Search, STR_LINES_SEARCH, this->search); break;
			case LW_RENAME:
				if (line != nullptr) {
					this->pending_line = this->selected;
					this->Input(TextAction::Rename, STR_LINES_RENAME, line->line_name);
				}
				break;
			case LW_DELETE:
				this->pending_line = this->selected;
				ShowQuery(GetEncodedString(STR_LINES_DELETE), GetEncodedString(STR_LINES_DELETE_QUERY), this,
						[](Window *parent, bool yes) {
							if (!yes) return;
							auto *self = static_cast<TransportLinesWindow *>(parent);
							if (self == nullptr || self->company != _local_company) return;
							if (self->pending_line == highlighted_line) ClearHighlightedTransportLine();
							self->Post(LineAction::Delete, self->pending_line);
						});
				break;
			case LW_ORDERS:
				if (line != nullptr && line->GetFirstSharedVehicle() != nullptr) ShowOrdersWindow(line->GetFirstSharedVehicle());
				break;
			case LW_HIGHLIGHT:
				if (line != nullptr) {
					highlighted_line = highlighted_line == line->index ? OrderListID::Invalid() : line->index;
					MarkWholeScreenDirty();
				}
				break;
			case LW_MAP:
				if (line != nullptr) {
					if (this->IsWidgetLowered(LW_MAP)) { ResetObjectToPlace(); break; }
					SetObjectToPlaceWnd(ANIMCURSOR_PICKSTATION, PAL_NONE, HT_RECT, this);
					this->LowerWidget(LW_MAP);
					this->SetWidgetDirty(LW_MAP);
					this->SetWidgetDirty(LW_PICK_HINT);
				}
				break;
			case LW_REMOVE:
				this->Post(LineAction::RemoveOrder, this->selected, VehicleID::Invalid(), this->stop);
				break;
			case LW_UP:
			case LW_DOWN: {
				const auto destination = this->stop + (widget == LW_UP ? -1 : 1);
				this->Post(LineAction::MoveOrder, this->selected, VehicleID::Invalid(), this->stop, destination);
				this->stop = destination;
				this->UpdateSelection();
				break;
			}
			case LW_LOCATE:
				if (line != nullptr && this->stop < line->GetNumOrders()) {
					const TileIndex tile = line->GetOrderAt(this->stop)->GetLocation(line->line_type);
					if (tile != INVALID_TILE) ScrollMainWindowToTile(tile);
				}
				break;
			default: break;
		}
	}

	void OnPlaceObject(Point, TileIndex tile) override
	{
		const auto *line = LocalLine(this->selected);
		if (line == nullptr) return;
		OrderType type;
		uint16_t destination;
		if (IsTileType(tile, TileType::Station)) {
			const auto station = GetStationIndex(tile);
			type = Waypoint::IsValidID(station) ? OT_GOTO_WAYPOINT :
				line->line_type == VehicleType::Aircraft && IsHangarTile(tile) ? OT_GOTO_DEPOT : OT_GOTO_STATION;
			destination = station.base();
		} else if ((line->line_type == VehicleType::Train && IsRailDepotTile(tile)) ||
				(line->line_type == VehicleType::Road && IsRoadDepotTile(tile)) ||
				(line->line_type == VehicleType::Ship && IsShipDepotTile(tile))) {
			type = OT_GOTO_DEPOT;
			destination = GetDepotIndex(tile).base();
		} else {
			return;
		}
		this->Post(LineAction::AppendDestination, this->selected, VehicleID::Invalid(), destination, type);
		ResetObjectToPlace();
	}

	void OnPlaceObjectAbort() override
	{
		this->RaiseWidget(LW_MAP);
		this->SetWidgetDirty(LW_MAP);
		this->SetWidgetDirty(LW_PICK_HINT);
	}

	void OnRealtimeTick(uint delta_ms) override
	{
		this->elapsed += delta_ms;
		if (this->elapsed < 1000) return;
		this->elapsed = 0;
		this->RefreshList();
	}

private:
	uint elapsed = 0;
};

} // namespace

void ShowTransportLines(OrderListID selected)
{
	auto *window = AllocateWindowDescFront<TransportLinesWindow, true>(lines_desc, 0);
	if (window != nullptr && selected != OrderListID::Invalid()) window->Select(selected);
}


OrderListID GetHighlightedTransportLine()
{
	return LocalLine(highlighted_line) != nullptr ? highlighted_line : OrderListID::Invalid();
}

void ClearHighlightedTransportLine()
{
	if (highlighted_line == OrderListID::Invalid()) return;
	highlighted_line = OrderListID::Invalid();
	MarkWholeScreenDirty();
}
