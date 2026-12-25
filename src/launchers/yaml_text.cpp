#include "yaml_text.hpp"

#include <algorithm>
#include <vector>
#include <yaml.h>

namespace vkBasalt
{
    namespace
    {
        class YamlFile
        {
        public:
            explicit YamlFile(const std::string& text) : text(text)
            {
                yaml_parser_t parser;
                yaml_parser_initialize(&parser);
                yaml_parser_set_encoding(&parser, YAML_UTF8_ENCODING);
                yaml_parser_set_input_string(&parser, reinterpret_cast<const unsigned char*>(text.data()), text.size());
                loaded = yaml_parser_load(&parser, &document) != 0;
                if (!loaded)
                    why = "line " + std::to_string(parser.problem_mark.line + 1) + ": " + (parser.problem ? parser.problem : "it is no YAML");
                yaml_parser_delete(&parser);
            }
            ~YamlFile()
            {
                if (loaded)
                    yaml_document_delete(&document);
            }
            YamlFile(const YamlFile&)            = delete;
            YamlFile& operator=(const YamlFile&) = delete;

            const std::string& problem() const
            {
                return why;
            }
            yaml_node_t* root()
            {
                return loaded ? yaml_document_get_root_node(&document) : nullptr;
            }
            yaml_node_t* node(int index)
            {
                return yaml_document_get_node(&document, index);
            }
            yaml_node_pair_t* entry(yaml_node_t* map, std::string_view key)
            {
                yaml_node_pair_t* last = nullptr;
                if (map && map->type == YAML_MAPPING_NODE)
                    for (yaml_node_pair_t* pair = map->data.mapping.pairs.start; pair < map->data.mapping.pairs.top; pair++)
                        if (scalarText(node(pair->key)) == key)
                            last = pair;
                return last;
            }
            bool visitWithinNodeCount()
            {
                return visits++ < static_cast<size_t>(document.nodes.top - document.nodes.start);
            }
            size_t byteAt(const yaml_mark_t& mark) const
            {
                size_t at = 0;
                for (size_t passed = 0; passed < mark.index && at < text.size(); passed++)
                {
                    at++;
                    while (at < text.size() && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80)
                        at++;
                }
                return at;
            }
            static std::string_view scalarText(const yaml_node_t* scalar)
            {
                if (!scalar || scalar->type != YAML_SCALAR_NODE)
                    return {};
                return {reinterpret_cast<const char*>(scalar->data.scalar.value), scalar->data.scalar.length};
            }

        private:
            const std::string& text;
            yaml_document_t    document{};
            bool               loaded = false;
            std::string        why;
            size_t             visits = 0;
        };

        bool isNull(const yaml_node_t* node)
        {
            if (!node || node->type != YAML_SCALAR_NODE || node->data.scalar.style != YAML_PLAIN_SCALAR_STYLE)
                return false;
            const std::string_view text = YamlFile::scalarText(node);
            return text.empty() || text == "~" || text == "null" || text == "Null" || text == "NULL";
        }

        bool isEmptyMap(const yaml_node_t* node)
        {
            return node && node->type == YAML_MAPPING_NODE && node->data.mapping.pairs.start == node->data.mapping.pairs.top;
        }

        bool isBlockMap(const yaml_node_t* node)
        {
            return node && node->type == YAML_MAPPING_NODE && node->data.mapping.style != YAML_FLOW_MAPPING_STYLE && !isEmptyMap(node);
        }

        std::string quoted(std::string_view value)
        {
            const bool plain = std::none_of(value.begin(), value.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20 || c == 0x7f; });
            std::string text(1, plain ? '\'' : '"');
            for (const char c : value)
            {
                constexpr std::string_view digits = "0123456789abcdef";
                if (plain)
                    text += c == '\'' ? "''" : std::string(1, c);
                else if (c == '"' || c == '\\')
                    text += std::string("\\") + c;
                else if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f)
                    text += std::string("\\x") + digits[static_cast<unsigned char>(c) >> 4] + digits[c & 0xf];
                else
                    text += c;
            }
            return text + (plain ? '\'' : '"');
        }

        using Path = std::vector<std::string>;

        bool sameBut(YamlFile& a, yaml_node_t* left, YamlFile& b, yaml_node_t* right, const Path& skipped, size_t depth);

        bool sameMapBut(YamlFile& a, yaml_node_t* left, YamlFile& b, yaml_node_t* right, const Path& skipped, size_t depth)
        {
            const bool onPath  = depth < skipped.size();
            const auto entries = [&](YamlFile& file, yaml_node_t* map) {
                std::vector<yaml_node_pair_t*> kept;
                if (map && map->type == YAML_MAPPING_NODE)
                    for (yaml_node_pair_t* pair = map->data.mapping.pairs.start; pair < map->data.mapping.pairs.top; pair++)
                        if (!onPath || YamlFile::scalarText(file.node(pair->key)) != skipped[depth])
                            kept.push_back(pair);
                return kept;
            };
            const std::vector<yaml_node_pair_t*> lefts = entries(a, left), rights = entries(b, right);
            if (lefts.size() != rights.size())
                return false;
            for (size_t index = 0; index < lefts.size(); index++)
                if (!sameBut(a, a.node(lefts[index]->key), b, b.node(rights[index]->key), {}, 0)
                    || !sameBut(a, a.node(lefts[index]->value), b, b.node(rights[index]->value), {}, 0))
                    return false;
            if (!onPath || depth + 1 == skipped.size())
                return true;
            const yaml_node_pair_t* leftNext  = a.entry(left, skipped[depth]);
            const yaml_node_pair_t* rightNext = b.entry(right, skipped[depth]);
            return sameMapBut(a, leftNext ? a.node(leftNext->value) : nullptr, b, rightNext ? b.node(rightNext->value) : nullptr, skipped, depth + 1);
        }

        bool sameBut(YamlFile& a, yaml_node_t* left, YamlFile& b, yaml_node_t* right, const Path& skipped, size_t depth)
        {
            const bool aliasesRepeatNodes = !a.visitWithinNodeCount();
            if (aliasesRepeatNodes || !left || !right || left->type != right->type)
                return false;
            const std::string_view leftTag  = left->tag ? reinterpret_cast<const char*>(left->tag) : "";
            const std::string_view rightTag = right->tag ? reinterpret_cast<const char*>(right->tag) : "";
            if (leftTag != rightTag)
                return false;
            if (left->type == YAML_SCALAR_NODE)
                return YamlFile::scalarText(left) == YamlFile::scalarText(right)
                       && (left->data.scalar.style == YAML_PLAIN_SCALAR_STYLE) == (right->data.scalar.style == YAML_PLAIN_SCALAR_STYLE);
            if (left->type == YAML_MAPPING_NODE)
                return sameMapBut(a, left, b, right, skipped, depth);
            const size_t count = static_cast<size_t>(left->data.sequence.items.top - left->data.sequence.items.start);
            if (count != static_cast<size_t>(right->data.sequence.items.top - right->data.sequence.items.start))
                return false;
            for (size_t index = 0; index < count; index++)
                if (!sameBut(a, a.node(left->data.sequence.items.start[index]), b, b.node(right->data.sequence.items.start[index]), {}, 0))
                    return false;
            return true;
        }

        std::string blanks(size_t count)
        {
            return std::string(count, ' ');
        }

        std::string edited(YamlFile& file, const std::string& text, const std::string& section, const std::string& key, const std::optional<std::string>& value)
        {
            yaml_node_t*      root  = file.root();
            const std::string entry = value ? key + ": " + quoted(*value) : "";
            if (!root || isNull(root) || isEmptyMap(root))
            {
                const std::string kept = root && isEmptyMap(root)
                                             ? text.substr(0, file.byteAt(root->start_mark)) + text.substr(file.byteAt(root->end_mark))
                                             : text;
                return value ? section + ":\n  " + entry + "\n" + kept : text;
            }
            if (!isBlockMap(root))
                return text;
            const size_t firstKey  = file.byteAt(file.node(root->data.mapping.pairs.start->key)->start_mark);
            const size_t indent    = file.node(root->data.mapping.pairs.start->key)->start_mark.column;
            const auto*  sectionAt = file.entry(root, section);
            if (!sectionAt)
                return value ? text.substr(0, firstKey) + section + ":\n" + blanks(indent + 2) + entry + "\n" + blanks(indent) + text.substr(firstKey) : text;

            yaml_node_t* map = file.node(sectionAt->value);
            if (isNull(map) || isEmptyMap(map))
            {
                const size_t from = file.byteAt(map->start_mark), to = file.byteAt(map->end_mark);
                return value ? text.substr(0, from) + "\n" + blanks(indent + 2) + entry + text.substr(to) : text;
            }
            if (!isBlockMap(map))
                return text;
            const auto lineOf   = [&](size_t at) { return text.rfind('\n', at) == std::string::npos ? 0 : text.rfind('\n', at) + 1; };
            const auto lineEnd  = [&](size_t at) { return text.find('\n', at) == std::string::npos ? text.size() : text.find('\n', at) + 1; };
            const auto* keyAt   = file.entry(map, key);
            if (!keyAt)
            {
                yaml_node_t* first = file.node(map->data.mapping.pairs.start->key);
                const size_t at    = file.byteAt(first->start_mark);
                return value ? text.substr(0, at) + entry + "\n" + blanks(first->start_mark.column) + text.substr(at) : text;
            }
            yaml_node_t* old  = file.node(keyAt->value);
            const size_t from = file.byteAt(old->start_mark), to = file.byteAt(old->end_mark);
            if (value)
                return text.substr(0, from) + (from == to ? " " : "") + quoted(*value) + text.substr(to);
            const bool   onlyEntry = map->data.mapping.pairs.top - map->data.mapping.pairs.start == 1;
            yaml_node_t* leaving   = file.node(onlyEntry ? sectionAt->key : keyAt->key);
            return text.substr(0, lineOf(file.byteAt(leaving->start_mark))) + text.substr(lineEnd(to));
        }
    }

    YamlText yamlTextIn(const std::string& text, std::string_view section, std::string_view key)
    {
        YamlText read;
        YamlFile file(text);
        if (!file.problem().empty())
        {
            read.problem = file.problem();
            return read;
        }
        const yaml_node_pair_t* sectionAt = file.entry(file.root(), section);
        const yaml_node_pair_t* keyAt     = sectionAt ? file.entry(file.node(sectionAt->value), key) : nullptr;
        if (!keyAt)
            return read;
        const yaml_node_t* value = file.node(keyAt->value);
        if (value->type != YAML_SCALAR_NODE)
            read.problem = std::string(key) + " is not a text";
        else
            read.value = isNull(value) ? std::string() : std::string(YamlFile::scalarText(value));
        return read;
    }

    std::optional<std::string> withYamlText(
        const std::string& text, std::string_view section, std::string_view key, const std::optional<std::string>& value, std::string& problem)
    {
        YamlFile before(text);
        if (!before.problem().empty())
        {
            problem = before.problem();
            return std::nullopt;
        }
        const Path        path  = {std::string(section), std::string(key)};
        const std::string after = edited(before, text, path[0], path[1], value);
        const YamlText    back  = yamlTextIn(after, section, key);
        YamlFile          changed(after);
        if (!back.problem.empty() || back.value != value || !sameMapBut(before, before.root(), changed, changed.root(), path, 0))
        {
            problem = "it is not laid out the way its launcher writes it";
            return std::nullopt;
        }
        return after;
    }
}
