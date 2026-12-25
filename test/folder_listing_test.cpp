#include "overlay/folder_listing.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

#include <sys/stat.h>
#include <unistd.h>

using namespace vkBasalt;
namespace fs = std::filesystem;

static int failures = 0;

static void expect(bool condition, const std::string& what)
{
    if (condition)
        return;
    std::printf("FAIL: %s\n", what.c_str());
    failures++;
}

static const std::function<bool()> neverStopped = [] { return false; };

static std::string joined(const std::vector<std::string>& names)
{
    std::string text;
    for (const std::string& name : names)
        text += (text.empty() ? "" : " ") + name;
    return text;
}

int main(int argc, char** argv)
{
    if (argc != 2)
        return 2;
    const fs::path work = fs::absolute(argv[1]).lexically_normal();
    fs::remove_all(work);
    for (const char* folder : {"packs/Beta", "packs/Alpha", "packs/alpine", "packs/.hidden", "packs/two##same", "empty", "closed"})
        fs::create_directories(work / folder);
    for (const char* file : {"packs/lsfg-vk.dll", "packs/Lossless.DLL", "packs/readme.txt", "packs/dll"})
        std::ofstream(work / file) << "x";
    fs::create_directory_symlink(work / "empty", work / "packs/linked");
    fs::create_symlink(work / "nowhere", work / "packs/broken.dll");

    const std::string   packs = (work / "packs").string();
    const FolderListing folders = listFolder(packs, "", neverStopped);
    expect(joined(folders.folders) == "Alpha alpine Beta linked two##same .hidden",
           "folders are in reading order whatever their case, a linked folder is one, hidden ones come last: " + joined(folders.folders));
    expect(folders.files.empty(), "no file is listed when a folder is wanted: " + joined(folders.files));
    expect(folders.problem.empty(), "a folder that can be read has no problem: " + folders.problem);
    expect(folders.folder == packs && folders.above == work.string(), "the folder and the one above it are named: " + folders.folder + ", " + folders.above);

    const FolderListing files = listFolder(packs, ".dll", neverStopped);
    expect(joined(files.files) == "Lossless.DLL lsfg-vk.dll", "only files with the ending are listed, in any case, and no broken link: " + joined(files.files));
    expect(joined(files.folders) == joined(folders.folders), "the folders stay listed beside the files");

    const FolderListing stopped = listFolder(packs, "", [] { return true; });
    expect(stopped.folders.empty() && stopped.problem.empty(), "a stopped listing goes no further: " + joined(stopped.folders));

    const FolderListing slashed = listFolder(packs + "/Beta/../", "", neverStopped);
    expect(slashed.folder == packs && slashed.above == work.string(), "an ending slash and .. are resolved, so Up goes up at once: " + slashed.folder);

    const FolderListing top = listFolder("/", "", neverStopped);
    expect(top.folder == "/" && top.above.empty() && !top.folders.empty(), "nothing is above the top folder: " + top.folder + ", " + top.above);

    const FolderListing empty = listFolder((work / "empty").string(), "", neverStopped);
    expect(empty.folders.empty() && empty.problem.empty(), "an empty folder is no problem: " + empty.problem);

    const FolderListing gone = listFolder((work / "gone").string(), "", neverStopped);
    expect(gone.problem == (work / "gone").string() + " cannot be read: No such file or directory", "a folder that is gone says so: " + gone.problem);
    expect(gone.above == work.string(), "Up still works from a folder that is gone: " + gone.above);

    if (geteuid() != 0)
    {
        chmod((work / "closed").c_str(), 0);
        const FolderListing closed = listFolder((work / "closed").string(), "", neverStopped);
        expect(closed.problem == (work / "closed").string() + " cannot be read: Permission denied", "a folder that may not be read says so: " + closed.problem);
        chmod((work / "closed").c_str(), 0700);
    }

    setenv("HOME", "/home/someone/", 1);
    expect(homeShortened("/home/someone/packs") == "~/packs", "a path in the home folder starts with ~: " + homeShortened("/home/someone/packs"));
    expect(homeShortened("/home/someone") == "/home/someone", "the home folder itself keeps its name: " + homeShortened("/home/someone"));
    expect(homeShortened("/home/someone2/packs") == "/home/someone2/packs", "another home that starts the same is left as it is");
    setenv("HOME", "/", 1);
    expect(homeShortened("/packs") == "/packs", "a home at the top folder shortens nothing: " + homeShortened("/packs"));
    unsetenv("HOME");
    expect(homeShortened("/home/someone/packs") == "/home/someone/packs", "without a home folder a path is left as it is");

    fs::remove_all(work);
    if (failures != 0)
        return 1;
    std::printf("folder-listing: every check passed\n");
    return 0;
}
