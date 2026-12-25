#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "keyboard_input.hpp"

namespace vkBasalt
{
    bool     isKeyPressedX11(uint32_t ks);
    KeyboardState getKeyboardStateX11();

    void* getKeyboardDisplay();

    std::string x11ResourceString();

    struct X11ServerFacts
    {
        bool                     hasXwaylandExtension = false;
        std::vector<std::string> inputDeviceNames;
    };
    std::optional<X11ServerFacts> x11ServerFacts();
    void        setX11TypingEvents(bool on);
}
