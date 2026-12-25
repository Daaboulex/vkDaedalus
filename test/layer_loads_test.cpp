#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <string>

#include <dlfcn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures = 0;

static void expect(bool condition, const std::string& what)
{
    if (condition)
        return;
    std::printf("FAIL: %s\n", what.c_str());
    failures++;
}

static bool loadsAfter(const char* layer, const std::function<bool()>& prepared)
{
    const pid_t child = fork();
    if (child == 0)
    {
        if (!prepared())
            _exit(2);
        if (dlopen(layer, RTLD_NOW | RTLD_LOCAL) == nullptr)
        {
            std::fprintf(stderr, "%s\n", dlerror());
            _exit(1);
        }
        _exit(0);
    }
    int status = 0;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

int main(int argc, char** argv)
{
    if (argc != 3)
        return 2;
    const char*                 layer = argv[1];
    const std::filesystem::path work  = argv[2];
    std::filesystem::remove_all(work);
    std::filesystem::create_directories(work / "deleted");
    std::filesystem::create_directories(work / "closed");

    expect(loadsAfter(layer, [&] { return chdir(work.c_str()) == 0; }), "the layer loads in a program started from an ordinary folder");
    expect(loadsAfter(layer, [&] { return chdir((work / "deleted").c_str()) == 0 && rmdir((work / "deleted").c_str()) == 0; }),
           "the layer loads in a program whose current folder was deleted");
    expect(loadsAfter(layer, [&] { return chdir((work / "closed").c_str()) == 0 && chmod((work / "closed").c_str(), 0) == 0; }),
           "the layer loads in a program that may not read its current folder");
    expect(loadsAfter(layer, [&] { return unsetenv("HOME") == 0; }), "the layer loads in a program without a home folder");

    chmod((work / "closed").c_str(), 0700);
    std::filesystem::remove_all(work);
    if (failures != 0)
        return 1;
    std::printf("layer-loads: every check passed\n");
    return 0;
}
