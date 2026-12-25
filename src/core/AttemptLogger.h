#pragma once

#include "Attempt.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>

namespace walldash
{
	// The settings that decide whether a finished attempt is saved to the CSV.
	// Showing or hiding the overlay is deliberately not one of them.
	struct SaveSettings
	{
		bool attemptLog = true;   // walldash_attempt_log
		bool paused = false;      // walldash_logging_paused
		bool skipFast = false;    // walldash_fast_skip_csv
		float fastSpeed = 2100.f; // walldash_fast_speed
	};

	std::string DisplayPath(const std::filesystem::path& path);
	bool ShouldSaveAttempt(const SaveSettings& settings, const AttemptResult& attempt);

	// Writes the attempt CSV and the per-tick debug log into one folder. It does
	// not depend on the BakkesMod SDK, so the tests can run it. Dates and
	// timestamps are passed in, and problems are reported through a callback.
	class AttemptLogger
	{
	public:
		using Report = std::function<void(const std::string&)>;

		void Init(std::filesystem::path dataFolder, Report report);

		// Appends one row to attempts_<date>.csv, writing the header for a new
		// file. A file written with different columns is left alone and the row
		// goes to attempts_<date>_2.csv and so on, so one CSV never holds two
		// layouts. Returns false if nothing could be written.
		bool WriteAttempt(const AttemptResult& attempt, const std::string& date, const std::string& timestamp,
			const std::string& sessionId, int attemptId);
		const std::filesystem::path& AttemptFile() const { return attemptFile; }

		// The debug log. Open writes the header to a new file in the data folder.
		bool OpenDebugLog(const std::string& fileName, const std::string& header);
		// Appends one row, which must end with a newline. Flushes about once a
		// second of game time, and when the time jumps backwards.
		void WriteDebugRow(const std::string& row, float now);
		void CloseDebugLog();
		bool DebugLogOpen() const { return debugLogFile.is_open(); }
		const std::string& DebugLogPath() const { return debugLogPath; }
		uint64_t DebugRowsWritten() const { return debugRowsWritten; }

	private:
		std::filesystem::path AttemptFilePath(const std::string& date, bool& isNew);
		void Say(const std::string& message) const;

		std::filesystem::path folder;
		Report report;

		std::filesystem::path attemptFile;

		std::ofstream debugLogFile;
		std::string debugLogPath;
		uint64_t debugRowsWritten = 0;
		float nextFlushTime = -1.f;
	};
}
