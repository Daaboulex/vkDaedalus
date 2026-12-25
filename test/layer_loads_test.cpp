#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <string>

#include <dlfcn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int  failures        = 0;
static bool libraryLoads    = false;
static int  leftForItsExit = 0;

extern "C" int __cxa_atexit(void (*teardown)(void*), void* object, void* library)
{
    using Register             = int (*)(void (*)(void*), void*, void*);
    static const Register real = reinterpret_cast<Register>(dlsym(RTLD_NEXT, "__cxa_atexit"));
    Dl_info               asks = {};
    if (libraryLoads && dladdr(library, &asks) != 0 && std::string(asks.dli_fname).find("libvkdaedalus") != std::string::npos)
        leftForItsExit++;
    return real(teardown, object, library);
}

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
    if (argc != 4)
        return 2;
    const char*                 layer = argv[1];
    const char*                 hook  = argv[2];
    const std::filesystem::path work  = argv[3];
    std::filesystem::remove_all(work);
    std::filesystem::create_directories(work / "deleted");
    std::filesystem::create_directories(work / "closed");

    expect(loadsAfter(layer, [&] { return chdir(work.c_str()) == 0; }), "the layer loads in a program started from an ordinary folder");
    expect(loadsAfter(layer, [&] { return chdir((work / "deleted").c_str()) == 0 && rmdir((work / "deleted").c_str()) == 0; }),
           "the layer loads in a program whose current folder was deleted");
    expect(loadsAfter(layer, [&] { return chdir((work / "closed").c_str()) == 0 && chmod((work / "closed").c_str(), 0) == 0; }),
           "the layer loads in a program that may not read its current folder");
    expect(loadsAfter(layer, [&] { return unsetenv("HOME") == 0; }), "the layer loads in a program without a home folder");

    for (const char* library : {layer, hook})
    {
        libraryLoads       = true;
        leftForItsExit     = 0;
        void* const loaded = dlopen(library, RTLD_NOW | RTLD_LOCAL);
        libraryLoads       = false;
        expect(loaded != nullptr, std::string(library) + " loads in this program");
        expect(leftForItsExit == 0,
               "a game's threads and its own cleanup call " + std::string(library) + " after exit() began, so it tears nothing down then, not "
                   + std::to_string(leftForItsExit) + " objects");
    }

    chmod((work / "closed").c_str(), 0700);
    std::filesystem::remove_all(work);
    if (failures != 0)
        return 1;
    std::printf("layer-loads: every check passed\n");
    return 0;
}
