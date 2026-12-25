#include "pch.h"
#include "WallDashCoach.h"

#include "imgui.h"

// RenderSettings runs on the render thread, so cvar changes are handed to the
// game thread instead of being made here.

std::string WallDashCoach::GetPluginName()
{
	return "Wall Dash Coach";
}

void WallDashCoach::SetImGuiContext(uintptr_t ctx)
{
	ImGui::SetCurrentContext(reinterpret_cast<ImGuiContext*>(ctx));
}

void WallDashCoach::SettingsCheckbox(const char* label, const std::string& cvarName)
{
	CVarWrapper cvar = cvarManager->getCvar(cvarName);
	if (cvar.IsNull())
		return;

	bool value = cvar.getBoolValue();
	if (ImGui::Checkbox(label, &value))
		gameWrapper->Execute([cvar, value](GameWrapper*) mutable { cvar.setValue(value ? 1 : 0); });
}

void WallDashCoach::SettingsSlider(const char* label, const std::string& cvarName, float min, float max, const char* format)
{
	CVarWrapper cvar = cvarManager->getCvar(cvarName);
	if (cvar.IsNull())
		return;

	float value = cvar.getFloatValue();
	if (ImGui::SliderFloat(label, &value, min, max, format))
		gameWrapper->Execute([cvar, value](GameWrapper*) mutable { cvar.setValue(value); });
}

void WallDashCoach::RenderSettings()
{
	ImGui::TextUnformatted("Wall Dash Coach: measures wall dash attempts in freeplay.");
	ImGui::Separator();

	SettingsCheckbox("Show the overlay (hiding it does not stop tracking or saving attempts)", "walldash_overlay_on");
	SettingsCheckbox("Pause logging (attempts are not saved until you untick this)", "walldash_logging_paused");
	SettingsCheckbox("Split session stats by wall", "walldash_stats_by_wall");
	SettingsCheckbox("Show average speed gain in session stats", "walldash_stats_speed_gain");

	// Saved values can be deliberate even when they match an old default.
	// Recheck each value on the game thread before updating it.
	const walldash::AttemptConfig defaults;
	const struct BandUpdate
	{
		const char* name;
		float oldValue;
		float replacement;
		const char* lower;
		const char* upper;
	} bands[] = {
		{ "walldash_press_yellow_ms_1", 117.f, defaults.pressBands[0].yellowMs, "walldash_press_green_ms_1", nullptr },
		{ "walldash_hold_max_ms", 75.f, defaults.holdMaxMs, "walldash_hold_green_ms", nullptr },
		{ "walldash_flip_yellow_max", 85.f, defaults.flipYellowMax, "walldash_flip_green_max", nullptr },
		{ "walldash_flip_green_max", 70.f, defaults.flipGreenMax, "walldash_flip_green_min", "walldash_flip_yellow_max" },
	};
	auto applied = cvarManager->getCvar("walldash_bands_130_applied");
	if (!applied.IsNull() && !applied.getBoolValue())
	{
		for (const auto& band : bands)
		{
			auto value = cvarManager->getCvar(band.name);
			if (value.IsNull() || value.getFloatValue() != band.oldValue)
				continue;
			ImGui::TextWrapped("Only matching values change. Updates that conflict with your other bands are skipped. Under 1300 uu/s, yellow goes from 117 to 108 ms. Hold goes from 75 to 67 ms. Flip limits go from 70/85 to 80/90 degrees.");
			if (ImGui::Button("Apply updated 1.3 bands"))
				gameWrapper->Execute([manager = cvarManager, applied, bands](GameWrapper*) mutable {
					if (applied.getBoolValue())
						return;
					for (const auto& entry : bands)
					{
						auto current = manager->getCvar(entry.name);
						auto lower = manager->getCvar(entry.lower);
						if (current.IsNull() || lower.IsNull() || current.getFloatValue() != entry.oldValue)
							continue;
						float upper = 200.f;
						if (entry.upper)
						{
							auto limit = manager->getCvar(entry.upper);
							if (limit.IsNull())
								continue;
							upper = limit.getFloatValue();
						}
						if (walldash::CanUpdateBand(current.getFloatValue(), entry.oldValue, entry.replacement, lower.getFloatValue(), upper))
							current.setValue(entry.replacement);
						else
							LOG("Wall Dash Coach: kept {} to avoid conflicting bands.", entry.name);
					}
					applied.setValue(1);
				});
			break;
		}
	}

	if (ImGui::CollapsingHeader("Overlay panels"))
	{
		for (const OverlayPanel& panel : overlay.Panels())
		{
			ImGui::PushID(panel.id.c_str());
			if (ImGui::TreeNode(panel.label.c_str()))
			{
				const std::string prefix = "walldash_panel_" + panel.id;
				SettingsCheckbox("Show", prefix + "_on");
				SettingsSlider("Horizontal position", prefix + "_x", 0.f, 1.f, "%.3f");
				SettingsSlider("Vertical position", prefix + "_y", 0.f, 1.f, "%.3f");
				SettingsSlider("Size", prefix + "_size", 0.25f, 3.f, "%.2f");
				ImGui::TreePop();
			}
			ImGui::PopID();
		}
	}

	if (ImGui::CollapsingHeader("Chain dashes"))
	{
		ImGui::TextUnformatted("Chain dashes are always logged. This shows the chain counter and speed lost between dashes on the overlay.");
		SettingsCheckbox("Show chain dashes", "walldash_chains_on");
		SettingsSlider("Longest gap from reattaching to the next jump (s)", "walldash_chain_gap_s", 0.1f, 3.f, "%.2f");
	}

	if (ImGui::CollapsingHeader("Fast dashes"))
	{
		ImGui::TextUnformatted("A dash is fast when its speed along the wall at the first press is above this.");
		SettingsSlider("Fast above (uu/s)", "walldash_fast_speed", 0.f, 2300.f, "%.0f");

		CVarWrapper mode = cvarManager->getCvar("walldash_fast_stats_mode");
		if (!mode.IsNull())
		{
			ImGui::TextUnformatted("In the session stats:");
			const int current = mode.getIntValue();
			static const char* const labels[] = { "Include", "Show separately", "Leave out" };
			for (int i = 0; i < 3; i++)
			{
				if (i > 0)
					ImGui::SameLine();
				if (ImGui::RadioButton(labels[i], current == i))
					gameWrapper->Execute([mode, i](GameWrapper*) mutable { mode.setValue(i); });
			}
		}
		SettingsCheckbox("Leave fast dashes out of the attempt CSV", "walldash_fast_skip_csv");
	}

	if (ImGui::CollapsingHeader("Press to press bands"))
	{
		ImGui::TextUnformatted("Times are in game time. The defaults come from one player's data, so tighten them as you improve.");
		SettingsSlider("Too early below (ms)", "walldash_press_early_ms", 0.f, 150.f, "%.0f");

		static const char* const speedLabels[walldash::kPressBandCount] = {
			"Under 1300 uu/s", "1300 to 1500 uu/s", "1500 to 1700 uu/s", "1700 to 1900 uu/s", "1900 uu/s and up"
		};
		for (int i = 0; i < walldash::kPressBandCount; i++)
		{
			const std::string row = std::to_string(i + 1);
			ImGui::PushID(i);
			ImGui::TextUnformatted(speedLabels[i]);
			SettingsSlider("Green up to (ms)", "walldash_press_green_ms_" + row, 0.f, 200.f, "%.0f");
			SettingsSlider("Yellow up to, then too late (ms)", "walldash_press_yellow_ms_" + row, 0.f, 200.f, "%.0f");
			ImGui::PopID();
		}
	}

	if (ImGui::CollapsingHeader("Flip angle bands"))
	{
		ImGui::TextUnformatted("Degrees from straight ahead, toward the ceiling. The defaults come from one player's data.");
		SettingsSlider("Too forward below", "walldash_flip_yellow_min", 0.f, 90.f, "%.0f");
		SettingsSlider("Green from", "walldash_flip_green_min", 0.f, 90.f, "%.0f");
		SettingsSlider("Green up to", "walldash_flip_green_max", 0.f, 90.f, "%.0f");
		SettingsSlider("Too sideways above", "walldash_flip_yellow_max", 0.f, 120.f, "%.0f");
	}

	if (ImGui::CollapsingHeader("Didn't stick"))
	{
		SettingsSlider("Flag speeds below (uu/s)", "walldash_slow_speed", 0.f, 2300.f, "%.0f");
		SettingsSlider("Flag upward travel above (degrees)", "walldash_upward_angle", 0.f, 90.f, "%.0f");
	}

	if (ImGui::CollapsingHeader("Speed gain"))
	{
		ImGui::TextUnformatted("At 0, only a speed loss is red. Raise it to also mark small gains in red.");
		SettingsSlider("Red below (uu/s)", "walldash_speed_red_below", 0.f, 600.f, "%.0f");
	}

	if (ImGui::CollapsingHeader("Advanced"))
	{
		if (ImGui::TreeNode("Make and miss rules"))
		{
			SettingsSlider("Attempt timeout (s)", "walldash_timeout_s", 0.25f, 3.f, "%.2f");
			SettingsSlider("Ticks after first touch to reach the wheel count", "walldash_make_window_ticks", 1.f, 120.f, "%.0f");
			SettingsSlider("Wheels on the wall for a make", "walldash_make_min_wheels", 1.f, 4.f, "%.0f");
			SettingsSlider("How upright for a make", "walldash_upright_dot", 0.f, 1.f, "%.2f");
			SettingsSlider("Peak speed window after reattaching (s)", "walldash_speed_window_s", 0.f, 1.f, "%.2f");
			SettingsSlider("Jump presses that count as spam", "walldash_spam_presses", 2.f, 12.f, "%.0f");
			ImGui::TreePop();
		}

		if (ImGui::TreeNode("Hold bands"))
		{
			SettingsSlider("Green up to (ms)", "walldash_hold_green_ms", 0.f, 200.f, "%.0f");
			SettingsSlider("Yellow up to, then held too long (ms, 0 turns the miss reason off)", "walldash_hold_max_ms", 0.f, 200.f, "%.0f");
			ImGui::TreePop();
		}

		if (ImGui::TreeNode("Chain data collection"))
		{
			ImGui::TextUnformatted("Counts follow-up dashes across sessions, from your saved attempt files.");
			SettingsCheckbox("Show chain sample counter", "walldash_sample_counter_on");
			SettingsSlider("Target per wall", "walldash_sample_target", 1.f, 2000.f, "%.0f");
			ImGui::TreePop();
		}

		if (ImGui::TreeNode("Surface detection"))
		{
			SettingsSlider("Curve above this normal height", "walldash_curve_up_z", 0.f, 1.f, "%.2f");
			SettingsSlider("Flat wall at or above this axis match", "walldash_corner_axis", 0.5f, 1.f, "%.3f");
			SettingsSlider("Floor at or above this car up height", "walldash_floor_up_z", 0.5f, 1.f, "%.2f");
			SettingsSlider("Ceiling at or below this car up height", "walldash_ceiling_up_z", -1.f, 0.f, "%.2f");
			SettingsSlider("Floor touch below this height", "walldash_floor_height", 0.f, 200.f, "%.0f");
			SettingsSlider("Flip angle undefined below this right vector height", "walldash_angle_min_right_z", 0.f, 1.f, "%.2f");
			ImGui::TreePop();
		}

		if (ImGui::TreeNode("Logging"))
		{
			SettingsCheckbox("Write the attempt CSV", "walldash_attempt_log");
			SettingsCheckbox("Print each attempt to the console", "walldash_console_log");
			SettingsCheckbox("Write the per-tick debug log", "walldash_debug_log");
			ImGui::TreePop();
		}
	}

	ImGui::Separator();
	if (ImGui::Button("Reset session stats"))
		gameWrapper->Execute([this](GameWrapper*) { ResetSessionStats(); });
	ImGui::SameLine();
	if (ImGui::Button("Reset all settings to defaults"))
		gameWrapper->Execute([this](GameWrapper*) { ResetSettingsToDefaults(); });
}
