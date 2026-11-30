/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file transport_lines.cpp Command and lifecycle tests for persistent shared schedules. */

#include "../stdafx.h"
#include "../3rdparty/catch2/catch.hpp"
#include "../company_base.h"
#include "../company_func.h"
#include "../core/backup_type.hpp"
#include "../order_cmd.h"
#include "../ship.h"
#include "../station_base.h"
#include "../safeguards.h"

namespace {

using Action = TransportLineAction;

struct LineTestGame {
	static Company *NewCompany()
	{
		REQUIRE(Company::CanAllocateItem());
		return Company::Create();
	}

	Company *company = NewCompany();
	AutoRestoreBackup<CompanyID> restore{_current_company, company->index};

	~LineTestGame()
	{
		_vehicle_pool.CleanPool();
		_orderlist_pool.CleanPool();
		_station_pool.CleanPool();
		_company_pool.CleanPool();
	}

	Ship *NewShip() const
	{
		REQUIRE(Ship::CanAllocateItem());
		auto *ship = Ship::Create();
		ship->owner = this->company->index;
		return ship;
	}

	Station *NewDock() const
	{
		REQUIRE(Station::CanAllocateItem());
		auto *station = Station::Create(TileIndex{1});
		station->owner = this->company->index;
		station->facilities.Set(StationFacility::Dock);
		return station;
	}
};

CommandCost Manage(Action action, OrderListID line = OrderListID::Invalid(), VehicleID vehicle = VehicleID::Invalid(),
		uint16_t value = 0, uint16_t extra = 0, const std::string &name = {}, DoCommandFlags flags = DoCommandFlag::Execute)
{
	return CmdManageTransportLine(flags, action, line, vehicle, value, extra, name);
}

} // namespace

TEST_CASE("Transport lines keep one native schedule through assignment, detachment and deletion", "[transport-lines]")
{
	LineTestGame game;
	auto *first = game.NewShip();
	auto *second = game.NewShip();
	const auto id = OrderListID(0);
	const auto invalid = OrderListID::Invalid();
	const auto none = VehicleID::Invalid();

	REQUIRE(Manage(Action::Create, invalid, none, to_underlying(VehicleType::Ship), 0, "Harbour", {}).Succeeded());
	CHECK(OrderList::GetNumItems() == 0);
	REQUIRE(Manage(Action::Create, invalid, none, to_underlying(VehicleType::Ship), 0, "Harbour").Succeeded());
	auto *line = OrderList::Get(id);
	CHECK(line->GetNumVehicles() == 0);
	REQUIRE(Manage(Action::Assign, id, first->index).Succeeded());
	REQUIRE(Manage(Action::Assign, id, second->index).Succeeded());
	CHECK(first->orders == second->orders);
	CHECK(line->GetNumVehicles() == 2);

	REQUIRE(Manage(Action::Detach, id, first->index).Succeeded());
	CHECK(first->orders != line);
	CHECK(second->orders == line);
	REQUIRE(Manage(Action::Detach, id, second->index).Succeeded());
	CHECK(line->GetNumVehicles() == 0);
	CHECK(line->GetFirstSharedVehicle() == nullptr);

	REQUIRE(Manage(Action::Assign, id, first->index).Succeeded());
	REQUIRE(Manage(Action::Assign, id, second->index).Succeeded());
	REQUIRE(Manage(Action::Delete, id).Succeeded());
	CHECK_FALSE(line->IsTransportLine());
	CHECK(first->orders == line);
	CHECK(second->orders == line);
	CHECK(line->GetNumVehicles() == 2);
	CHECK(Manage(Action::Rename, id, none, 0, 0, "Deleted").Failed());
}

TEST_CASE("Transport line editor preserves conditional targets and handles removed destinations", "[transport-lines]")
{
	LineTestGame game;
	auto *first = game.NewDock();
	auto *second = game.NewDock();
	const auto id = OrderListID(0);
	const auto none = VehicleID::Invalid();
	REQUIRE(Manage(Action::Create, OrderListID::Invalid(), none, to_underlying(VehicleType::Ship), 0, "Harbour").Succeeded());
	auto *line = OrderList::Get(id);
	CHECK(Manage(Action::AppendDestination, id, none, StationID::Invalid().base(), OT_GOTO_STATION).Failed());
	CHECK(Manage(Action::AppendDestination, id, none, first->index.base(), OT_GOTO_WAYPOINT).Failed());
	REQUIRE(Manage(Action::AppendDestination, id, none, first->index.base(), OT_GOTO_STATION).Succeeded());
	REQUIRE(Manage(Action::AppendDestination, id, none, second->index.base(), OT_GOTO_STATION).Succeeded());
	Order conditional;
	conditional.MakeConditional(1);
	line->InsertOrderAt(std::move(conditional), 2);

	REQUIRE(Manage(Action::Load, id, none, 0, to_underlying(OrderLoadType::FullLoadAny)).Succeeded());
	CHECK(line->GetOrderAt(0)->GetLoadType() == OrderLoadType::FullLoadAny);
	REQUIRE(Manage(Action::MoveOrder, id, none, 1, 0).Succeeded());
	CHECK(line->GetOrderAt(2)->GetConditionSkipToOrder() == 0);
	REQUIRE(Manage(Action::RemoveOrder, id, none, 1).Succeeded());
	CHECK(line->GetNumOrders() == 2);
	CHECK(line->GetOrderAt(1)->GetConditionSkipToOrder() == 0);
	RemoveOrderFromAllVehicles(OT_GOTO_STATION, second->index);
	CHECK(line->GetOrderAt(0)->IsType(OT_DUMMY));

	auto *other = LineTestGame::NewCompany();
	_current_company = other->index;
	CHECK(Manage(Action::Delete, id).Failed());
	_current_company = game.company->index;
	REQUIRE(Manage(Action::Delete, id).Succeeded());
	CHECK_FALSE(OrderList::IsValidID(id));
}

TEST_CASE("Transport line adoption retains the entire shared vehicle chain", "[transport-lines]")
{
	LineTestGame game;
	auto *first = game.NewShip();
	auto *second = game.NewShip();
	auto *third = game.NewShip();
	REQUIRE(CmdCloneOrder(DoCommandFlag::Execute, CO_SHARE, second->index, first->index).Succeeded());
	const auto id = first->orders->index;
	REQUIRE(Manage(Action::Adopt, OrderListID::Invalid(), first->index, 0, 0, "Adopted").Succeeded());
	CHECK(first->orders->IsTransportLine());
	CHECK(first->orders == second->orders);
	CHECK(first->orders->GetNumVehicles() == 2);

	Order conditional;
	conditional.MakeConditional(0);
	REQUIRE(OrderList::CanAllocateItem());
	third->orders = OrderList::Create(std::move(conditional), third);
	CHECK(Manage(Action::Assign, id, third->index).Failed());
	REQUIRE(Manage(Action::Assign, id, third->index, 1).Succeeded());
	CHECK(third->orders == first->orders);
	DeleteVehicleOrders(first);
	DeleteVehicleOrders(second);
	DeleteVehicleOrders(third);
	CHECK(OrderList::Get(id)->IsTransportLine());
	CHECK(OrderList::Get(id)->GetNumVehicles() == 0);
}
