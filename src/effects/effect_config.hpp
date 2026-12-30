#ifndef EFFECT_CONFIG_HPP_INCLUDED
#define EFFECT_CONFIG_HPP_INCLUDED

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include <memory>
#include <filesystem>
#include <map>

#include "params/effect_param.hpp"
#include "technique_info.hpp"

namespace vkBasalt
{
    enum class EffectType
    {
        BuiltIn,
        ReShade
    };

    struct PreprocessorDefinition
    {
        std::string name;
        std::string value;
        std::string defaultValue;
        std::string effectName;
    };

    struct EffectOnDevice
    {
        std::string              leftOut;
        bool                     readsDepth = false;
        std::vector<std::string> notices;
        uint32_t                 gpu = 1;
        std::string              gpuRefusal;
        bool                     becauseOfSwapchain = false;
    };

    struct EffectConfig
    {
        std::string instanceName;
        std::string baseType;
        std::string technique;
        std::string filePath;
        EffectType type = EffectType::BuiltIn;
        bool enabled = true;
        bool usesMinPrecision = false;
        bool allowHalfPrecision = false;
        uint32_t gpu = 0;
        std::vector<std::unique_ptr<EffectParam>> parameters;
        std::vector<PreprocessorDefinition> preprocessorDefs;
        std::vector<std::pair<std::string, std::string>> parameterDefines;
        std::string compileError;
        bool fileMissing = false;
        std::map<const void*, EffectOnDevice> onDevice;
        std::filesystem::file_time_type fileModTime{};
        std::vector<TechniqueInfo> techniques;
        std::string toggleKey;
        std::optional<std::chrono::steady_clock::time_point> offAt;
        bool hasFailed() const { return !compileError.empty(); }
    };

}

#endif
