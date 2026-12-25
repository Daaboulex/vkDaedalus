#include "overlay/folder_looks.hpp"
#include "overlay/pack_search.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <future>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include <sys/stat.h>
#include <unistd.h>

using namespace vkBasalt;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

static int failures = 0;

static void expect(bool condition, const std::string& what)
{
    if (condition)
        return;
    std::printf("FAIL: %s\n", what.c_str());
    failures++;
}

using PackLooks = FolderLooks<PackFolders>;

static std::vector<PackFolders> finishedWithin(PackLooks& searches, size_t count, std::chrono::milliseconds limit)
{
    std::vector<PackFolders> all;
    const auto               until = std::chrono::steady_clock::now() + limit;
    while (all.size() < count && std::chrono::steady_clock::now() < until)
    {
        for (PackFolders& found : searches.takeFinished())
            all.push_back(std::move(found));
        std::this_thread::sleep_for(2ms);
    }
    return all;
}

static bool holds(const std::vector<std::string>& folders, const fs::path& folder)
{
    for (const std::string& each : folders)
        if (each == folder.string())
            return true;
    return false;
}

static const std::function<bool()> neverStopped = [] { return false; };

int main(int argc, char** argv)
{
    if (argc != 2)
        return 2;
    const fs::path work = fs::absolute(argv[1]).lexically_normal();
    fs::remove_all(work);
    for (const char* folder : {"packs/one/Shaders/Extra", "packs/one/Textures", "packs/one/docs", "packs/two/shaders", "none/docs", "closed/Shaders"})
        fs::create_directories(work / folder);

    {
        const PackFolders found = lookInPack((work / "packs").string(), neverStopped);
        expect(found.shaders.size() == 3 && holds(found.shaders, work / "packs/one/Shaders") && holds(found.shaders, work / "packs/one/Shaders/Extra")
                   && holds(found.shaders, work / "packs/two/shaders"),
               "a folder of packs gives every Shaders folder in it, " + std::to_string(found.shaders.size()) + " found");
        expect(found.textures.size() == 1 && holds(found.textures, work / "packs/one/Textures"), "and every Textures folder");
        expect(found.problem.empty(), "a pack that can be read has no problem: " + found.problem);
    }
    {
        const PackFolders found = lookInPack((work / "packs/one/Shaders").string(), neverStopped);
        expect(found.shaders.size() == 2 && holds(found.shaders, work / "packs/one/Shaders") && holds(found.shaders, work / "packs/one/Shaders/Extra"),
               "a pack's own Shaders folder picked by itself counts, " + std::to_string(found.shaders.size()) + " found");
        const PackFolders textures = lookInPack((work / "packs/one/Textures").string(), neverStopped);
        expect(textures.textures.size() == 1 && textures.shaders.empty(), "and so does its Textures folder");
    }
    {
        const PackFolders found = lookInPack((work / "none").string(), neverStopped);
        expect(found.shaders.empty() && found.textures.empty() && found.problem.empty(), "a folder without shaders gives none and is no problem");
        const PackFolders gone = lookInPack((work / "gone").string(), neverStopped);
        expect(gone.problem == (work / "gone").string() + " cannot be read: No such file or directory", "a pack that is gone says so: " + gone.problem);
        if (geteuid() != 0)
        {
            chmod((work / "closed").c_str(), 0);
            const PackFolders closed = lookInPack((work / "closed").string(), neverStopped);
            expect(closed.problem == (work / "closed").string() + " cannot be read: Permission denied", "a pack that may not be read says so: " + closed.problem);
            chmod((work / "closed").c_str(), 0700);
        }
        const PackFolders stopped = lookInPack((work / "packs").string(), [] { return true; });
        expect(stopped.shaders.empty() && stopped.textures.empty(), "a stopped search goes no further");
    }
    {
        PackLooks searches;
        searches.start((work / "packs/one").string(), lookInPack);
        searches.start((work / "gone").string(), lookInPack);
        const std::vector<PackFolders> all = finishedWithin(searches, 2, 20s);
        expect(all.size() == 2, "both searches finish");
        for (const PackFolders& found : all)
            expect(found.folder == (work / "gone").string() ? !found.problem.empty() : found.shaders.size() == 2, "each result belongs to its pack: " + found.folder);
        expect(!searches.looking((work / "packs/one").string()), "a finished search is over");
    }
    {
        std::atomic<int>         looks{0};
        std::promise<void>       release;
        std::shared_future<void> released = release.get_future().share();
        PackLooks                searches;
        const PackLooks::Look    slowLook = [&](const std::string& pack, const std::function<bool()>&) {
            looks++;
            released.wait();
            return PackFolders{pack, {}, {}, ""};
        };
        const auto before = std::chrono::steady_clock::now();
        searches.start("slow", slowLook);
        searches.start("slow", slowLook);
        expect(searches.looking("slow") && searches.takeFinished().empty(), "a search under way is reported as one");
        searches.stop("slow");
        expect(!searches.looking("slow"), "a pack taken off the list is not searched any more");
        expect(std::chrono::steady_clock::now() - before < 5s, "starting and stopping never waits for the search");
        release.set_value();
        expect(finishedWithin(searches, 1, 200ms).empty(), "a stopped search gives no result");
        expect(looks <= 1, "a pack is searched once at a time");
    }
    {
        PackLooks searches;
        searches.start("odd", [](const std::string&, const std::function<bool()>&) -> PackFolders { throw std::runtime_error("no memory"); });
        const std::vector<PackFolders> all = finishedWithin(searches, 1, 20s);
        expect(all.size() == 1 && all[0].folder == "odd" && all[0].problem == "odd cannot be read: no memory", "a search that throws is a problem, not a crash");
    }
    {
        std::atomic<bool> sawStop{false};
        {
            std::promise<void> started;
            PackLooks          searches;
            searches.start("endless", [&](const std::string& pack, const std::function<bool()>& stopped) {
                started.set_value();
                while (!stopped())
                    std::this_thread::sleep_for(1ms);
                sawStop = true;
                return PackFolders{pack, {}, {}, ""};
            });
            started.get_future().wait();
        }
        expect(sawStop, "closing the overlay stops a search under way");
    }

    fs::remove_all(work);
    if (failures != 0)
        return 1;
    std::printf("pack-search: every check passed\n");
    return 0;
}
