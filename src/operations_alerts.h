/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ui_theme.h Indexed palette roles for the modern interface. */

/** @file operations_alerts.h Client-side operational alert rules and lifecycle. */

#ifndef OPERATIONS_ALERTS_H
#define OPERATIONS_ALERTS_H

#include <compare>
#include <cstdint>
#include <map>
#include <utility>

namespace Operations {

enum class Category : uint8_t { Unserved, NoOrders, Loss, Age, Idle, Backlog, LineEmpty, LineLoss, End };
enum class Severity : uint8_t { Notice, Warning, Critical, End };

constexpr bool IsStationAlert(Category category)
{
	return category == Category::Unserved || category == Category::Backlog;
}

constexpr bool IsLineAlert(Category category)
{
	return category == Category::LineEmpty || category == Category::LineLoss;
}

constexpr Severity GetSeverity(Category category)
{
	switch (category) {
		case Category::LineEmpty:
		case Category::Age: return Severity::Notice;
		case Category::Idle: return Severity::Critical;
		default: return Severity::Warning;
	}
}

struct Key {
	Category category;
	uint32_t entity;
	auto operator<=>(const Key &) const = default;
};

/** Dates used for durations are economy days, which also advance in wallclock mode. */
inline constexpr int32_t ObservationDays = 30;
inline constexpr unsigned MinimumBacklog = 1000;
inline constexpr unsigned ServiceRatingCycles = 120;
inline constexpr int32_t SnoozeDays = 90;

constexpr bool HasPersistentLoss(int32_t economy_age, unsigned current_month, bool prior_loss, bool current_loss)
{
	return prior_loss && current_loss && economy_age >= 455 && current_month >= 3;
}

constexpr bool IsEstablishedStation(int32_t calendar_age, int32_t observed_age)
{
	return calendar_age >= 90 || observed_age >= 90;
}

struct Evidence {
	int32_t since = -1;

	bool Update(bool present, int32_t day)
	{
		if (!present) {
			this->since = -1;
			return false;
		}
		if (this->since < 0 || this->since > day) this->since = day;
		return day - this->since >= ObservationDays;
	}
};

struct VehicleFacts {
	bool available;
	bool has_orders;
	bool mature;
	bool losses;
	bool past_life;
	bool lost_and_still;
};

struct VehicleRules {
	Evidence idle;

	template <typename Report>
	void Evaluate(const VehicleFacts &facts, int32_t day, Report report)
	{
		const bool can_operate = facts.available && facts.mature;
		if (can_operate && !facts.has_orders) report(Category::NoOrders);
		if (can_operate && facts.has_orders && facts.losses) report(Category::Loss);
		if (can_operate && facts.past_life) report(Category::Age);
		if (this->idle.Update(can_operate && facts.has_orders && facts.lost_and_still, day)) report(Category::Idle);
	}
};

struct StationFacts {
	bool established;
	bool served_before;
	unsigned cycles_since_transfer;
	unsigned rated_waiting;
};

struct StationRules {
	Evidence backlog;

	template <typename Report>
	void Evaluate(const StationFacts &facts, int32_t day, Report report)
	{
		const bool had_service = facts.established && facts.served_before;
		if (had_service && facts.cycles_since_transfer >= ServiceRatingCycles) report(Category::Unserved);
		if (this->backlog.Update(had_service && facts.rated_waiting >= MinimumBacklog, day)) report(Category::Backlog);
	}
};

struct Alert {
	int32_t detected; ///< Calendar day of first observation.
	bool ignored = false;
	int64_t snoozed_until = -1; ///< Economy day at which the alert becomes visible again.
	bool seen = true;

	bool IsPending(int32_t day) const { return !this->ignored && this->snoozed_until <= day; }
};

class Register {
public:
	std::map<Key, Alert> alerts;

	void BeginSample()
	{
		for (auto &[key, alert] : this->alerts) alert.seen = false;
	}

	void Report(Key key, int32_t calendar_day)
	{
		this->alerts.try_emplace(key, Alert{calendar_day}).first->second.seen = true;
	}

	void EndSample()
	{
		std::erase_if(this->alerts, [](const auto &item) { return !item.second.seen; });
	}

	void ForgetEntity(uint32_t entity, bool station)
	{
		for (uint8_t i = 0; i < static_cast<uint8_t>(Category::End); ++i) {
			const auto category = static_cast<Category>(i);
			if (!IsLineAlert(category) && IsStationAlert(category) == station) this->alerts.erase({category, entity});
		}
	}
};

} // namespace Operations

#endif /* OPERATIONS_ALERTS_H */
