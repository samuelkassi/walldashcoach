// Built into ReplayLogs so comparisons run the same diagnosis as the plugin.
// ReplayLogs --compare <attempt CSV or folder> [--flat]
#include "core/AttemptCsv.h"
#include "core/AttemptTracker.h"

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>

using namespace walldash;
namespace fs = std::filesystem;

namespace
{
	struct Counts
	{
		std::map<Diagnosis, int> byReason;
		int unexplained = 0;

		Diagnosis Add(AttemptResult& a, const AttemptConfig& config)
		{
			Diagnose(a, config);
			++byReason[a.diagnosis];
			if (a.diagnosis == Diagnosis::Scraped && a.missFactors.empty())
				++unexplained;
			return a.diagnosis;
		}
	};

	// Measurements in historical files have already been rounded. Use ticks
	// for timings and keep the original make/miss flag throughout.
	AttemptResult ReadAttempt(const std::map<std::string, size_t>& columns, const std::vector<std::string>& fields)
	{
		auto field = [&](const char* key) -> const std::string& { return fields.at(columns.at(key)); };
		auto ticks = [&](const char* key) { return field(key).empty() ? -1 : std::stoi(field(key)); };
		auto number = [&](const char* key) { return field(key).empty() ? kNotMeasured : std::stof(field(key)); };
		AttemptResult a;
		if (field("result") != "make" && field("result") != "miss")
			throw std::invalid_argument("result");
		a.make = field("result") == "make";
		a.notFullyOnWall = field("not_fully_on_wall") == "1";
		const auto& second = field("second_press_result");
		if (second == "dodge") a.secondPress = SecondPress::Dodge;
		else if (second == "double_jump") a.secondPress = SecondPress::DoubleJump;
		else if (second != "none") throw std::invalid_argument("second_press_result");
		if (columns.contains("wheels_at_second_press"))
			a.wheelsAtSecondPress = ticks("wheels_at_second_press");
		else if (field("diagnosis") == "too_early")
			a.wheelsAtSecondPress = 1; // Earliest files only recorded the reason.
		a.holdTicks = ticks("hold_ticks");
		a.pressToPressTicks = ticks("press_to_press_ticks");
		a.firstTouchTicks = ticks("first_touch_ticks");
		a.reattachTicks = ticks("reattach_ticks");
		a.maxWheels = std::stoi(field("max_wheels"));
		a.flipAngleUndefined = field("flip_angle_undefined") == "1";
		a.flipAngleDeg = number("flip_angle_deg");
		a.travelAngleDeg = number("travel_angle_deg");
		a.speedFirstPress = number("speed_first_press");
		return a;
	}
}

int CompareDiagnoses(const fs::path& path, bool flat)
try
{
	AttemptConfig current;
	AttemptConfig old = current;
	old.pressBands[0].yellowMs = 117;
	old.holdMaxMs = 75;
	old.flipGreenMax = 70;
	old.flipYellowMax = 85;
	Counts before, after;
	std::map<std::pair<Diagnosis, Diagnosis>, int> changes;
	std::vector<fs::path> files;
	if (fs::is_directory(path))
	{
		for (const auto& entry : fs::directory_iterator(path))
			if (entry.is_regular_file() && entry.path().filename().string().starts_with("attempts_") && entry.path().extension() == ".csv")
				files.push_back(entry.path());
	}
	else
		files.push_back(path);

	int rows = 0, skipped = 0;
	for (const auto& file : files)
	{
		std::ifstream in(file);
		std::string line;
		if (!std::getline(in, line))
			throw std::runtime_error("Cannot read " + file.string());
		const auto header = SplitCsvLine(line);
		std::map<std::string, size_t> columns;
		for (size_t i = 0; i < header.size(); ++i)
			columns[header[i]] = i;
		while (std::getline(in, line))
		{
			try
			{
				const auto fields = SplitCsvLine(line);
				if (fields.size() != header.size())
					throw std::invalid_argument("column count");
				auto a = ReadAttempt(columns, fields);
				if (flat)
				{
					const auto& surface = fields.at(columns.at("surface"));
					if ((surface != "side_wall" && surface != "back_wall") || a.secondPress != SecondPress::Dodge
						|| fields.at(columns.at("spam_input")) != "0" || std::stof(fields.at(columns.at("game_speed"))) != 1.f
						|| std::stof(fields.at(columns.at("air_roll_fraction"))) != 0.f)
						continue;
				}
				const auto from = before.Add(a, old);
				const auto to = after.Add(a, current);
				if (from != to)
					++changes[{ from, to }];
				++rows;
			}
			catch (const std::logic_error&) { ++skipped; }
		}
	}

	std::cout << files.size() << " files, " << rows << " attempts, " << skipped << " unreadable rows\n";
	auto print = [](const char* name, int a, int b) {
		std::cout << std::left << std::setw(24) << name << std::right << std::setw(9) << a << std::setw(9) << b << '\n';
	};
	std::cout << "Diagnosis                     Old      New\n";
	for (const auto& [reason, count] : after.byReason)
		before.byReason.try_emplace(reason, 0);
	for (const auto& [reason, count] : before.byReason)
		print(reason == Diagnosis::None ? "make" : ToString(reason), count, after.byReason[reason]);
	print("scraped with no factor", before.unexplained, after.unexplained);
	std::cout << "Changed diagnoses\n";
	for (const auto& [pair, count] : changes)
		std::cout << ToString(pair.first) << " -> " << ToString(pair.second) << "  " << count << '\n';
	return rows && !skipped ? 0 : 1;
}
catch (const std::exception& e)
{
	std::cerr << e.what() << '\n';
	return 1;
}
