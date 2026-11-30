/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ui_theme.h Indexed palette roles for the modern interface. */

#include "../stdafx.h"
#include "../3rdparty/catch2/catch.hpp"
#include "../operations_alerts.h"

TEST_CASE("Operations detect actionable vehicle issues")
{
	using namespace Operations;
	VehicleRules rules;
	std::vector<Category> categories;
	auto report = [&](Category category) { categories.push_back(category); };

	rules.Evaluate({true, false, true, false, true, false}, 20, report);
	CHECK(categories == std::vector{Category::NoOrders, Category::Age});
	categories.clear();
	rules.Evaluate({true, true, true, true, false, false}, 20, report);
	CHECK(categories == std::vector{Category::Loss});

	categories.clear();
	rules.Evaluate({false, false, true, true, true, true}, 21, report);
	rules.Evaluate({true, false, false, true, true, true}, 60, report);
	CHECK(categories.empty());
}

TEST_CASE("Operations require continuous evidence of a lost stationary vehicle")
{
	using namespace Operations;
	VehicleRules rules;
	std::vector<Category> categories;
	auto report = [&](Category category) { categories.push_back(category); };
	const VehicleFacts lost{true, true, true, false, false, true};

	rules.Evaluate(lost, 100, report);
	rules.Evaluate(lost, 129, report);
	CHECK(categories.empty());
	rules.Evaluate({false, true, true, false, false, true}, 130, report);
	rules.Evaluate(lost, 131, report);
	rules.Evaluate(lost, 160, report);
	CHECK(categories.empty());
	rules.Evaluate(lost, 161, report);
	CHECK(categories == std::vector{Category::Idle});
}

TEST_CASE("Operations exclude new and unserved-by-design stations")
{
	using namespace Operations;
	StationRules rules;
	std::vector<Category> categories;
	auto report = [&](Category category) { categories.push_back(category); };

	rules.Evaluate({false, true, 255, 2000}, 0, report);
	rules.Evaluate({true, false, 255, 2000}, 40, report);
	CHECK(categories.empty());

	rules.Evaluate({true, true, 119, 1500}, 41, report);
	CHECK(categories.empty());
	rules.Evaluate({true, true, 120, 1500}, 71, report);
	CHECK(categories == std::vector{Category::Unserved, Category::Backlog});
	categories.clear();
	rules.Evaluate({true, true, 0, 999}, 72, report);
	CHECK(categories.empty());
}

TEST_CASE("Operations deduplicate, suppress and remove resolved alerts")
{
	using namespace Operations;
	const Key key{Category::NoOrders, 8};
	Register registry;
	registry.BeginSample();
	registry.Report(key, 100);
	registry.Report(key, 101);
	registry.EndSample();
	REQUIRE(registry.alerts.size() == 1);
	CHECK(registry.alerts.at(key).detected == 100);

	registry.alerts.at(key).snoozed_until = 20 + SnoozeDays;
	CHECK_FALSE(registry.alerts.at(key).IsPending(109));
	CHECK(registry.alerts.at(key).IsPending(110));
	registry.alerts.at(key).ignored = true;
	registry.BeginSample();
	registry.Report(key, 150);
	registry.EndSample();
	CHECK_FALSE(registry.alerts.at(key).IsPending(150));

	registry.BeginSample();
	registry.EndSample();
	CHECK(registry.alerts.empty());
	registry.BeginSample();
	registry.Report(key, 160);
	registry.EndSample();
	CHECK(registry.alerts.at(key).IsPending(160));
	CHECK(registry.alerts.at(key).detected == 160);
	registry.ForgetEntity(8, false);
	CHECK(registry.alerts.empty());
}

TEST_CASE("Operations guard financial and station-age thresholds")
{
	using namespace Operations;
	CHECK_FALSE(HasPersistentLoss(455, 2, true, true));
	CHECK_FALSE(HasPersistentLoss(454, 3, true, true));
	CHECK_FALSE(HasPersistentLoss(455, 3, false, true));
	CHECK_FALSE(HasPersistentLoss(455, 3, true, false));
	CHECK(HasPersistentLoss(455, 3, true, true));
	CHECK_FALSE(IsEstablishedStation(89, 89));
	CHECK(IsEstablishedStation(90, 0));
	CHECK(IsEstablishedStation(0, 90));
}

TEST_CASE("Operational line alerts keep their own entity identity", "[operations]")
{
	Operations::Register alerts;
	using Operations::Category;
	alerts.Report({Category::NoOrders, 7}, 10);
	alerts.Report({Category::LineEmpty, 7}, 10);
	alerts.Report({Category::LineLoss, 8}, 10);
	alerts.ForgetEntity(7, false);
	CHECK_FALSE(alerts.alerts.contains({Category::NoOrders, 7}));
	CHECK(alerts.alerts.contains({Category::LineEmpty, 7}));

	alerts.BeginSample();
	alerts.Report({Category::LineLoss, 8}, 19);
	alerts.EndSample();
	CHECK_FALSE(alerts.alerts.contains({Category::LineEmpty, 7}));
	CHECK(alerts.alerts.at({Category::LineLoss, 8}).detected == 10);
}
