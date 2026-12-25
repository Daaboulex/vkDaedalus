#include "file_text.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <system_error>

namespace vkBasalt
{
    namespace fs = std::filesystem;

    bool refused(std::string& problem, std::string why)
    {
        problem = std::move(why);
        return false;
    }

    FileText readFileText(const std::string& path)
    {
        FileText        read;
        std::error_code unreadable;
        read.exists = fs::exists(path, unreadable);
        if (unreadable)
        {
            read.problem = "cannot check " + path + ": " + unreadable.message();
            return read;
        }
        if (!read.exists)
            return read;
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open())
        {
            read.problem = "cannot read " + path;
            return read;
        }
        std::stringstream text;
        text << file.rdbuf();
        read.text = text.str();
        return read;
    }

    bool replaceFileAtomically(
        const std::string& requested, const std::string& text, std::string_view whoseFile, const WriteRules& rules, std::string& problem)
    {
        std::error_code error;
        std::string     path = requested;
        for (size_t links = 0; rules.followLinks && fs::is_symlink(path, error); links++)
        {
            if (links == 40)
                return refused(problem,
                               requested + " goes through more than 40 links, so " + std::string(rules.writer) + " leaves " + std::string(whoseFile) + " as it is");
            const fs::path target = fs::read_symlink(path, error);
            if (error)
                return refused(problem, "cannot follow the link " + path + ": " + error.message());
            path = (target.is_absolute() ? target : fs::path(path).parent_path() / target).string();
        }
        const fs::file_status status = fs::symlink_status(path, error);
        if (status.type() == fs::file_type::symlink)
            return refused(problem, path + " is a link, and " + std::string(rules.writer) + " writes " + std::string(whoseFile) + " only where it is a plain file");
        if (status.type() != fs::file_type::not_found && status.type() != fs::file_type::regular)
            return refused(problem, "cannot check " + path + (error ? ": " + error.message() : ": it is not a plain file"));
        if (status.type() == fs::file_type::regular && rules.refuseReadOnly
            && (status.permissions() & (fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write)) == fs::perms::none)
            return refused(problem, path + " is read-only, so " + std::string(rules.writer) + " leaves " + std::string(whoseFile) + " as it is");
        if (const fs::path parent = fs::path(path).parent_path(); !parent.empty())
        {
            fs::create_directories(parent, error);
            if (error)
                return refused(problem, "cannot make " + parent.string() + ": " + error.message());
        }
        const std::string temporary = path + ".vkdaedalus.tmp";
        {
            std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
            if (!file.is_open())
                return refused(problem, "cannot write " + temporary);
            file << text;
            if (!file.flush())
            {
                file.close();
                std::remove(temporary.c_str());
                return refused(problem, "writing " + temporary + " failed");
            }
        }
        if (status.type() == fs::file_type::regular)
        {
            fs::permissions(temporary, fs::status(path, error).permissions(), error);
            if (error)
            {
                std::remove(temporary.c_str());
                return refused(problem, "cannot keep the permissions of " + path + ": " + error.message());
            }
        }
        else if (rules.newFilePermissions)
        {
            fs::permissions(temporary, *rules.newFilePermissions, error);
            if (error)
            {
                std::remove(temporary.c_str());
                return refused(problem, "cannot set the permissions of " + temporary + ": " + error.message());
            }
        }
        if (std::rename(temporary.c_str(), path.c_str()) != 0)
        {
            std::remove(temporary.c_str());
            return refused(problem, "cannot replace " + path);
        }
        return true;
    }
}
