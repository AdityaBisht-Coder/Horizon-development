#include "horizon/Audio/AudioEngine.hpp"

#include <iostream>
#include <string>

int main()
{
    using namespace horizon;

    int passed = 0;
    int failed = 0;
    auto check = [&](bool cond, const std::string& label)
    {
        if (cond) { ++passed; std::cout << "[PASS] " << label << '\n'; }
        else { ++failed; std::cerr << "[FAIL] " << label << '\n'; }
    };

    AudioEngine audio;
    check(audio.initialize(true), "AudioEngine initializes in headless mode");
    check(audio.hasClip("coin") && audio.hasClip("jump") && audio.hasClip("hit") && audio.hasClip("win"),
          "Built-in synthesized SFX clips are registered");

    const AudioClip* coinClip = audio.getClip("coin");
    check(coinClip != nullptr && coinClip->durationSeconds() > 0.1,
          "Synthesized coin clip has valid duration");
    check(coinClip != nullptr && coinClip->wavBytes.size() > 44,
          "Synthesized clip builds valid RIFF/WAVE bytes");

    std::string err;
    check(audio.loadWavMemory("coin_copy", coinClip->wavBytes, &err),
          "WAV memory loader parses generated WAV bytes");
    check(audio.hasClip("coin_copy"), "Loaded WAV clip registered by name");

    check(!audio.loadWavMemory("bad", { 1, 2, 3, 4 }, &err) && !err.empty(),
          "WAV loader rejects corrupt bytes");

    check(audio.playClip("coin", 0.8f), "playClip triggers registered clip");
    check(audio.getTotalPlayCount() == 1 && audio.getLastPlayedClip() == "coin",
          "Play count and last clip tracked");
    check(!audio.playClip("missing_clip", 1.0f), "playClip returns false for unknown clip");

    audio.setMasterVolume(2.5f);
    check(audio.getMasterVolume() == 1.0f, "Master volume clamps to 1.0");
    audio.setMuted(true);
    check(audio.isMuted(), "Mute toggle updates state");

    audio.shutdown();
    check(!audio.isInitialized(), "AudioEngine shuts down cleanly");

    std::cout << "\nAudioTest Passed: " << passed << " Failed: " << failed << '\n';
    return failed == 0 ? 0 : 1;
}
