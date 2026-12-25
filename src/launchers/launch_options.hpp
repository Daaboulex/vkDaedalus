#ifndef LAUNCH_OPTIONS_HPP_INCLUDED
#define LAUNCH_OPTIONS_HPP_INCLUDED

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace vkBasalt
{
    inline constexpr std::string_view runCommandName      = "vkdaedalus-run";
    inline constexpr std::string_view launcherCommandWord = "%command%";

    struct LaunchWord
    {
        size_t      from = 0;
        size_t      to   = 0;
        std::string text;
    };

    inline std::vector<LaunchWord> launchWords(std::string_view options)
    {
        std::vector<LaunchWord> words;
        size_t                  at = 0;
        while (at < options.size())
        {
            if (options[at] == ' ' || options[at] == '\t' || options[at] == '\n')
            {
                at++;
                continue;
            }
            LaunchWord word;
            word.from  = at;
            char quote = 0;
            while (at < options.size())
            {
                const char c = options[at];
                if (quote == '\'')
                {
                    if (c == '\'')
                        quote = 0;
                    else
                        word.text += c;
                }
                else if (c == '\\' && at + 1 < options.size())
                    word.text += options[++at];
                else if (quote == '"')
                {
                    if (c == '"')
                        quote = 0;
                    else
                        word.text += c;
                }
                else if (c == '\'' || c == '"')
                    quote = c;
                else if (c == ' ' || c == '\t' || c == '\n')
                    break;
                else
                    word.text += c;
                at++;
            }
            word.to = at;
            words.push_back(std::move(word));
        }
        return words;
    }

    inline bool isRunWord(const LaunchWord& word)
    {
        const std::string_view text = word.text;
        if (text == runCommandName)
            return true;
        return text.size() > runCommandName.size() && text.ends_with(runCommandName) && text[text.size() - runCommandName.size() - 1] == '/';
    }

    struct RunPlace
    {
        std::optional<size_t> run;
        std::optional<size_t> command;
    };

    inline RunPlace runPlaceIn(const std::vector<LaunchWord>& words)
    {
        RunPlace place;
        for (size_t index = 0; index < words.size(); index++)
        {
            if (words[index].text == launcherCommandWord)
            {
                place.command = index;
                break;
            }
            if (!place.run && isRunWord(words[index]))
                place.run = index;
        }
        if (!place.command)
            place.run.reset();
        return place;
    }

    inline bool launchRunsVkDaedalus(std::string_view options)
    {
        return runPlaceIn(launchWords(options)).run.has_value();
    }

    inline std::string trimmedLaunch(std::string_view options)
    {
        const size_t first = options.find_first_not_of(" \t\n");
        if (first == std::string_view::npos)
            return {};
        const size_t last = options.find_last_not_of(" \t\n");
        return std::string(options.substr(first, last - first + 1));
    }

    inline std::string launchWithVkDaedalus(std::string_view options)
    {
        const std::vector<LaunchWord> words = launchWords(options);
        const RunPlace                place = runPlaceIn(words);
        if (place.run)
            return std::string(options);
        const std::string run = std::string(runCommandName) + " ";
        if (place.command)
        {
            const size_t at = words[*place.command].from;
            return std::string(options.substr(0, at)) + run + std::string(options.substr(at));
        }
        const std::string arguments = trimmedLaunch(options);
        return run + std::string(launcherCommandWord) + (arguments.empty() ? "" : " " + arguments);
    }

    inline std::string launchWithoutVkDaedalus(std::string_view options)
    {
        const std::vector<LaunchWord> words = launchWords(options);
        const RunPlace                place = runPlaceIn(words);
        if (!place.run)
            return std::string(options);
        size_t next = *place.run + 1;
        if (next + 1 < words.size() && words[next].text == "--profile")
            next += 2;
        const size_t      resume = next < words.size() ? words[next].from : options.size();
        const std::string kept   = trimmedLaunch(std::string(options.substr(0, words[*place.run].from)) + std::string(options.substr(resume)));
        if (kept.rfind(launcherCommandWord, 0) != 0)
            return kept;
        const std::string_view after = std::string_view(kept).substr(launcherCommandWord.size());
        if (!after.empty() && after.front() != ' ' && after.front() != '\t')
            return kept;
        return trimmedLaunch(after);
    }
}

#endif
