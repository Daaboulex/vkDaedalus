#include "shader_cache.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include <sys/inotify.h>
#include <sys/wait.h>
#include <unistd.h>

namespace fs = std::filesystem;

static const int packCount     = 6;
static const int uncountedExit = 255;

// why: inotify merges an event into an identical unread one before it, and the close between two opens keeps them apart
static const uint32_t openAndClose = IN_OPEN | IN_CLOSE_NOWRITE;

static int fail(const std::string& why)
{
    std::printf("%s\n", why.c_str());
    return 1;
}

static fs::path folderAboveThePacks(const fs::path& root)
{
    return root / "install";
}

static std::vector<std::string> shaderFolders(const fs::path& root)
{
    std::vector<std::string> folders;
    for (int pack = 0; pack < packCount; pack++)
        folders.push_back((folderAboveThePacks(root) / ("pack" + std::to_string(pack)) / "Shaders").string());
    return folders;
}

static std::string effectLookingUp(int names)
{
    std::string source;
    for (int name = 0; name < names; name++)
        source += "#if exists \"../../Game" + std::to_string(name) + ".exe\"\n#endif\n";
    return source + "float4 FillPS(float4 pos : SV_Position) : SV_Target { return float4(0.5, 0.0, 0.0, 1.0); }\n"
                    "void FillVS(uint id : SV_VertexID, out float4 pos : SV_Position)\n"
                    "{ pos = float4(id == 2 ? 3.0 : -1.0, id == 1 ? -3.0 : 1.0, 0.0, 1.0); }\n"
                    "technique Fill { pass { VertexShader = FillVS; PixelShader = FillPS; } }\n";
}

class ListingsOf
{
public:
    explicit ListingsOf(const fs::path& folder)
        : fd(inotify_init1(IN_NONBLOCK)), watch(fd < 0 ? -1 : inotify_add_watch(fd, folder.c_str(), openAndClose))
    {
    }

    ~ListingsOf()
    {
        if (fd >= 0)
            close(fd);
    }

    ListingsOf(const ListingsOf&)            = delete;
    ListingsOf& operator=(const ListingsOf&) = delete;

    bool watching() const
    {
        return watch >= 0;
    }

    int sinceLastAsked()
    {
        int listings = 0;
        alignas(inotify_event) char events[4096];
        for (ssize_t got; (got = read(fd, events, sizeof(events))) > 0;)
        {
            for (const char* at = events; at < events + got;)
            {
                const auto* event = reinterpret_cast<const inotify_event*>(at);
                if (event->len == 0 && (event->mask & IN_OPEN) != 0)
                    listings++;
                at += sizeof(inotify_event) + event->len;
            }
        }
        return listings;
    }

private:
    int fd;
    int watch;
};

static int listingsOnACacheHit(const fs::path& root, const std::string& fx)
{
    ListingsOf above(folderAboveThePacks(root));
    if (!above.watching())
        return uncountedExit;
    const auto compiled = vkBasalt::getOrCompileReshadeEffect(fx, {}, shaderFolders(root));
    if (!compiled || !compiled->ok())
        return uncountedExit;
    const int listings = above.sinceLastAsked();
    return listings < uncountedExit ? listings : uncountedExit - 1;
}

static int inAFreshProcess(const fs::path& root, const std::string& fx)
{
    const pid_t child = fork();
    if (child == 0)
    {
        execl("/proc/self/exe", "include-lookup-test", "--cache-hit", root.c_str(), fx.c_str(), static_cast<char*>(nullptr));
        _exit(uncountedExit);
    }
    int status = 0;
    if (child < 0 || waitpid(child, &status, 0) != child || !WIFEXITED(status))
        return uncountedExit;
    return WEXITSTATUS(status);
}

static std::map<std::string, fs::file_time_type> entriesWritten(const fs::path& cache)
{
    std::map<std::string, fs::file_time_type> written;
    std::error_code                           ec;
    for (const auto& item : fs::directory_iterator(cache, ec))
        if (item.path().extension() == ".vkbfx")
            written[item.path().string()] = item.last_write_time(ec);
    return written;
}

int main(int argc, char** argv)
{
    if (argc == 4 && std::string(argv[1]) == "--cache-hit")
        return listingsOnACacheHit(argv[2], argv[3]);
    if (argc != 2)
        return fail("usage: include-lookup-test <scratch directory>");

    const char* cacheRoot = std::getenv("XDG_CACHE_HOME");
    if (!cacheRoot || !*cacheRoot)
        return fail("XDG_CACHE_HOME must name a scratch directory for this test");
    fs::remove_all(cacheRoot);

    const fs::path root = argv[1];
    fs::remove_all(root);
    const std::vector<std::string> folders = shaderFolders(root);
    for (const std::string& folder : folders)
        fs::create_directories(folder);
    const std::string oneName     = folders[0] + "/one_name.fx";
    const std::string twelveNames = folders[0] + "/twelve_names.fx";
    std::ofstream(oneName) << effectLookingUp(1);
    std::ofstream(twelveNames) << effectLookingUp(12);

    ListingsOf above(folderAboveThePacks(root));
    if (!above.watching())
        return fail("inotify cannot watch " + folderAboveThePacks(root).string() + ", so no listing of it can be counted");

    const auto compiledOne = vkBasalt::compileReshadeEffectUncached(oneName, {}, folders, false, false);
    const int  forOneName  = above.sinceLastAsked();
    const auto compiledTwelve = vkBasalt::compileReshadeEffectUncached(twelveNames, {}, folders, false, false);
    const int  forTwelveNames = above.sinceLastAsked();
    if (!compiledOne || !compiledOne->ok() || !compiledTwelve || !compiledTwelve->ok())
        return fail("the effects that look a name up two folders above their own do not compile");
    if (forOneName < 1)
        return fail("a name two folders up was never looked up in the folder above the packs, so nothing was counted");
    if (forTwelveNames != forOneName)
        return fail("a compile that looks up twelve names in the folder above the packs listed that folder "
                    + std::to_string(forTwelveNames) + " times, and " + std::to_string(forOneName)
                    + " times for one name: a compile lists a folder once, however many names it looks up there");

    if (!vkBasalt::getOrCompileReshadeEffect(oneName, {}, folders) || !vkBasalt::getOrCompileReshadeEffect(twelveNames, {}, folders))
        return fail("the effects could not be compiled into the cache");
    const fs::path cache   = fs::path(cacheRoot) / "vkdaedalus";
    const auto     written = entriesWritten(cache);
    if (written.size() != 2)
        return fail("two compiles must leave two cache entries, found " + std::to_string(written.size()));

    const int hitForOneName     = inAFreshProcess(root, oneName);
    const int hitForTwelveNames = inAFreshProcess(root, twelveNames);
    if (hitForOneName == uncountedExit || hitForTwelveNames == uncountedExit)
        return fail("a fresh process could not load the effects and count the listings");
    if (entriesWritten(cache) != written)
        return fail("the fresh process compiled again instead of reading the cache, so the lookup on a cache hit was not counted");
    if (hitForOneName < 1)
        return fail("a cache hit never looked a name up in the folder above the packs, so nothing was counted");
    if (hitForTwelveNames != hitForOneName)
        return fail("a cache hit of an effect that looked up twelve names in the folder above the packs listed that folder "
                    + std::to_string(hitForTwelveNames) + " times, and " + std::to_string(hitForOneName)
                    + " times for one name: a check of a cache entry lists a folder once");

    std::printf("a folder is listed %d time(s) per compile and %d per cache hit, for one name and for twelve\n", forOneName, hitForOneName);
    return 0;
}
