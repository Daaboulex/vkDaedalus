#ifndef VDF_HPP_INCLUDED
#define VDF_HPP_INCLUDED

#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace vkBasalt
{
    struct VdfNode
    {
        std::string          key;
        std::string          value;
        bool                 block = false;
        size_t               keyFrom = 0;
        size_t               from    = 0;
        size_t               to      = 0;
        std::vector<VdfNode> children;

        const VdfNode* child(std::string_view name) const;
        const VdfNode* descendant(std::initializer_list<std::string_view> path) const;
    };

    struct VdfDocument
    {
        std::optional<VdfNode> root;
        std::string            problem;
    };

    VdfDocument parseVdf(std::string_view text);
    std::string vdfQuoted(std::string_view value);
    std::string vdfEntry(std::string_view key, std::string_view value);
    std::string vdfBlockOf(std::string_view key, const std::vector<std::string>& lines, std::string_view lineEnd);
    std::string withVdfValue(std::string_view text, const VdfNode& value, std::string_view wanted);
    std::string withoutVdfNode(std::string_view text, const VdfNode& node);
    std::string withVdfLines(std::string_view text, const VdfNode& block, const std::vector<std::string>& lines);
    std::string vdfLineEnd(std::string_view text);
}

#endif
