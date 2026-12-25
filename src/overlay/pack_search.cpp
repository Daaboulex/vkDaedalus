#include "overlay/pack_search.hpp"

#include <filesystem>
#include <system_error>

#include "config_serializer.hpp"

namespace vkBasalt
{
    PackFolders lookInPack(const std::string& pack, const std::function<bool()>& stopped)
    {
        PackFolders     found{pack, {}, {}, ""};
        std::error_code unreadable;
        const std::filesystem::directory_iterator opened(pack, unreadable);
        if (unreadable)
            found.problem = pack + " cannot be read: " + unreadable.message();
        else
            ConfigSerializer::scanShaderTree(pack, found.shaders, found.textures, stopped);
        return found;
    }
}
