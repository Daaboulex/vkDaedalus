#include "vdf.hpp"

#include <algorithm>
#include <cctype>

namespace vkBasalt
{
    namespace
    {
        bool sameWord(std::string_view a, std::string_view b)
        {
            return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
                return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
            });
        }

        struct Token
        {
            enum class Kind
            {
                End,
                Open,
                Close,
                Word
            };
            Kind        kind = Kind::End;
            std::string text;
            size_t      from = 0;
            size_t      to   = 0;
        };

        struct Reader
        {
            std::string_view text;
            size_t           at = 0;
            std::string      problem;

            size_t lineOf(size_t offset) const
            {
                return 1 + static_cast<size_t>(std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(offset), '\n'));
            }

            void fail(size_t offset, const std::string& why)
            {
                if (problem.empty())
                    problem = "line " + std::to_string(lineOf(offset)) + ": " + why;
            }

            void skipBlank()
            {
                while (at < text.size())
                {
                    if (std::isspace(static_cast<unsigned char>(text[at])))
                        at++;
                    else if (text.compare(at, 2, "//") == 0)
                        at = std::min(text.find('\n', at), text.size());
                    else
                        break;
                }
            }

            Token next()
            {
                skipBlank();
                Token token;
                token.from = at;
                if (at >= text.size())
                {
                    token.to = at;
                    return token;
                }
                const char first = text[at];
                if (first == '{' || first == '}')
                {
                    token.kind = first == '{' ? Token::Kind::Open : Token::Kind::Close;
                    token.to   = ++at;
                    return token;
                }
                token.kind = Token::Kind::Word;
                if (first == '"')
                {
                    at++;
                    while (at < text.size() && text[at] != '"')
                    {
                        if (text[at] == '\\' && at + 1 < text.size())
                        {
                            const char escaped = text[at + 1];
                            if (escaped == 'n')
                                token.text += '\n';
                            else if (escaped == 't')
                                token.text += '\t';
                            else if (escaped == '\\' || escaped == '"')
                                token.text += escaped;
                            else
                            {
                                token.text += '\\';
                                token.text += escaped;
                            }
                            at += 2;
                        }
                        else
                            token.text += text[at++];
                    }
                    if (at >= text.size())
                    {
                        fail(token.from, "a quoted text has no closing quote");
                        token.kind = Token::Kind::End;
                        token.to   = at;
                        return token;
                    }
                    token.to = ++at;
                    return token;
                }
                while (at < text.size() && !std::isspace(static_cast<unsigned char>(text[at])) && text[at] != '{' && text[at] != '}'
                       && text[at] != '"')
                    token.text += text[at++];
                token.to = at;
                return token;
            }

            bool entries(VdfNode& parent, bool nested)
            {
                while (true)
                {
                    const Token key = next();
                    if (!problem.empty())
                        return false;
                    if (key.kind == Token::Kind::End)
                    {
                        if (nested)
                            fail(parent.from, "the block opened here is never closed");
                        return !nested;
                    }
                    if (key.kind == Token::Kind::Close)
                    {
                        if (!nested)
                            fail(key.from, "a closing brace has no block to close");
                        parent.to = key.to;
                        return nested;
                    }
                    if (key.kind == Token::Kind::Open)
                    {
                        fail(key.from, "a block has no name");
                        return false;
                    }
                    if (key.from < text.size() && text[key.from] == '[')
                        continue;
                    Token value = next();
                    if (!problem.empty())
                        return false;
                    VdfNode node;
                    node.key     = key.text;
                    node.keyFrom = key.from;
                    node.from    = value.from;
                    if (value.kind == Token::Kind::Open)
                    {
                        node.block = true;
                        if (!entries(node, true))
                            return false;
                    }
                    else if (value.kind == Token::Kind::Word)
                    {
                        node.value = value.text;
                        node.to    = value.to;
                    }
                    else
                    {
                        fail(key.from, "\"" + key.text + "\" has no value");
                        return false;
                    }
                    parent.children.push_back(std::move(node));
                }
            }
        };

        std::string lineIndentBefore(std::string_view text, size_t offset, bool& ownLine)
        {
            size_t start = offset;
            while (start > 0 && text[start - 1] != '\n')
                start--;
            const std::string_view before = text.substr(start, offset - start);
            ownLine = std::all_of(before.begin(), before.end(), [](char c) { return c == ' ' || c == '\t'; });
            return ownLine ? std::string(before) : std::string();
        }
    }

    const VdfNode* VdfNode::child(std::string_view name) const
    {
        for (const VdfNode& node : children)
            if (sameWord(node.key, name))
                return &node;
        return nullptr;
    }

    const VdfNode* VdfNode::descendant(std::initializer_list<std::string_view> path) const
    {
        const VdfNode* node = this;
        for (std::string_view name : path)
        {
            node = node->child(name);
            if (!node)
                return nullptr;
        }
        return node;
    }

    VdfDocument parseVdf(std::string_view text)
    {
        Reader  reader{text, 0, {}};
        VdfNode root;
        root.block = true;
        root.to    = text.size();
        VdfDocument document;
        if (reader.entries(root, false))
            document.root = std::move(root);
        else
            document.problem = reader.problem.empty() ? "the text is not Valve's key and value format" : reader.problem;
        return document;
    }

    std::string vdfQuoted(std::string_view value)
    {
        std::string quoted = "\"";
        for (char c : value)
        {
            if (c == '\\' || c == '"')
            {
                quoted += '\\';
                quoted += c;
            }
            else if (c == '\n')
                quoted += "\\n";
            else if (c == '\t')
                quoted += "\\t";
            else
                quoted += c;
        }
        return quoted + "\"";
    }

    std::string vdfEntry(std::string_view key, std::string_view value)
    {
        return vdfQuoted(key) + "\t\t" + vdfQuoted(value);
    }

    std::string vdfBlockOf(std::string_view key, const std::vector<std::string>& lines, std::string_view lineEnd)
    {
        std::string block = vdfQuoted(key);
        block.append(lineEnd).append("{");
        for (const std::string& line : lines)
            block.append(lineEnd).append("\t").append(line);
        return block.append(lineEnd).append("}");
    }

    std::string vdfLineEnd(std::string_view text)
    {
        return text.find("\r\n") != std::string_view::npos ? "\r\n" : "\n";
    }

    std::string withVdfValue(std::string_view text, const VdfNode& value, std::string_view wanted)
    {
        return std::string(text.substr(0, value.from)) + vdfQuoted(wanted) + std::string(text.substr(value.to));
    }

    std::string withoutVdfNode(std::string_view text, const VdfNode& node)
    {
        bool              ownLine = false;
        const std::string indent  = lineIndentBefore(text, node.keyFrom, ownLine);
        size_t            end     = node.to;
        while (end < text.size() && (text[end] == ' ' || text[end] == '\t' || text[end] == '\r'))
            end++;
        if (ownLine && end < text.size() && text[end] == '\n')
            return std::string(text.substr(0, node.keyFrom - indent.size())) + std::string(text.substr(end + 1));
        return std::string(text.substr(0, node.keyFrom)) + std::string(text.substr(node.to));
    }

    std::string withVdfLines(std::string_view text, const VdfNode& block, const std::vector<std::string>& lines)
    {
        const size_t      brace   = block.to - 1;
        const std::string lineEnd = vdfLineEnd(text);
        bool              ownLine = false;
        const std::string indent  = lineIndentBefore(text, brace, ownLine);
        std::string       added;
        if (!ownLine)
        {
            for (const std::string& line : lines)
            {
                std::string flat = line;
                for (size_t at = flat.find(lineEnd); at != std::string::npos; at = flat.find(lineEnd, at))
                    flat.replace(at, lineEnd.size(), " ");
                added += " " + flat;
            }
            return std::string(text.substr(0, brace)) + added + " " + std::string(text.substr(brace));
        }
        for (const std::string& line : lines)
        {
            std::string indented = indent + "\t";
            for (size_t at = 0; at < line.size(); at++)
            {
                indented += line[at];
                if (line.compare(at, lineEnd.size(), lineEnd) == 0)
                {
                    indented += line.substr(at + 1, lineEnd.size() - 1);
                    at += lineEnd.size() - 1;
                    indented += indent + "\t";
                }
            }
            added += indented + lineEnd;
        }
        const size_t lineStart = brace - indent.size();
        return std::string(text.substr(0, lineStart)) + added + std::string(text.substr(lineStart));
    }
}
