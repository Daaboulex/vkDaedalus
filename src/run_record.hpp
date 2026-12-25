#ifndef RUN_RECORD_HPP_INCLUDED
#define RUN_RECORD_HPP_INCLUDED

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace vkBasalt
{
    enum class WindowSystem
    {
        Wayland,
        XWayland,
        X11,
    };

    struct RunRecord
    {
        std::string  program;
        WindowSystem window = WindowSystem::X11;
        std::string  game;
    };

    bool                        xServerIsXwayland(bool hasXwaylandExtension, const std::vector<std::string>& inputDeviceNames);
    WindowSystem                windowSystemOf(bool waylandSurface, bool xwaylandServer);
    std::string                 windowSystemName(WindowSystem window);
    std::optional<WindowSystem> windowSystemNamed(std::string_view name);
    std::string                 steamGameKeyFrom(const char* steamAppId);
    std::string                 runRecordsFolder(const std::string& stateFolder);
    std::string                 runRecordText(const RunRecord& record);
    std::optional<RunRecord>    runRecordFrom(const std::string& program, std::string_view text);
    bool                        writeRunRecord(const std::string& folder, const RunRecord& record, std::string& problem);
    std::vector<RunRecord>      readRunRecords(const std::string& folder);
}

#endif
