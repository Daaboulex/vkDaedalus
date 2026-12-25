#include "process_end.hpp"

extern "C"
{
    extern __attribute__((visibility("hidden"))) void* __dso_handle;

    int __real___cxa_atexit(void (*teardown)(void*), void* object, void* library);

    // why: a game's other threads and its own cleanup still call the layer after exit() began
    __attribute__((used, visibility("hidden"))) int __wrap___cxa_atexit(void (*)(void*), void*, void*)
    {
        return 0;
    }
}

namespace vkBasalt
{
    void whenTheProcessEnds(void (*last)())
    {
        __real___cxa_atexit([](void* given) { reinterpret_cast<void (*)()>(given)(); }, reinterpret_cast<void*>(last), &__dso_handle);
    }
}
