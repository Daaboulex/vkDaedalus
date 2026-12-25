#include "program_scope.hpp"

#include <cctype>
#include <cstdlib>

#include "anticheat_files.hpp"
#include "config_serializer.hpp"
#include "logger.hpp"

namespace vkBasalt
{
    namespace
    {
        bool endsWithExe(const std::string& name)
        {
            if (name.size() < 4)
                return false;
            std::string tail = name.substr(name.size() - 4);
            for (char& c : tail)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return tail == ".exe";
        }

        bool sameProgram(const std::string& a, const std::string& b)
        {
            if (!endsWithExe(a) || !endsWithExe(b))
                return a == b;
            if (a.size() != b.size())
                return false;
            for (size_t i = 0; i < a.size(); i++)
                if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
                    return false;
            return true;
        }

        std::string gameFolderOf(const std::string& executable)
        {
            if (executable.empty() || executable[0] != '/' || inSystemPlace(executable))
                return "";
            return gameFolderFor(executable);
        }

        bool inTheWindowsFolder(const std::string& executable)
        {
            std::string path = executable;
            for (char& c : path)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return path.find("/drive_c/windows/") != std::string::npos;
        }

        std::string lastPartOf(const std::string& path)
        {
            const size_t separator = path.find_last_of("/\\");
            return separator == std::string::npos ? path : path.substr(separator + 1);
        }

        std::string environmentText(const char* name)
        {
            const char* text = std::getenv(name);
            return text ? text : "";
        }

        enum class Scope
        {
            TheGame,
            AHelper,
            LeftOut
        };

        Scope scopeOfThisProgram()
        {
            const std::string command = environmentText("VKDAEDALUS_RUN_EXECUTABLE");
            NamedGame         named;
            named.program        = environmentText("VKDAEDALUS_RUN_PROGRAM");
            named.commandProgram = command.empty() ? named.program : lastPartOf(command);
            named.gameFolder     = gameFolderOf(unixPathOfWindowsPath(command, winePrefixOfThisProcess()));

            std::string       problem;
            const std::string executable = programExecutable(problem);
            RunningProgram    running;
            running.name          = ConfigSerializer::detectGameName();
            running.gameFolder    = gameFolderOf(executable);
            running.ofWineItself  = ConfigSerializer::isWineLoaderName(running.name) || inTheWindowsFolder(executable);
            running.choseAProfile = ConfigSerializer::getActiveProfile(running.name).chosen;
            if (partOfTheGame(running, named))
                return Scope::TheGame;
            Logger::info(running.name + " is not the game vkdaedalus-run started (" + named.commandProgram
                         + (named.gameFolder.empty() ? "" : ", in " + named.gameFolder) + "), so vkDaedalus stays out of it");
            return running.ofWineItself || !endsWithExe(running.name) ? Scope::AHelper : Scope::LeftOut;
        }

        Scope scope()
        {
            static const Scope found = scopeOfThisProgram();
            return found;
        }
    }

    bool partOfTheGame(const RunningProgram& running, const NamedGame& named)
    {
        const bool namesNothing = named.program.empty() && named.commandProgram.empty();
        if (namesNothing || running.choseAProfile || sameProgram(running.name, named.program) || sameProgram(running.name, named.commandProgram))
            return true;
        if (!running.gameFolder.empty() && running.gameFolder == named.gameFolder)
            return true;
        const bool commandStartsWindowsProgram = endsWithExe(named.commandProgram);
        return !commandStartsWindowsProgram && !running.ofWineItself;
    }

    bool programBypassed()
    {
        static const bool bypassed =
            scope() != Scope::TheGame || ConfigSerializer::getActiveProfile(ConfigSerializer::detectGameName()).kind == ProfileKind::Bypass;
        return bypassed;
    }

    bool leftOutOfTheGame()
    {
        return scope() == Scope::LeftOut;
    }
}
