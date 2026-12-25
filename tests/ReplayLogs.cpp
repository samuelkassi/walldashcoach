// Runs recorded debug logs through the attempt logic without the game.
//
//   ReplayLogs <debug_ticks.csv> [--speed 0.5] [--out attempts.csv] [--expect-left 6/12] [--expect-right 10/10]
//              [--expect-diagnosis too_early=1]
//   ReplayLogs --test-logger
//   ReplayLogs --test-factors
//   ReplayLogs --compare <attempt CSV or folder> [--flat]
//
// With --expect-*, exits non-zero when the counts differ, so it works as a test.
// --test-logger checks the attempt CSV and debug log writing in a temp folder.

#include "core/AttemptCsv.h"
#include "core/AttemptLogger.h"
#include "core/AttemptTracker.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace walldash;

int CompareDiagnoses(const std::filesystem::path& path, bool flat);

namespace
{
	std::vector<std::string> SplitCommas(const std::string& line)
	{
		std::vector<std::string> fields;
		std::string field;
		std::istringstream stream(line);
		while (std::getline(stream, field, ','))
			fields.push_back(field);
		return fields;
	}

	class Row
	{
	public:
		Row(const std::map<std::string, size_t>& columns, std::vector<std::string> fields)
			: columns(columns), fields(std::move(fields))
		{
		}

		float Float(const std::string& name) const { return std::stof(fields.at(columns.at(name))); }
		int Int(const std::string& name) const { return std::stoi(fields.at(columns.at(name))); }
		const std::string& Text(const std::string& name) const { return fields.at(columns.at(name)); }
		Vec3 Vector(const std::string& prefix) const { return { Float(prefix + "_x"), Float(prefix + "_y"), Float(prefix + "_z") }; }

	private:
		const std::map<std::string, size_t>& columns;
		std::vector<std::string> fields;
	};

	TickSample ToSample(const Row& row, float gameSpeed)
	{
		TickSample s;
		s.frame = row.Int("physics_frame");
		s.gameSpeed = gameSpeed;
		s.throttle = row.Float("throttle");
		s.pitch = row.Float("pitch");
		s.yaw = row.Float("yaw");
		s.roll = row.Float("roll");
		s.powerslide = row.Int("handbrake") != 0;
		s.boost = row.Int("holding_boost") != 0 || row.Int("activate_boost") != 0;
		s.pos = row.Vector("pos");
		s.vel = row.Vector("vel");
		s.right = row.Vector("right");
		s.up = row.Vector("up");
		s.wheelContacts = row.Int("num_wheel_world_contacts");
		s.isOnWall = row.Int("is_on_wall") != 0;
		s.dodgeDir = row.Vector("dodge_dir");
		s.dodgeDeadzone = row.Float("gamepad_dodge_threshold");
		s.controllerDeadzone = row.Float("gamepad_controller_deadzone");
		return s;
	}

	bool CheckExpected(const char* side, const std::string& expected, int makes, int attempts)
	{
		if (expected.empty())
			return true;
		const std::string actual = std::to_string(makes) + "/" + std::to_string(attempts);
		const bool ok = actual == expected;
		std::cout << (ok ? "PASS " : "FAIL ") << side << " wall: expected " << expected << ", got " << actual << "\n";
		return ok;
	}

	bool Check(const char* what, bool ok)
	{
		std::cout << (ok ? "PASS " : "FAIL ") << what << "\n";
		return ok;
	}

	int TestFactors()
	{
		AttemptConfig config;
		AttemptResult a;
		a.secondPress = SecondPress::Dodge;
		a.firstTouchTicks = 3;
		a.maxWheels = 2;
		a.speedFirstPress = 1450;
		a.travelAngleDeg = 15;
		a.flipAngleDeg = 50;
		a.pressToPressTicks = 13;
		a.holdTicks = 6;
		bool ok = true;
		auto expect = [&](const char* label, const std::string& factors, Diagnosis diagnosis = Diagnosis::Scraped) {
			Diagnose(a, config);
			const auto row = SplitCsvLine(AttemptCsvRow(a, "t", "s", 1));
			ok &= Check(label, a.diagnosis == diagnosis && a.missFactors == factors
				&& row.size() == SplitCsvLine(AttemptCsvHeader()).size() && row.back() == factors);
		};
		ok &= Check("bands: protect custom neighbours", !CanUpdateBand(75, 75, 67, 70, 200)
			&& !CanUpdateBand(70, 70, 80, 50, 75) && !CanUpdateBand(117, 117, 108, 110, 200));
		ok &= Check("bands: migrate only defaults", CanUpdateBand(117, 117, 108, 108, 200)
			&& !CanUpdateBand(116, 117, 108, 100, 200));
		ok &= Check("bounded sectors", FlipSectorSegments(50, 80) == 10 && FlipSectorSegments(0, 120) == 40
			&& FlipSectorSegments(0, 1e9f) == 0 && FlipSectorSegments(kNotMeasured, 90) == 0);
		ok &= Check("disabled hold has no red zone", HoldRedStart(config) == 67.5f
			&& HoldRedStart(AttemptConfig{ .holdMaxMs = 0.f }) > 1000.f);
		ok &= Check("CSV ends with miss_factors", AttemptCsvHeader().ends_with(",stick_path,miss_factors"));
		expect("all on green limits including 108.33 ms", "");
		ok &= Check("plain message", a.diagnosisText == "Didn't stick (2 wheels), no single cause");
		a.flipAngleDeg = 80;
		expect("upper green limit", "");
		a.flipAngleDeg = 45;
		expect("low flip at yellow limit", "flip");
		a.flipAngleDeg = 90;
		expect("high flip at yellow limit", "flip");
		a.flipAngleUndefined = true;
		expect("ignore undefined flip", "");
		a.flipAngleUndefined = false;
		a.flipAngleDeg = 60;
		a.speedFirstPress = 1300;
		expect("slow only", "speed");
		a.speedFirstPress = 1780;
		a.travelAngleDeg = 25;
		expect("upward only", "upward");
		a.travelAngleDeg = 0;
		a.holdTicks = 8;
		expect("hold at yellow limit", "hold");
		a.holdTicks = 6;
		a.pressToPressTicks = 15;
		expect("press at yellow limit", "press");
		ok &= Check("speed-specific target", a.diagnosisText.find("117 ms") != std::string::npos);
		a.holdTicks = 8;
		a.flipAngleDeg = 90;
		expect("three tied, keep first two", "press;hold");
		a.pressToPressTicks = 14;
		a.holdTicks = 7;
		a.travelAngleDeg = 25;
		expect("rank three different scores", "flip;upward");
		config.holdMaxMs = 0;
		config.upwardAngle = 25;
		expect("disabled hold and configured upward threshold", "flip");
		a.speedFirstPress = 1200;
		expect("late beats scrape", "", Diagnosis::TooLate);
		a.pressToPressTicks = 13;
		a.holdTicks = 9;
		config.holdMaxMs = 67;
		expect("long hold beats scrape", "", Diagnosis::HeldTooLong);
		a.flipAngleDeg = 91;
		expect("bad angle beats hold", "", Diagnosis::BadFlipAngle);
		a.make = true;
		expect("make unchanged", "", Diagnosis::None);
		return ok ? 0 : 1;
	}

	std::vector<std::string> ReadLines(const std::filesystem::path& path)
	{
		std::vector<std::string> lines;
		std::ifstream in(path);
		for (std::string line; std::getline(in, line);)
			lines.push_back(line);
		return lines;
	}

	// Checks the attempt CSV and debug log writing, and the save decision, in a
	// scratch folder under the system temp folder.
	int TestLogger()
	{
		namespace fs = std::filesystem;
		const fs::path folder = fs::temp_directory_path() / "walldashcoach_logger_test";
		std::error_code error;
		fs::remove_all(folder, error);

		std::vector<std::string> messages;
		AttemptLogger logger;
		logger.Init(folder, [&](const std::string& m) { messages.push_back(m); });

		bool ok = true;
		const std::string header = AttemptCsvHeader();
		AttemptResult attempt;

		// A new file gets the header, and later rows go under it.
		ok &= Check("logger: first write succeeds", logger.WriteAttempt(attempt, "2026-01-01", "t1", "s", 1));
		ok &= Check("logger: second write succeeds", logger.WriteAttempt(attempt, "2026-01-01", "t2", "s", 2));
		const fs::path first = folder / "attempts_2026-01-01.csv";
		const std::vector<std::string> firstLines = ReadLines(first);
		ok &= Check("logger: file named by date", logger.AttemptFile() == first);
		ok &= Check("logger: header plus 2 rows", firstLines.size() == 3 && firstLines[0] == header);
		ok &= Check("logger: rows in order", firstLines.size() == 3 && firstLines[1].starts_with("t1,s,1,") && firstLines[2].starts_with("t2,s,2,"));

		// A file with other columns is left alone, and rows go to the next suffix.
		const std::string oldHeader = "timestamp,session_id,old_column";
		{
			std::ofstream old(folder / "attempts_2026-01-02.csv");
			old << oldHeader << "\nx,y,z\n";
		}
		ok &= Check("logger: write after a date change succeeds", logger.WriteAttempt(attempt, "2026-01-02", "t3", "s", 3));
		const std::vector<std::string> oldLines = ReadLines(folder / "attempts_2026-01-02.csv");
		const std::vector<std::string> newLines = ReadLines(folder / "attempts_2026-01-02_2.csv");
		ok &= Check("logger: file with other columns untouched", oldLines.size() == 2 && oldLines[0] == oldHeader);
		ok &= Check("logger: row goes to the _2 file", logger.AttemptFile() == folder / "attempts_2026-01-02_2.csv"
			&& newLines.size() == 2 && newLines[0] == header && newLines[1].starts_with("t3,s,3,"));

		// The debug log.
		ok &= Check("logger: debug log opens", logger.OpenDebugLog("debug_test.csv", "kind,value") && logger.DebugLogOpen());
		logger.WriteDebugRow("tick,1\n", 0.f);
		logger.WriteDebugRow("tick,2\n", 0.5f);
		logger.CloseDebugLog();
		const std::vector<std::string> debugLines = ReadLines(folder / "debug_test.csv");
		ok &= Check("logger: debug log closed", !logger.DebugLogOpen());
		ok &= Check("logger: debug log header plus 2 rows", logger.DebugRowsWritten() == 2
			&& debugLines.size() == 3 && debugLines[0] == "kind,value" && debugLines[2] == "tick,2");
		ok &= Check("logger: open and close reported", messages.size() == 2);

		// The save decision.
		const auto exported = [](const std::string& header, const std::string& row) {
			std::istringstream in(header + "\n" + row + "\n");
			std::ostringstream out;
			std::map<std::string, int> sessions;
			AnonymizeAttemptCsv(in, out, sessions);
			return out.str();
		};
		for (const std::string& h : {"timestamp,session_id,result", "\xEF\xBB\xBFtimestamp,session_id,result", "\"timestamp\",\"session_id\",\"result\""})
			ok &= Check("share: remove identifiers", exported(h, "private,secret,make") == "session,result\n1,make\n");
		for (const std::string& h : {"timestamp,result", "session_id,result", "timestamp,session_id,timestamp", "timestamp,session_id,session_id", "timestamp;session_id;result"})
			ok &= Check("share: reject ambiguous header", exported(h, "private,secret,make").empty());

		ok &= Check("share: preserve quoted details and factor order",
			exported("session_id,diagnosis_text,timestamp,miss_factors", "secret,\"one, two\",private,press;hold")
				== "session,diagnosis_text,miss_factors\n1,\"one, two\",press;hold\n");
		const auto damaged = logger.AttemptFile();
		std::ofstream(damaged, std::ios::app) << "partial";
		ok &= Check("logger: interrupted file preserved", logger.WriteAttempt(attempt, "2026-01-02", "t4", "s", 4)
			&& logger.AttemptFile() != damaged && ReadLines(damaged).back() == "partial");
		const auto replaced = logger.AttemptFile();
		std::ofstream(replaced) << "different\n";
		ok &= Check("logger: recheck replaced header", logger.WriteAttempt(attempt, "2026-01-02", "t5", "s", 5)
			&& logger.AttemptFile() != replaced && ReadLines(replaced).size() == 1);
		const auto readOnly = logger.AttemptFile();
		fs::permissions(readOnly, fs::perms::owner_read, fs::perm_options::replace);
		ok &= Check("logger: report failed append", !logger.WriteAttempt(attempt, "2026-01-02", "t6", "s", 6)
			&& ReadLines(readOnly).size() == 2 && messages.size() == 3);
		fs::permissions(readOnly, fs::perms::owner_write, fs::perm_options::add);
		AttemptLogger unicode;
		unicode.Init(folder / L"\u65e5\u672c", {});
		ok &= Check("logger: Unicode paths", unicode.WriteAttempt(attempt, "2026-01-03", "t", "s", 1)
			&& DisplayPath(unicode.AttemptFile()).find("\xE6\x97\xA5") != std::string::npos);
		AttemptLogger blocked;
		blocked.Init(first, {});
		ok &= Check("logger: blocked folder", !blocked.WriteAttempt(attempt, "2026-01-03", "t", "s", 1));

		SaveSettings save;
		AttemptResult fast;
		fast.speedFirstPress = 2200.f;
		ok &= Check("save: default settings save", ShouldSaveAttempt(save, attempt));
		ok &= Check("save: attempt log off does not save", !ShouldSaveAttempt({ .attemptLog = false }, attempt));
		ok &= Check("save: paused does not save", !ShouldSaveAttempt({ .paused = true }, attempt));
		ok &= Check("save: fast dash saved unless skipped", ShouldSaveAttempt(save, fast) && !ShouldSaveAttempt({ .skipFast = true }, fast));
		// The overlay is not part of SaveSettings at all, so hiding it cannot stop saving.

		fs::remove_all(folder, error);
		std::cout << (ok ? "Logger checks passed\n" : "Logger checks FAILED\n");
		return ok ? 0 : 1;
	}
}

int main(int argc, char** argv)
{
	if (argc == 2 && std::string(argv[1]) == "--test-factors")
		return TestFactors();
	if ((argc == 3 || (argc == 4 && std::string(argv[3]) == "--flat")) && std::string(argv[1]) == "--compare")
		return CompareDiagnoses(argv[2], argc == 4);
	if (argc == 2 && std::string(argv[1]) == "--test-logger")
		return TestLogger();

	if (argc == 4 && std::string(argv[1]) == "--anonymize")
	{
		std::ifstream in(argv[2]);
		std::error_code error;
		if (!in || std::filesystem::equivalent(argv[2], argv[3], error))
			return 1;
		std::ofstream out(argv[3], std::ios::trunc);
		std::map<std::string, int> sessions;
		const int rows = AnonymizeAttemptCsv(in, out, sessions);
		out.close();
		if (rows < 0 || !out)
			return 1;
		std::cout << rows << " rows, " << sessions.size() << " sessions\n";
		return 0;
	}

	if (argc == 3 && std::string(argv[1]) == "--count-chain-sample")
	{
		std::ifstream in(argv[2]);
		ChainSampleCounts counts;
		AddChainSampleFromCsv(in, counts);
		std::cout << "left " << counts.left << " right " << counts.right << "\n";
		return 0;
	}

	if (argc < 2)
	{
		std::cerr << "Usage: ReplayLogs <debug_ticks.csv> [--speed 0.5] [--out attempts.csv] [--expect-left 6/12] [--expect-right 10/10]\n";
		return 2;
	}

	float gameSpeed = 1.f;
	std::string outPath;
	std::string expectLeft;
	std::string expectRight;
	std::vector<std::string> expectDiagnoses;
	for (int i = 2; i + 1 < argc; i += 2)
	{
		const std::string flag = argv[i];
		if (flag == "--speed") gameSpeed = std::stof(argv[i + 1]);
		else if (flag == "--out") outPath = argv[i + 1];
		else if (flag == "--expect-left") expectLeft = argv[i + 1];
		else if (flag == "--expect-right") expectRight = argv[i + 1];
		else if (flag == "--expect-diagnosis") expectDiagnoses.push_back(argv[i + 1]);
		else
		{
			std::cerr << "Unknown option: " << flag << "\n";
			return 2;
		}
	}

	std::ifstream log(argv[1]);
	if (!log)
	{
		std::cerr << "Could not open " << argv[1] << "\n";
		return 2;
	}

	std::ofstream out;
	if (!outPath.empty())
	{
		out.open(outPath, std::ios::trunc);
		out << AttemptCsvHeader() << "\n";
	}

	SessionStats stats;
	int makes[2] = { 0, 0 };
	int attempts[2] = { 0, 0 };
	int attemptId = 0;
	std::map<std::string, int> diagnosisCounts;
	int bestChain = 0;
	ChainSampleCounts liveSample;

	AttemptTracker tracker([&](const AttemptResult& a)
		{
			attemptId++;
			diagnosisCounts[ToString(a.diagnosis)]++;
			const int side = a.wallSide == WallSide::Right ? 1 : 0;
			if (!a.spamInput)
			{
				attempts[side]++;
				if (a.make) makes[side]++;
			}
			stats.Add(a);

			bestChain = std::max(bestChain, a.make ? a.chainIndex : a.chainIndex - 1);
			if (CountsTowardChainSample(a))
				(a.wallSide == WallSide::Right ? liveSample.right : liveSample.left)++;

			char line[256];
			std::snprintf(line, sizeof(line), "%3d chain %3d.%-2d lost %6.1f %-5s %-9s %-4s p2p %3d ticks  flip %6.1f  %s", attemptId, a.chainId, a.chainIndex, a.speedLostSinceLast,
				ToString(a.wallSide), ToString(a.surface), a.make ? "MAKE" : "miss", a.pressToPressTicks, a.flipAngleDeg, a.make ? "" : a.diagnosisText.c_str());
			std::cout << line << "\n";
			if (out.is_open())
				out << AttemptCsvRow(a, "replay", "replay", attemptId) << "\n";
		});

	std::string line;
	std::getline(log, line);
	std::map<std::string, size_t> columns;
	{
		const std::vector<std::string> names = SplitCommas(line);
		for (size_t i = 0; i < names.size(); i++)
			columns[names[i]] = i;
	}

	while (std::getline(log, line))
	{
		std::vector<std::string> fields = SplitCommas(line);
		if (fields.size() != columns.size())
			continue; // The last line can be cut short if the log was still being written.

		const Row row(columns, std::move(fields));
		const std::string& kind = row.Text("kind");
		if (kind == "tick") tracker.OnTick(ToSample(row, gameSpeed));
		else if (kind == "jump_pressed") tracker.OnJumpPressed();
		else if (kind == "jump_released") tracker.OnJumpReleased();
		else if (kind == "jump_begin") tracker.OnFirstJumpBegin();
		else if (kind == "double_jump_begin") tracker.OnDoubleJumpBegin();
		else if (kind == "dodge_begin") tracker.OnDodgeBegin();
	}

	std::cout << "\n" << stats.Summary(StatsOptions{}) << "\n";
	std::cout << "Best chain " << bestChain << "\n";
	std::cout << "Chain sample left " << liveSample.left << " right " << liveSample.right << "\n";
	std::cout << "Left wall " << makes[0] << "/" << attempts[0] << ", right wall " << makes[1] << "/" << attempts[1] << "\n";

	const bool leftOk = CheckExpected("left", expectLeft, makes[0], attempts[0]);
	const bool rightOk = CheckExpected("right", expectRight, makes[1], attempts[1]);

	bool diagnosesOk = true;
	for (const std::string& expected : expectDiagnoses)
	{
		const size_t split = expected.find('=');
		const std::string name = expected.substr(0, split);
		const std::string actual = name + "=" + std::to_string(diagnosisCounts[name]);
		const bool ok = actual == expected;
		std::cout << (ok ? "PASS " : "FAIL ") << "diagnosis: expected " << expected << ", got " << actual << "\n";
		diagnosesOk = diagnosesOk && ok;
	}

	return leftOk && rightOk && diagnosesOk ? 0 : 1;
}
