/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ui_theme.h Indexed palette roles for the modern interface. */

/** @file operations_gui.cpp Read-only company statistics and operational alerts. */

#include "stdafx.h"
#include "operations_alerts.h"
#include "operations_gui.h"
#include "transport_line_gui.h"
#include "order_base.h"
#include <set>
#include "modern_ui_gui.h"
#include "ui_theme.h"
#include "company_base.h"
#include "company_func.h"
#include "settings_type.h"
#include "dropdown_func.h"
#include "station_base.h"
#include "station_func.h"
#include "strings_func.h"
#include "vehicle_base.h"
#include "vehicle_func.h"
#include "vehicle_gui.h"
#include "viewport_func.h"
#include "window_func.h"
#include "zoom_func.h"
#include "timer/timer_game_calendar.h"
#include "timer/timer_game_economy.h"
#include "table/strings.h"

#include "safeguards.h"

namespace {

using Operations::Category;
using Operations::Severity;
using Operations::Key;

struct VehicleObservation {
	Operations::VehicleRules rules;
	TimerGameCalendar::Year build_year{};
	int32_t age = 0;
	int x = 0, y = 0;
};

struct StationObservation {
	Operations::StationRules rules;
	TimerGameCalendar::Date built{};
	TileIndex tile{};
	int32_t observed_since = -1;
};

struct Snapshot {
	Money balance{}, income{}, expenses{};
	std::array<uint32_t, 4> vehicles{};
	uint32_t stations = 0;
	uint32_t active = 0;
	uint32_t inactive = 0;
	uint32_t pending = 0;
};

struct LineObservation {
	std::vector<VehicleID> members;
	int32_t since = -1;
	int32_t financial_year = 0;
	Money starting_profit = 0;
};

struct CompanyOperations {
	CompanyID company = CompanyID::Invalid();
	int32_t day = -1;
	Snapshot snapshot{};
	Operations::Register registry;
	std::map<VehicleID, VehicleObservation> vehicles;
	std::map<StationID, StationObservation> stations;
	std::map<OrderListID, LineObservation> lines;
	std::map<StationID, std::vector<OrderListID>> station_lines;
};

CompanyOperations operations;

void CountPending()
{
	operations.snapshot.pending = static_cast<uint32_t>(std::ranges::count_if(operations.registry.alerts, [](const auto &item) {
		return item.second.IsPending(operations.day);
	}));
}

constexpr std::array category_names{
	STR_OPERATIONS_UNSERVED, STR_OPERATIONS_NO_ORDERS, STR_OPERATIONS_LOSS,
	STR_OPERATIONS_AGE, STR_OPERATIONS_IDLE, STR_OPERATIONS_BACKLOG,
	STR_LINES_ALERT_EMPTY, STR_LINES_ALERT_LOSS,
};

constexpr std::array severity_names{
	STR_OPERATIONS_NOTICE, STR_OPERATIONS_WARNING, STR_OPERATIONS_CRITICAL,
};

constexpr std::array descriptions{
	STR_OPERATIONS_DESC_UNSERVED, STR_OPERATIONS_DESC_NO_ORDERS, STR_OPERATIONS_DESC_LOSS,
	STR_OPERATIONS_DESC_AGE, STR_OPERATIONS_DESC_IDLE, STR_OPERATIONS_DESC_BACKLOG,
	STR_LINES_DESC_EMPTY, STR_LINES_DESC_LOSS,
};

const Station *ResolveStation(uint32_t entity)
{
	const StationID id{static_cast<uint16_t>(entity)};
	const Station *station = Station::GetIfValid(id);
	if (station == nullptr || station->owner != _local_company || station->facilities.None()) return nullptr;
	const auto it = operations.stations.find(id);
	return it != operations.stations.end() && it->second.built == station->build_date && it->second.tile == station->xy ? station : nullptr;
}

const Vehicle *ResolveVehicle(uint32_t entity)
{
	const VehicleID id{entity};
	const Vehicle *vehicle = Vehicle::GetIfValid(id);
	if (vehicle == nullptr || vehicle->owner != _local_company || !vehicle->IsPrimaryVehicle()) return nullptr;
	const auto it = operations.vehicles.find(id);
	return it != operations.vehicles.end() && it->second.build_year == vehicle->build_year &&
			it->second.age <= vehicle->economy_age.base() ? vehicle : nullptr;
}

const OrderList *ResolveLine(uint32_t entity)
{
	const OrderList *line = OrderList::GetIfValid(OrderListID(static_cast<uint16_t>(entity)));
	return line != nullptr && line->IsTransportLine() && line->line_owner == _local_company ? line : nullptr;
}

template <typename Callback>
void ForEachAlertLine(Key key, Callback callback)
{
	if (Operations::IsLineAlert(key.category)) {
		if (const auto *line = ResolveLine(key.entity); line != nullptr) callback(line->index);
	} else if (Operations::IsStationAlert(key.category)) {
		const auto it = operations.station_lines.find(StationID(static_cast<uint16_t>(key.entity)));
		if (it == operations.station_lines.end()) return;
		for (OrderListID id : it->second) {
			if (ResolveLine(id.base()) != nullptr) callback(id);
		}
	} else if (const auto *v = ResolveVehicle(key.entity); v != nullptr && v->orders != nullptr && v->orders->IsTransportLine()) {
		callback(v->orders->index);
	}
}

std::string GetEntityName(Key key)
{
	if (Operations::IsLineAlert(key.category)) {
		if (const auto *line = ResolveLine(key.entity); line != nullptr) return line->line_name;
	} else if (Operations::IsStationAlert(key.category)) {
		if (const auto *station = ResolveStation(key.entity); station != nullptr) return GetString(STR_STATION_NAME, station->index);
	} else {
		if (const auto *vehicle = ResolveVehicle(key.entity); vehicle != nullptr) return GetString(STR_VEHICLE_NAME, vehicle->index);
	}
	return {};
}

enum OperationsWidgets : WidgetID {
	WID_OC_CONTENT, WID_OC_ALERTS,
	WID_OA_CATEGORY, WID_OA_SEVERITY, WID_OA_LIST, WID_OA_SCROLL,
	WID_OA_LOCATE, WID_OA_OPEN, WID_OA_LINE, WID_OA_IGNORE, WID_OA_SNOOZE,
};

constexpr std::initializer_list<NWidgetPart> centre_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_CLOSEBOX, Colours::Grey),
		NWidget(WWT_CAPTION, Colours::Grey), SetStringTip(STR_OPERATIONS_TITLE),
	EndContainer(),
	NWidget(WWT_PANEL, Colours::Grey, WID_OC_CONTENT), SetMinimalSize(330, 180), SetFill(1, 1), EndContainer(),
	NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_OC_ALERTS), SetStringTip(STR_OPERATIONS_ALERTS), SetFill(1, 0),
};

WindowDesc centre_desc(
	WindowPosition::Automatic, {}, 0, 0, WindowClass::OperationsCentre, WindowClass::None, {}, centre_widgets
);

class OperationsCentreWindow : public Window {
public:
	OperationsCentreWindow(WindowDesc &desc, WindowNumber number) : Window(desc)
	{
		this->InitNested(number);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget != WID_OC_CONTENT) return;
		Rect row = r.Shrink(ScaleGUITrad(8)).WithHeight(GetCharacterHeight(FontSize::Normal) + ScaleGUITrad(3));
		if (operations.company != _local_company || !Company::IsValidID(_local_company)) {
			DrawString(row, STR_OPERATIONS_NO_COMPANY, UITheme::Text(UITheme::Muted));
			return;
		}

		const auto &s = operations.snapshot;
		const auto row_text = [&](StringID label, std::string value, PixelColour colour = UITheme::Foreground) {
			UITheme::DrawListRow(row);
			const bool rtl = _current_text_dir == TD_RTL;
			const int value_width = std::min<int>(row.Width(), GetStringBoundingBox(value).width + ScaleGUITrad(6));
			const Rect text = row.CentreToHeight(GetCharacterHeight(FontSize::Normal));
			DrawString(text.Indent(value_width, !rtl), label, UITheme::Text(UITheme::Muted));
			DrawString(text.WithWidth(value_width, !rtl), value, UITheme::Text(colour), AlignmentH::End);
			row = row.Translate(0, row.Height());
		};
		row_text(STR_OPERATIONS_BALANCE, _settings_game.difficulty.infinite_money ? GetString(STR_STATUSBAR_INFINITE_MONEY) : GetString(STR_JUST_CURRENCY_LONG, s.balance));
		row_text(STR_OPERATIONS_INCOME, GetString(STR_JUST_CURRENCY_LONG, s.income));
		row_text(STR_OPERATIONS_EXPENSE, GetString(STR_JUST_CURRENCY_LONG, s.expenses));
		row_text(STR_OPERATIONS_PROFIT, GetString(STR_JUST_CURRENCY_LONG, s.income - s.expenses), s.income >= s.expenses ? UITheme::Positive : UITheme::Error);
		static constexpr std::array labels{STR_OPERATIONS_TRAINS, STR_OPERATIONS_ROAD, STR_OPERATIONS_SHIPS, STR_OPERATIONS_AIRCRAFT};
		for (size_t i = 0; i < labels.size(); ++i) row_text(labels[i], GetString(STR_JUST_COMMA, s.vehicles[i]));
		row_text(STR_OPERATIONS_STATIONS, GetString(STR_JUST_COMMA, s.stations));
		row_text(STR_OPERATIONS_ACTIVE, GetString(STR_JUST_COMMA, s.active));
		row_text(STR_OPERATIONS_INACTIVE, GetString(STR_JUST_COMMA, s.inactive));
		row_text(STR_OPERATIONS_PENDING, GetString(STR_JUST_COMMA, s.pending), s.pending > 0 ? UITheme::Alert : UITheme::Positive);
	}

	void UpdateWidgetSize(WidgetID widget, Dimension &size, const Dimension &, Dimension &, Dimension &) override
	{
		if (widget == WID_OC_CONTENT) size.height = std::max<uint>(size.height,
				12 * (GetCharacterHeight(FontSize::Normal) + ScaleGUITrad(3)) + ScaleGUITrad(16));
	}

	void OnClick(Point, WidgetID widget, int) override
	{
		if (widget == WID_OC_ALERTS) ShowOperationsAlerts();
	}
};

constexpr std::initializer_list<NWidgetPart> alerts_widgets = {
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_CLOSEBOX, Colours::Grey),
		NWidget(WWT_CAPTION, Colours::Grey), SetStringTip(STR_OPERATIONS_ALERTS),
	EndContainer(),
	NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize),
		NWidget(WWT_DROPDOWN, Colours::Grey, WID_OA_CATEGORY), SetMinimalSize(170, 15), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_DROPDOWN, Colours::Grey, WID_OA_SEVERITY), SetMinimalSize(170, 15), SetFill(1, 0), SetResize(1, 0),
	EndContainer(),
	NWidget(NWID_HORIZONTAL),
		NWidget(WWT_PANEL, Colours::Grey, WID_OA_LIST), SetMinimalSize(360, 150), SetFill(1, 1), SetResize(1, 1), SetScrollbar(WID_OA_SCROLL), EndContainer(),
		NWidget(NWID_VSCROLLBAR, Colours::Grey, WID_OA_SCROLL),
	EndContainer(),
	NWidget(NWID_HORIZONTAL, NWidContainerFlag::EqualSize),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_OA_LOCATE), SetStringTip(STR_OPERATIONS_LOCATE), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_OA_OPEN), SetStringTip(STR_OPERATIONS_OPEN), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_OA_LINE), SetStringTip(STR_MODERN_UI_LINES), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_OA_IGNORE), SetStringTip(STR_OPERATIONS_IGNORE), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_PUSHTXTBTN, Colours::Grey, WID_OA_SNOOZE), SetStringTip(STR_OPERATIONS_SNOOZE), SetFill(1, 0), SetResize(1, 0),
		NWidget(WWT_RESIZEBOX, Colours::Grey),
	EndContainer(),
};

WindowDesc alerts_desc(
	WindowPosition::Automatic, {}, 0, 0, WindowClass::OperationsAlerts, WindowClass::None, {}, alerts_widgets
);

class OperationsAlertsWindow : public Window {
	Scrollbar *scroll = nullptr;
	int category = 0;
	int severity = 0;
	std::vector<Key> rows;
	std::optional<Key> selected;

	int RowHeight() const
	{
		return 3 * GetCharacterHeight(FontSize::Normal) + ScaleGUITrad(5);
	}

public:
	OperationsAlertsWindow(WindowDesc &desc, WindowNumber number) : Window(desc)
	{
		this->CreateNestedTree();
		this->scroll = this->GetScrollbar(WID_OA_SCROLL);
		this->FinishInitNested(number);
		this->OnInvalidateData(0, true);
	}

	void OnResize() override
	{
		this->scroll->SetCapacity(std::max(0, this->GetWidget<NWidgetBase>(WID_OA_LIST)->GetCurrentRect().Height() - ScaleGUITrad(4)) / this->RowHeight());
	}

	void OnInvalidateData(int, bool gui_scope) override
	{
		if (!gui_scope) return;
		this->rows.clear();
		if (operations.company == _local_company) {
			for (const auto &[key, alert] : operations.registry.alerts) {
				if (!alert.IsPending(operations.day)) continue;
				if (this->category != 0 && this->category != to_underlying(key.category) + 1) continue;
				if (this->severity != 0 && this->severity != to_underlying(Operations::GetSeverity(key.category)) + 1) continue;
				this->rows.push_back(key);
			}
		}
		std::ranges::stable_sort(this->rows, std::greater{}, [](Key key) { return Operations::GetSeverity(key.category); });
		if (this->selected.has_value() && std::ranges::find(this->rows, *this->selected) == this->rows.end()) this->selected.reset();
		this->scroll->SetCount(this->rows.size());
		this->SetWidgetsDisabledState(!this->selected.has_value(), WID_OA_LOCATE, WID_OA_OPEN, WID_OA_IGNORE, WID_OA_SNOOZE);
		bool has_line = false;
		if (this->selected.has_value()) ForEachAlertLine(*this->selected, [&has_line](OrderListID) { has_line = true; });
		this->SetWidgetsDisabledState(!has_line, WID_OA_LINE);
		this->SetWidgetsDisabledState(!this->selected.has_value() || Operations::IsLineAlert(this->selected->category), WID_OA_LOCATE, WID_OA_OPEN);
		this->SetDirty();
	}

	std::string GetWidgetString(WidgetID widget, StringID stringid) const override
	{
		if (widget == WID_OA_CATEGORY) return GetString(this->category == 0 ? STR_OPERATIONS_ALL_CATEGORIES : category_names[this->category - 1]);
		if (widget == WID_OA_SEVERITY) return GetString(this->severity == 0 ? STR_OPERATIONS_ALL_SEVERITIES : severity_names[this->severity - 1]);
		return this->Window::GetWidgetString(widget, stringid);
	}

	void DrawWidget(const Rect &r, WidgetID widget) const override
	{
		if (widget != WID_OA_LIST || operations.company != _local_company) return;
		Rect row = r.Shrink(ScaleGUITrad(4), ScaleGUITrad(2)).WithHeight(this->RowHeight());
		if (this->rows.empty()) {
			DrawString(row, Company::IsValidID(_local_company) ? STR_OPERATIONS_EMPTY : STR_OPERATIONS_NO_COMPANY, UITheme::Text(UITheme::Muted));
			return;
		}

		const int line_height = GetCharacterHeight(FontSize::Normal);
		auto [first, last] = this->scroll->GetVisibleRangeIterators(this->rows);
		for (auto it = first; it != last; ++it) {
			const auto entity_name = GetEntityName(*it);
			if (entity_name.empty()) {
				row = row.Translate(0, this->RowHeight());
				continue;
			}
			const auto &alert = operations.registry.alerts.at(*it);
			const auto severity = Operations::GetSeverity(it->category);
			UITheme::DrawListRow(row, this->selected == *it);
			const Rect text = row.Shrink(ScaleGUITrad(4), 0).Translate(0, ScaleGUITrad(2));
			DrawString(text, GetString(STR_OPERATIONS_ALERT_HEADING, severity_names[to_underlying(severity)], category_names[to_underlying(it->category)]),
					UITheme::Text(severity == Severity::Critical ? (this->selected == *it ? PixelColour{49} : UITheme::Error) : severity == Severity::Warning ? UITheme::Alert : UITheme::Foreground));
			DrawString(text.Translate(0, line_height), descriptions[to_underlying(it->category)], UITheme::Text());
			DrawString(text.Translate(0, 2 * line_height),
					GetString(STR_OPERATIONS_ALERT_ENTITY, entity_name, TimerGameCalendar::Date{alert.detected}), UITheme::Text(UITheme::Muted));
			row = row.Translate(0, this->RowHeight());
		}
	}

	bool OnTooltip(Point pt, WidgetID widget, TooltipCloseCondition close) override
	{
		if (widget != WID_OA_LIST || operations.company != _local_company) return false;
		const auto it = this->scroll->GetScrolledItemFromWidget(this->rows, pt.y, this, WID_OA_LIST, ScaleGUITrad(2), this->RowHeight());
		if (it == this->rows.end()) return false;
		GuiShowTooltips(this, GetEncodedString(descriptions[to_underlying(it->category)]), close);
		return true;
	}

	void OnDropdownSelect(WidgetID widget, int index, int) override
	{
		if (widget == WID_OA_LINE) {
			if (ResolveLine(index) != nullptr) ShowTransportLines(OrderListID(static_cast<uint16_t>(index)));
			return;
		}
		if (widget == WID_OA_CATEGORY) this->category = index;
		if (widget == WID_OA_SEVERITY) this->severity = index;
		this->scroll->SetPosition(0);
		this->OnInvalidateData(0, true);
	}

	void OnClick(Point pt, WidgetID widget, int) override
	{
		if (widget == WID_OA_CATEGORY || widget == WID_OA_SEVERITY) {
			const bool is_category = widget == WID_OA_CATEGORY;
			const std::span<const StringID> names = is_category ? std::span<const StringID>{category_names} : std::span<const StringID>{severity_names};
			DropDownList options;
			options.push_back(MakeDropDownListStringItem(is_category ? STR_OPERATIONS_ALL_CATEGORIES : STR_OPERATIONS_ALL_SEVERITIES, 0));
			for (size_t i = 0; i < names.size(); ++i) options.push_back(MakeDropDownListStringItem(names[i], static_cast<int>(i) + 1));
			ShowDropDownList(this, std::move(options), is_category ? this->category : this->severity, widget, 0);
			return;
		}

		if (widget == WID_OA_LIST) {
			const auto it = this->scroll->GetScrolledItemFromWidget(this->rows, pt.y, this, WID_OA_LIST, ScaleGUITrad(2), this->RowHeight());
			if (it != this->rows.end()) {
				this->selected = *it;
				this->OnInvalidateData(0, true);
			}
			return;
		}

		if (!this->selected.has_value() || operations.company != _local_company || !Company::IsValidID(_local_company)) return;
		const Key key = *this->selected;
		if (widget == WID_OA_LINE) {
			DropDownList options;
			ForEachAlertLine(key, [&](OrderListID id) {
				const auto *line = ResolveLine(id.base());
				options.push_back(MakeDropDownListStringItem(std::string(line->line_name), id.base()));
			});
			if (options.size() == 1) this->OnDropdownSelect(widget, options.front()->result, 0);
			else if (!options.empty()) ShowDropDownList(this, std::move(options), -1, widget);
			return;
		}
		auto it = operations.registry.alerts.find(key);
		if (it == operations.registry.alerts.end()) return;
		if (widget == WID_OA_IGNORE || widget == WID_OA_SNOOZE) {
			if (widget == WID_OA_IGNORE) it->second.ignored = true;
			else it->second.snoozed_until = static_cast<int64_t>(operations.day) + Operations::SnoozeDays;
			CountPending();
			this->OnInvalidateData(0, true);
			SetWindowDirty(WindowClass::OperationsCentre, 0);
			return;
		}

		if (Operations::IsLineAlert(key.category)) return;
		if (Operations::IsStationAlert(key.category)) {
			const auto *station = ResolveStation(key.entity);
			if (station == nullptr) return;
			if (widget == WID_OA_LOCATE) ScrollMainWindowToTile(station->xy);
			if (widget == WID_OA_OPEN) ShowStationViewWindow(station->index);
		} else {
			const auto *vehicle = ResolveVehicle(key.entity);
			if (vehicle == nullptr) return;
			if (widget == WID_OA_LOCATE) ScrollMainWindowTo(vehicle->x_pos, vehicle->y_pos, vehicle->z_pos);
			if (widget == WID_OA_OPEN) ShowVehicleViewWindow(vehicle);
		}
	}
};

} // namespace

void ResetOperations()
{
	operations = {};
}

void RefreshOperations()
{
	const int32_t day = TimerGameEconomy::date.base();
	if (operations.company != _local_company || day < operations.day) ResetOperations();
	const bool observation_gap = operations.day >= 0 && day - operations.day > Operations::ObservationDays;
	operations.company = _local_company;
	operations.day = day;
	operations.snapshot = {};
	const Company *company = Company::GetIfValid(_local_company);
	if (company != nullptr) {
		auto &snapshot = operations.snapshot;
		snapshot.balance = company->money;
		for (Money cost : company->yearly_expenses[0]) {
			if (cost < 0) snapshot.income -= cost;
			else snapshot.expenses += cost;
		}

		const int32_t date = TimerGameCalendar::date.base();
		operations.registry.BeginSample();
		operations.station_lines.clear();
		std::set<OrderListID> sampled_lines;
		std::set<OrderListID> lines_with_loss;
		for (const OrderList *line : OrderList::Iterate()) {
			if (!line->IsTransportLine() || line->line_owner != _local_company) continue;
			sampled_lines.insert(line->index);
			std::vector<VehicleID> members;
			Money profit = 0;
			for (const Vehicle *v = line->GetFirstSharedVehicle(); v != nullptr; v = v->NextShared()) {
				members.push_back(v->index);
				profit += v->profit_this_year;
			}
			std::ranges::sort(members);
			const auto year = TimerGameEconomy::year.base();
			auto &observation = operations.lines[line->index];
			if (observation.since < 0 || observation_gap || observation.members != members || observation.financial_year != year) {
				observation = {std::move(members), day, year, profit};
			}
			if (line->GetNumVehicles() == 0) {
				operations.registry.Report({Category::LineEmpty, line->index.base()}, date);
			} else if (day - observation.since >= 90 && profit < observation.starting_profit) {
				lines_with_loss.insert(line->index);
				operations.registry.Report({Category::LineLoss, line->index.base()}, date);
			}
			for (const Order &order : line->GetOrders()) {
				if (!order.IsType(OT_GOTO_STATION)) continue;
				auto &matches = operations.station_lines[order.GetDestination().ToStationID()];
				if (matches.empty() || matches.back() != line->index) matches.push_back(line->index);
			}
		}
		std::erase_if(operations.lines, [&](const auto &item) { return !sampled_lines.contains(item.first); });

		for (const Vehicle *v : Vehicle::Iterate()) {
			if (v->owner != _local_company || !IsCompanyBuildableVehicleType(v) || !v->IsPrimaryVehicle()) continue;
			++snapshot.vehicles[to_underlying(v->type)];
			const bool available = !v->vehstatus.Any({VehState::Stopped, VehState::Crashed}) && !v->IsChainInDepot();
			if (available) ++snapshot.active;
			else ++snapshot.inactive;

			auto &previous = operations.vehicles[v->index];
			const int32_t age = v->economy_age.base();
			if (previous.build_year != v->build_year || previous.age > age) {
				operations.registry.ForgetEntity(v->index.base(), false);
				previous = {};
			}
			if (observation_gap || previous.x != v->x_pos || previous.y != v->y_pos) previous.rules.idle = {};
			previous.build_year = v->build_year;
			previous.age = age;
			previous.x = v->x_pos;
			previous.y = v->y_pos;
			const bool ready = available && !v->current_order.IsType(OT_LOADING) && !v->current_order.IsType(OT_GOTO_DEPOT);
			previous.rules.Evaluate({
				ready, v->GetNumManualOrders() > 0, age >= 7,
				Operations::HasPersistentLoss(age, TimerGameEconomy::month, v->GetDisplayProfitLastYear() < 0, v->GetDisplayProfitThisYear() < 0),
				v->age > v->max_age, v->cur_speed == 0 && v->vehicle_flags.Test(VehicleFlag::PathfinderLost),
			}, day, [&](Category category) {
				if (category == Category::Loss && v->orders != nullptr && lines_with_loss.contains(v->orders->index)) return;
				operations.registry.Report({category, v->index.base()}, date);
			});
		}

		for (const Station *st : Station::Iterate()) {
			if (st->owner != _local_company || st->facilities.None()) continue;
			++snapshot.stations;
			auto &previous = operations.stations[st->index];
			if (previous.built != st->build_date || previous.tile != st->xy) {
				operations.registry.ForgetEntity(st->index.base(), true);
				previous = {};
			}
			previous.built = st->build_date;
			previous.tile = st->xy;
			if (observation_gap) previous.rules.backlog = {};
			if (previous.observed_since < 0) previous.observed_since = day;
			const bool established = Operations::IsEstablishedStation(date - st->build_date.base(), day - previous.observed_since);
			const bool served_before = st->last_vehicle_type != VehicleType::Invalid;
			unsigned waiting = 0;
			if (established && served_before) {
				for (const auto &goods : st->goods) {
					if (goods.HasRating()) waiting = std::max(waiting, goods.AvailableCount());
				}
			}
			previous.rules.Evaluate({established, served_before, std::min(st->time_since_load, st->time_since_unload), waiting},
					day, [&](Category category) { operations.registry.Report({category, st->index.base()}, date); });
		}

		std::erase_if(operations.vehicles, [](const auto &item) {
			const auto *v = Vehicle::GetIfValid(item.first);
			return v == nullptr || v->owner != _local_company || !v->IsPrimaryVehicle();
		});
		std::erase_if(operations.stations, [](const auto &item) {
			const auto *st = Station::GetIfValid(item.first);
			return st == nullptr || st->owner != _local_company || st->facilities.None();
		});
		operations.registry.EndSample();
		CountPending();
	}

	SetWindowDirty(WindowClass::OperationsCentre, 0);
	InvalidateWindowData(WindowClass::OperationsAlerts, 0, 0, true);
}

unsigned GetPendingTransportLineAlerts(OrderListID line)
{
	if (operations.company != _local_company) return 0;
	unsigned pending = 0;
	for (const auto &[key, alert] : operations.registry.alerts) {
		if (!alert.IsPending(operations.day)) continue;
		ForEachAlertLine(key, [&](OrderListID candidate) { if (line == candidate) ++pending; });
	}
	return pending;
}

void ShowOperationsCentre()
{
	RefreshOperations();
	AllocateWindowDescFront<OperationsCentreWindow>(centre_desc, 0);
}

void ShowOperationsAlerts()
{
	RefreshOperations();
	AllocateWindowDescFront<OperationsAlertsWindow>(alerts_desc, 0);
}
