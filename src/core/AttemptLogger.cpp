#include "AttemptLogger.h"

#include "AttemptCsv.h"

#include <format>
#include <utility>

namespace walldash
{
	std::string DisplayPath(const std::filesystem::path& path)
	{
		try
		{
			const auto bytes = path.u8string();
			return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size());
		}
		catch (const std::exception&)
		{
			return "(path unavailable)";
		}
	}

	bool ShouldSaveAttempt(const SaveSettings& settings, const AttemptResult& attempt)
	{
		if (!settings.attemptLog || settings.paused)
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

	std::filesystem::path AttemptLogger::AttemptFilePath(const std::string& date, bool& isNew)
	{
		namespace fs = std::filesystem;

		std::error_code error;
		fs::create_directories(folder, error);
		if (error)
		{
			Say(std::format("Wall Dash Coach: could not create the data folder: {}", error.message()));
			return {};
		}

		// Check each time. The daily file may have been replaced or interrupted.
		static const std::string header = AttemptCsvHeader();
		fs::path path = folder / std::format("attempts_{}.csv", date);
		for (int suffix = 2; ; ++suffix)
		{
			isNew = !fs::exists(path, error);
			if (error)
			{
				Say(std::format("Wall Dash Coach: cannot check {}: {}", DisplayPath(path), error.message()));
				return {};
			}
			if (isNew)
				return path;
			std::ifstream existing(path, std::ios::binary);
			if (!existing)
			{
				Say(std::format("Wall Dash Coach: cannot inspect {}", DisplayPath(path)));
				return {};
			}
			std::string firstLine;
			std::getline(existing, firstLine);
			if (firstLine.ends_with('\r'))
				firstLine.pop_back();
			if (firstLine == header && existing.seekg(-1, std::ios::end) && existing.get() == '\n')
				return path;
			path = folder / std::format("attempts_{}_{}.csv", date, suffix);
		}
	}

	bool AttemptLogger::WriteAttempt(const AttemptResult& attempt, const std::string& date, const std::string& timestamp,
		const std::string& sessionId, int attemptId)
	{
		bool isNew = false;
		const auto path = AttemptFilePath(date, isNew);
		if (path.empty())
			return false;

		std::ofstream file(path, std::ios::app);
		if (!file.is_open())
		{
			Say(std::format("Wall Dash Coach: could not write to {}", DisplayPath(path)));
			return false;
		}
		if (isNew)
			file << AttemptCsvHeader() << '\n';

		file << AttemptCsvRow(attempt, timestamp, sessionId, attemptId) << '\n';
		file.flush();
		file.close();
		if (!file)
		{
			Say(std::format("Wall Dash Coach: failed to save attempt to {}", DisplayPath(path)));
			return false;
		}
		attemptFile = path;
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
			Say(std::format("Wall Dash Coach: could not open the log file: {}", DisplayPath(path)));
			return false;
		}

		debugLogPath = DisplayPath(path);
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
