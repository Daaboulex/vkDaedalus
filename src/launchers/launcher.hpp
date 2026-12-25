#ifndef LAUNCHER_HPP_INCLUDED
#define LAUNCHER_HPP_INCLUDED

#include <optional>
#include <string>
#include <vector>

namespace vkBasalt
{
    struct GamesEnvironment
    {
        std::string home;
        std::string dataHome;
        std::string configHome;
        std::string searchPath;
        std::string processFolder = "/proc";
    };

    struct Game
    {
        std::string key;
        std::string launcher;
        std::string name;
        bool        on = false;
        std::string launchOptions;
        bool        launcherRuns = false;
        std::string recordedAs;

        bool operator==(const Game&) const = default;
    };

    struct Games
    {
        std::vector<Game>        games;
        std::vector<std::string> notes;
    };

    struct GameSwitch
    {
        std::string key;
        bool        on = false;
    };

    struct PlannedChange
    {
        std::string                path;
        std::optional<std::string> before;
        std::string                after;
        std::string                whoseFile;
        std::vector<Game>          games;
    };

    struct SwitchPlan
    {
        std::vector<PlannedChange> changes;
        std::string                problem;
    };

    inline SwitchPlan refusedPlan(std::string problem)
    {
        SwitchPlan plan;
        plan.problem = std::move(problem);
        return plan;
    }

    inline std::string runningLauncherProblem(const std::string& launcher)
    {
        return launcher + " is running: it reads no change made to its file and writes its own launch options over it; close " + launcher + " first";
    }

    inline std::string openQuoteProblem(const std::string& game, const std::string& launcher)
    {
        return "the launch command " + launcher + " has for " + game + " ends inside a quote or in a backslash, so nothing can be added behind it; mend it there first";
    }

    inline std::string sandboxedLauncherNote(const std::string& launcher, const std::string& sandbox, const std::string& folder)
    {
        return launcher + " is installed as a " + sandbox + " at " + folder
               + ". Its games are not listed: inside that sandbox a game starts without the system's vkdaedalus-run.";
    }
}

#endif
