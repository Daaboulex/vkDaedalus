#include "profile_share.hpp"

#include "config_line.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <set>

namespace vkBasalt
{
    namespace
    {
        constexpr std::array<std::string_view, 3> factsOfOneMachine = {"gpus", "reshadeIncludePath", "reshadeTexturePath"};
        constexpr std::array<std::string_view, 2> effectLists       = {"effects", "disabledEffects"};
        constexpr std::string_view                lutFileKey        = "lutFile";

        struct Setting
        {
            std::string_view key;
            std::string_view value;
        };

        std::string_view trimmed(std::string_view text)
        {
            const size_t from = text.find_first_not_of(" \t\r");
            if (from == std::string_view::npos)
                return {};
            return text.substr(from, text.find_last_not_of(" \t\r") - from + 1);
        }

        std::optional<Setting> settingOf(std::string_view line)
        {
            const std::string_view content = trimmed(line);
            const size_t           quote   = content.starts_with('"') ? content.find('"', 1) : 0;
            const size_t           equals  = content.find('=', quote);
            if (content.empty() || content.front() == '#' || equals == std::string_view::npos)
                return std::nullopt;
            std::string_view value = trimmed(content.substr(equals + 1));
            if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
                value = value.substr(1, value.size() - 2);
            const std::string_view key = quote != 0 ? content.substr(1, quote - 1) : trimmed(content.substr(0, equals));
            if (key.empty())
                return std::nullopt;
            return Setting{key, value};
        }

        std::string settingLine(std::string_view key, std::string_view value)
        {
            return quoteForConfig(key) + " = " + quoteForConfig(value);
        }

        std::string_view fileNameOf(std::string_view path)
        {
            const size_t slash = path.rfind('/');
            return slash == std::string_view::npos ? path : path.substr(slash + 1);
        }

        bool hasAnExtension(std::string_view fileName)
        {
            const size_t dot = fileName.rfind('.');
            return dot != std::string_view::npos && dot > 0 && dot + 1 < fileName.size();
        }

        template<typename Visit>
        void forEachLine(std::string_view text, Visit visit)
        {
            while (!text.empty())
            {
                const size_t end = text.find('\n');
                visit(text.substr(0, end));
                text = end == std::string_view::npos ? std::string_view() : text.substr(end + 1);
            }
        }

        std::set<std::string> effectsOf(std::string_view profile)
        {
            std::set<std::string> names;
            forEachLine(profile, [&](std::string_view line) {
                const std::optional<Setting> setting = settingOf(line);
                if (!setting || std::find(effectLists.begin(), effectLists.end(), setting->key) == effectLists.end())
                    return;
                std::string_view list = setting->value;
                while (!list.empty())
                {
                    const size_t           end  = list.find(':');
                    const std::string_view name = trimmed(list.substr(0, end));
                    if (!name.empty())
                        names.emplace(name);
                    list = end == std::string_view::npos ? std::string_view() : list.substr(end + 1);
                }
            });
            return names;
        }
    }

    SharedProfile profileForSharing(std::string_view profile)
    {
        SharedProfile shared;
        forEachLine(profile, [&](std::string_view line) {
            const std::optional<Setting> setting = settingOf(line);
            if (setting && std::find(factsOfOneMachine.begin(), factsOfOneMachine.end(), setting->key) != factsOfOneMachine.end())
                return;
            if (!setting || setting->value.empty() || setting->value.front() != '/')
            {
                shared.text += std::string(line) + "\n";
                return;
            }
            const std::string file(fileNameOf(setting->value));
            if (std::find(shared.files.begin(), shared.files.end(), file) == shared.files.end())
                shared.files.push_back(file);
            shared.text += settingLine(setting->key, file) + "\n";
        });
        return shared;
    }

    ReceivedProfile profileFromSharing(std::string_view shared, const std::function<std::string(const std::string& fileName)>& fileOnThisMachine)
    {
        const SharedProfile         withoutMachineFacts = profileForSharing(shared);
        const std::set<std::string> effects             = effectsOf(withoutMachineFacts.text);
        ReceivedProfile             received;
        forEachLine(withoutMachineFacts.text, [&](std::string_view line) {
            const std::optional<Setting> setting = settingOf(line);
            const bool namesAFile = setting && hasAnExtension(setting->value) && (setting->key == lutFileKey || effects.contains(std::string(setting->key)));
            if (!namesAFile)
            {
                received.text += std::string(line) + "\n";
                return;
            }
            const std::string file(setting->value);
            const std::string here = fileOnThisMachine(file);
            if (here.empty() && std::find(received.missing.begin(), received.missing.end(), file) == received.missing.end())
                received.missing.push_back(file);
            received.text += settingLine(setting->key, here.empty() ? file : here) + "\n";
        });
        return received;
    }
}
