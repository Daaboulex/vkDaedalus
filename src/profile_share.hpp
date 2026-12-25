#ifndef PROFILE_SHARE_HPP_INCLUDED
#define PROFILE_SHARE_HPP_INCLUDED

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace vkBasalt
{
    struct SharedProfile
    {
        std::string              text;
        std::vector<std::string> files;
    };

    struct ReceivedProfile
    {
        std::string              text;
        std::vector<std::string> missing;
    };

    SharedProfile   profileForSharing(std::string_view profile);
    ReceivedProfile profileFromSharing(std::string_view shared, const std::function<std::string(const std::string& fileName)>& fileOnThisMachine);
}

#endif
