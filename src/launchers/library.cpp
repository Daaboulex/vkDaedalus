#include "launchers/library.hpp"

#include <algorithm>
#include <set>

namespace vkBasalt
{
    std::map<std::string, std::string> profileOfEachProgram(const std::map<std::string, std::vector<std::string>>& programsOfEachProfile)
    {
        std::map<std::string, std::string> profiles;
        for (const auto& [profile, programs] : programsOfEachProfile)
            for (const std::string& program : programs)
                profiles[program] = profile;
        return profiles;
    }

    std::vector<LibraryRow> libraryRows(const std::vector<Game>&                  games,
                                        const std::vector<RunRecord>&             records,
                                        const std::map<std::string, std::string>& profileOfProgram,
                                        const std::string&                        profileOfAnUnsetProgram)
    {
        const auto profileOf = [&](const std::string& program) {
            const auto set = profileOfProgram.find(program);
            return set == profileOfProgram.end() ? profileOfAnUnsetProgram : set->second;
        };

        std::vector<LibraryRow> rows;
        std::set<std::string>   placed;
        for (const Game& game : games)
        {
            LibraryRow row;
            row.game = game;
            for (const RunRecord& record : records)
                if (!game.recordedAs.empty() && record.game == game.recordedAs)
                {
                    row.programs.push_back({record.program, record.window, profileOf(record.program)});
                    placed.insert(record.program);
                }
            rows.push_back(std::move(row));
        }

        std::map<std::string, std::optional<WindowSystem>> others;
        for (const auto& [program, profile] : profileOfProgram)
            if (!placed.contains(program))
                others[program] = std::nullopt;
        for (const RunRecord& record : records)
            if (!placed.contains(record.program))
                others[record.program] = record.window;
        for (const auto& [program, window] : others)
            rows.push_back({std::nullopt, {{program, window, profileOf(program)}}});

        for (LibraryRow& row : rows)
            std::sort(row.programs.begin(), row.programs.end(), [](const LibraryProgram& a, const LibraryProgram& b) { return a.name < b.name; });
        return rows;
    }
}
