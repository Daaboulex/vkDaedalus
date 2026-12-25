#ifndef EFFECT_SELECTION_HPP_INCLUDED
#define EFFECT_SELECTION_HPP_INCLUDED

#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace vkBasalt
{
    inline std::vector<std::string> enabledEffectNames(
        const std::vector<std::string>& selectedEffects,
        const std::map<std::string, bool>& enabledStates)
    {
        std::vector<std::string> enabled;
        enabled.reserve(selectedEffects.size());
        for (const std::string& effectName : selectedEffects)
        {
            const auto state = enabledStates.find(effectName);
            if (state != enabledStates.end() && state->second)
                enabled.push_back(effectName);
        }
        return enabled;
    }

    inline std::vector<std::string> effectFileNamesFor(const std::string& effectName, const std::string& savedFile)
    {
        std::vector<std::string> names;
        if (const std::string saved = savedFile.substr(savedFile.find_last_of('/') + 1); !saved.empty())
            names.push_back(saved);
        for (const std::string& name : {effectName + ".fx", effectName})
            if (std::find(names.begin(), names.end(), name) == names.end())
                names.push_back(name);
        return names;
    }

    inline std::string effectFileIn(const std::vector<std::string>&                folders,
                                    const std::string&                             effectName,
                                    const std::string&                             savedFile,
                                    const std::function<bool(const std::string&)>& isThere)
    {
        const std::vector<std::string> names = effectFileNamesFor(effectName, savedFile);
        for (const std::string& name : names)
            for (const std::string& folder : folders)
                if (const std::string path = folder + "/" + name; isThere(path))
                    return path;
        return "";
    }
}

#endif
