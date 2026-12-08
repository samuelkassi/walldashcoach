#include "AttemptLogger.h"

#include "AttemptCsv.h"

#include <format>
#include <utility>

namespace walldash
{
	bool ShouldSaveAttempt(const SaveSettings& settings, const AttemptResult& attempt)
	{
		if (!settings.attemptLog || settings.paused || !settings.overlayShown)
			return false;
		return !(settings.skipFast && IsFastDash(attempt, settings.fastSpeed));
	}

	void AttemptLogger::Init(std::filesystem::path dataFolder, Report reportTo)
	{
		folder = std::move(dataFolder);
		report = std::move(reportTo);
	}

	void AttemptLogger::Say(const std::string& message) const
	{
		if (report)
			report(message);
	}

	std::filesystem::path AttemptLogger::AttemptFilePath(const std::string& date)
	{
		namespace fs = std::filesystem;

		if (date == attemptFileDate && !attemptFile.empty())
			return attemptFile;

		std::error_code error;
		fs::create_directories(folder, error);
		if (error)
		{
			Say(std::format("Wall Dash Coach: could not create the data folder: {}", error.message()));
			return {};
		}

		// A file written with different columns is left alone, so one CSV never
		// holds two layouts. This matters when a new version adds a column.
		const std::string header = AttemptCsvHeader();
		fs::path path = folder / std::format("attempts_{}.csv", date);
		for (int suffix = 2; fs::exists(path, error); suffix++)
		{
			std::ifstream existing(path);
			std::string firstLine;
			std::getline(existing, firstLine);
			if (firstLine == header)
				break;
			path = folder / std::format("attempts_{}_{}.csv", date, suffix);
		}

		attemptFileDate = date;
		attemptFile = path;
		return attemptFile;
	}

	bool AttemptLogger::WriteAttempt(const AttemptResult& attempt, const std::string& date, const std::string& timestamp,
		const std::string& sessionId, int attemptId)
	{
		const std::filesystem::path path = AttemptFilePath(date);
		if (path.empty())
			return false;

		std::error_code error;
		const bool isNew = !std::filesystem::exists(path, error);
		std::ofstream file(path, std::ios::app);
		if (!file.is_open())
		{
			Say(std::format("Wall Dash Coach: could not write to {}", path.string()));
			return false;
		}
		if (isNew)
			file << AttemptCsvHeader() << '\n';

		file << AttemptCsvRow(attempt, timestamp, sessionId, attemptId) << '\n';
		return true;
	}

	bool AttemptLogger::OpenDebugLog(const std::string& fileName, const std::string& header)
	{
		if (debugLogFile.is_open())
			return true;

		namespace fs = std::filesystem;
		std::error_code error;
		fs::create_directories(folder, error);
		if (error)
		{
			Say(std::format("Wall Dash Coach: could not create the log folder: {}", error.message()));
			return false;
		}

		const fs::path path = folder / fileName;
		debugLogFile.open(path, std::ios::out | std::ios::trunc);
		if (!debugLogFile.is_open())
		{
			Say(std::format("Wall Dash Coach: could not open the log file: {}", path.string()));
			return false;
		}

		debugLogPath = path.string();
		debugRowsWritten = 0;
		nextFlushTime = -1.f;
		debugLogFile << header << '\n';
		debugLogFile.flush();
		Say(std::format("Wall Dash Coach: logging to {}", debugLogPath));
		return true;
	}

	void AttemptLogger::WriteDebugRow(const std::string& row, float now)
	{
		if (!debugLogFile.is_open())
			return;

		debugLogFile << row;
		debugRowsWritten++;

		if (now >= nextFlushTime || now < nextFlushTime - 1.f)
		{
			debugLogFile.flush();
			nextFlushTime = now + 1.f;
		}
	}

	void AttemptLogger::CloseDebugLog()
	{
		if (!debugLogFile.is_open())
			return;
		debugLogFile.flush();
		debugLogFile.close();
		Say(std::format("Wall Dash Coach: log closed, {} rows in {}", debugRowsWritten, debugLogPath));
	}
}
