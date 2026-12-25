#include "run_record.hpp"

#include "file_text.hpp"

#include <algorithm>
#include <filesystem>

namespace vkBasalt
{
    namespace
    {
        constexpr std::string_view recordSuffix = ".conf";

        std::string_view trimmed(std::string_view text)
        {
            const size_t from = text.find_first_not_of(" \t\r");
            if (from == std::string_view::npos)
                return {};
            return text.substr(from, text.find_last_not_of(" \t\r") - from + 1);
        }

        bool fitsOneLine(std::string_view text)
        {
            return text == trimmed(text) && std::none_of(text.begin(), text.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20; });
        }

        template <typename Visit>
        void forEachRecord(const std::string& folder, Visit visit)
        {
            std::error_code unreadable;
            if (folder.empty() || !std::filesystem::is_directory(folder, unreadable))
                return;
            for (const auto& entry : std::filesystem::directory_iterator(folder, unreadable))
            {
                const std::string file = entry.path().filename().string();
                if (file.empty() || file.front() == '.' || entry.path().extension() != recordSuffix)
                    continue;
                const FileText text = readFileText(entry.path().string());
                if (!text.exists || !text.problem.empty())
                    continue;
                if (std::optional<RunRecord> record = runRecordFrom(entry.path().stem().string(), text.text))
                    visit(entry, std::move(*record));
            }
        }
    }

    bool xServerIsXwayland(bool hasXwaylandExtension, const std::vector<std::string>& inputDeviceNames)
    {
        constexpr std::string_view xwaylandDevice = "xwayland-";
        return hasXwaylandExtension
               || std::any_of(inputDeviceNames.begin(), inputDeviceNames.end(), [&](const std::string& name) { return name.starts_with(xwaylandDevice); });
    }

    WindowSystem windowSystemOf(bool waylandSurface, bool xwaylandServer)
    {
        if (waylandSurface)
            return WindowSystem::Wayland;
        return xwaylandServer ? WindowSystem::XWayland : WindowSystem::X11;
    }

    std::string windowSystemName(WindowSystem window)
    {
        switch (window)
        {
            case WindowSystem::Wayland:
                return "wayland";
            case WindowSystem::XWayland:
                return "xwayland";
            case WindowSystem::X11:
                return "x11";
        }
        return "x11";
    }

    std::optional<WindowSystem> windowSystemNamed(std::string_view name)
    {
        for (const WindowSystem window : {WindowSystem::Wayland, WindowSystem::XWayland, WindowSystem::X11})
            if (name == windowSystemName(window))
                return window;
        return std::nullopt;
    }

    std::string runRecordsFolder(const std::string& stateFolder)
    {
        return stateFolder.empty() ? "" : stateFolder + "/runs";
    }

    std::string runRecordText(const RunRecord& record)
    {
        std::string text = record.leftOut ? "leftOut = true\n" : "";
        if (record.window)
            text += "window = " + windowSystemName(*record.window) + "\n";
        if (!record.game.empty())
            text += "game = " + record.game + "\n";
        if (!record.files.empty() && fitsOneLine(record.files))
            text += "files = " + record.files + "\n";
        return text;
    }

    std::optional<RunRecord> runRecordFrom(const std::string& program, std::string_view text)
    {
        RunRecord record;
        record.program = program;
        while (!text.empty())
        {
            const size_t           end  = text.find('\n');
            const std::string_view line = text.substr(0, end);
            text                        = end == std::string_view::npos ? std::string_view() : text.substr(end + 1);
            const size_t equals         = line.find('=');
            if (equals == std::string_view::npos)
                continue;
            const std::string_view key   = trimmed(line.substr(0, equals));
            const std::string_view value = trimmed(line.substr(equals + 1));
            if (key == "window")
            {
                const std::optional<WindowSystem> window = windowSystemNamed(value);
                if (!window)
                    return std::nullopt;
                record.window = window;
            }
            else if (key == "game")
                record.game = std::string(value);
            else if (key == "files")
                record.files = std::string(value);
            else if (key == "leftOut")
                record.leftOut = value == "true";
        }
        if (!record.window && !record.leftOut)
            return std::nullopt;
        return record;
    }

    bool writeRunRecord(const std::string& folder, const RunRecord& record, std::string& problem)
    {
        if (folder.empty() || record.program.empty() || record.program.find('/') != std::string::npos)
        {
            problem = "there is no place to record the run of '" + record.program + "'";
            return false;
        }
        const std::string path = folder + "/" + record.program + std::string(recordSuffix);
        const std::string text = runRecordText(record);
        const FileText    old  = readFileText(path);
        std::error_code   failed;
        if (old.exists && old.problem.empty() && old.text == text)
        {
            std::filesystem::last_write_time(path, std::filesystem::file_time_type::clock::now(), failed);
            if (failed)
                problem = "the time of " + path + " could not be set: " + failed.message();
            return !failed;
        }
        std::filesystem::create_directories(folder, failed);
        if (failed)
        {
            problem = folder + " could not be made: " + failed.message();
            return false;
        }
        WriteRules rules;
        rules.writer = "vkDaedalus";
        return replaceFileAtomically(path, text, "the record of the run", rules, problem);
    }

    std::vector<RunRecord> readRunRecords(const std::string& folder)
    {
        std::vector<RunRecord> records;
        forEachRecord(folder, [&](const std::filesystem::directory_entry&, RunRecord record) { records.push_back(std::move(record)); });
        std::sort(records.begin(), records.end(), [](const RunRecord& a, const RunRecord& b) { return a.program < b.program; });
        return records;
    }

    std::string programLastStartedBy(const std::string& folder, const std::string& files)
    {
        std::string                     program;
        std::filesystem::file_time_type latest = std::filesystem::file_time_type::min();
        forEachRecord(folder, [&](const std::filesystem::directory_entry& entry, const RunRecord& record) {
            std::error_code unreadable;
            const auto      written = entry.last_write_time(unreadable);
            if (files.empty() || record.files != files || record.leftOut || unreadable || written < latest)
                return;
            latest  = written;
            program = record.program;
        });
        return program;
    }
}
