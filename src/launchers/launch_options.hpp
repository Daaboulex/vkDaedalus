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

    inline bool isRunCommand(std::string_view text)
    {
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
            if (!place.run && isRunCommand(words[index].text))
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

    inline std::string withoutRunWord(std::string_view options, const std::vector<LaunchWord>& words, size_t run)
    {
        size_t next = run + 1;
        if (next + 1 < words.size() && words[next].text == "--profile")
            next += 2;
        const size_t resume = next < words.size() ? words[next].from : options.size();
        return trimmedLaunch(std::string(options.substr(0, words[run].from)) + std::string(options.substr(resume)));
    }

    inline std::string launchWithoutVkDaedalus(std::string_view options)
    {
        const std::vector<LaunchWord> words = launchWords(options);
        const RunPlace                place = runPlaceIn(words);
        if (!place.run)
            return std::string(options);
        const std::string kept = withoutRunWord(options, words, *place.run);
        if (kept.rfind(launcherCommandWord, 0) != 0)
            return kept;
        const std::string_view after = std::string_view(kept).substr(launcherCommandWord.size());
        if (!after.empty() && after.front() != ' ' && after.front() != '\t')
            return kept;
        return trimmedLaunch(after);
    }

    inline std::optional<size_t> runWordIn(const std::vector<LaunchWord>& words)
    {
        for (size_t index = 0; index < words.size(); index++)
            if (isRunCommand(words[index].text))
                return index;
        return std::nullopt;
    }

    inline bool wrapperRunsVkDaedalus(std::string_view wrapper)
    {
        return runWordIn(launchWords(wrapper)).has_value();
    }

    inline std::string wrapperWithVkDaedalus(std::string_view wrapper, char between = ' ')
    {
        if (wrapperRunsVkDaedalus(wrapper))
            return std::string(wrapper);
        const std::string kept = trimmedLaunch(wrapper);
        return (kept.empty() ? "" : kept + between) + std::string(runCommandName);
    }

    inline std::string wrapperWithoutVkDaedalus(std::string_view wrapper)
    {
        const std::vector<LaunchWord> words = launchWords(wrapper);
        const std::optional<size_t>   run   = runWordIn(words);
        return run ? withoutRunWord(wrapper, words, *run) : std::string(wrapper);
    }
}

#endif
