#pragma once

#include <string>

namespace horizon
{
    struct AudioSource
    {
        bool enabled = false;
        std::string clipName;
        float volume = 0.7f;
        float pitch = 1.0f;
        bool loop = false;
        bool playOnStart = false;
    };
}
