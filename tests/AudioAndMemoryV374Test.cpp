#include "horizon/Audio/AudioEngine.hpp"
#include "horizon/Core/Version.hpp"
#include "horizon/Renderer/Texture.hpp"
#include "horizon/Scene/Mesh.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace horizon;

namespace
{
    int gFailures = 0;

    void check(bool cond, const std::string& msg)
    {
        if (!cond)
        {
            std::cerr << "[FAIL] " << msg << "\n";
            ++gFailures;
        }
    }

    float rms(const std::vector<float>& buf, std::size_t chOffset, std::size_t frames)
    {
        double sum = 0.0;
        for (std::size_t i = 0; i < frames; ++i)
        {
            const float s = buf[i * 2 + chOffset];
            sum += static_cast<double>(s * s);
        }
        return static_cast<float>(std::sqrt(sum / static_cast<double>(std::max<std::size_t>(1, frames))));
    }
}

int main()
{
    check(!std::string(kVersionString).empty(), "Version string is non-empty");

    // 1) Multi-voice simultaneous mixing, looping, pitch control, pause/resume/stop.
    {
        AudioEngine audio;
        check(audio.initialize(true), "1) AudioEngine headless init");
        check(audio.registerTone("toneA", 440.0f, 0.05f, 440.0f, 0.5f), "1) Register toneA");
        check(audio.registerTone("toneB", 880.0f, 0.20f, 880.0f, 0.5f), "1) Register toneB");

        const VoiceHandle va = audio.playClipEx("toneA", 0.8f, AudioChannel::SFX, 1.0f, true);
        const VoiceHandle vb = audio.playClipEx("toneB", 0.8f, AudioChannel::Music, 2.0f, false);
        check(va != kInvalidVoiceHandle && vb != kInvalidVoiceHandle && va != vb, "1) Two distinct voice handles created");
        check(audio.getActiveVoiceCount() == 2, "1) Both voices active simultaneously");

        // Advance 0.1s (4410 frames @ 44.1 kHz): toneA (0.05s) MUST loop and stay alive;
        // toneB (0.20s at 2x pitch = 0.10s real) should finish cleanly!
        std::vector<float> mix(4410 * 2, 0.0f);
        audio.mixStereoFrames(mix.data(), 4410);
        check(rms(mix, 0, 4410) > 0.05f, "1) Mixed stereo output is non-silent");
        check(audio.isVoicePlaying(va), "1) Looping voice A remains active past its duration");

        std::vector<float> mix2(512 * 2, 0.0f);
        audio.mixStereoFrames(mix2.data(), 512);
        check(!audio.isVoicePlaying(vb), "1) Pitch-2x non-looping voice B completed after half duration");

        check(audio.pauseVoice(va) && !audio.isVoicePlaying(va), "1) Pause stops active state");
        std::fill(mix2.begin(), mix2.end(), 0.0f);
        audio.mixStereoFrames(mix2.data(), 512);
        check(rms(mix2, 0, 512) < 1e-4f, "1) Paused voice outputs silence");

        check(audio.resumeVoice(va) && audio.isVoicePlaying(va), "1) Resume restores active state");
        check(audio.setVoicePitch(va, 1.5f), "1) Pitch update succeeds");
        check(audio.setVoiceVolume(va, 0.5f), "1) Volume update succeeds");
        check(audio.stopVoice(va) && audio.getActiveVoiceCount() == 0, "1) Stop cleans up voice");
        audio.shutdown();
    }

    // 2) 3D Positional audio: equal-power stereo panning & distance attenuation.
    {
        AudioEngine audio;
        audio.initialize(true);
        audio.registerTone("beacon", 440.0f, 0.5f, 440.0f, 0.8f);
        audio.setListener(Vec3(0, 0, 0), Vec3(0, 0, -1), Vec3(0, 1, 0));

        // Source directly to the RIGHT (+X) at close range.
        const VoiceHandle vr = audio.playClip3D("beacon", Vec3(2.0f, 0.0f, 0.0f), 1.0f, AudioChannel::SFX, 1.0f, false, 1.0f, 50.0f);
        std::vector<float> bufR(1024 * 2, 0.0f);
        audio.mixStereoFrames(bufR.data(), 1024);
        check(rms(bufR, 1, 1024) > rms(bufR, 0, 1024) * 5.0f, "2) Source on +X pans strongly to Right channel");
        audio.stopVoice(vr);

        // Source beyond maxDistance outputs silence.
        const VoiceHandle vf = audio.playClip3D("beacon", Vec3(100.0f, 0.0f, 0.0f), 1.0f, AudioChannel::SFX, 1.0f, false, 1.0f, 20.0f);
        std::vector<float> bufFar(1024 * 2, 0.0f);
        audio.mixStereoFrames(bufFar.data(), 1024);
        check(rms(bufFar, 0, 1024) < 1e-4f && rms(bufFar, 1, 1024) < 1e-4f, "2) Source past maxDistance attenuated to silence");
        audio.stopVoice(vf);
        audio.shutdown();
    }

    // 3) Real MP3 + WAV decoding test using Game assets/ if present!
    fs::path ga = fs::current_path() / "Game assets";
    if (!fs::is_directory(ga)) ga = fs::current_path() / ".." / ".." / "Game assets";
    if (fs::is_directory(ga))
    {
        AudioEngine audio;
        audio.initialize(true);
        std::string err;
        const std::vector<std::string> files = {
            "mixkit-crickets-and-insects-in-the-wild-ambience-39.wav",
            "freesound_community-car-crash_ext-6388.mp3",
            "freesound_community-tire-roll-66552.mp3",
            "Loud_tire_screech_du_#2-1798443864548.mp3"
        };
        for (const auto& fn : files)
        {
            const auto p = ga / fn;
            if (!fs::exists(p)) continue;
            const bool ok = audio.loadAudioFile(fn, p.string(), &err);
            check(ok, "3) Loaded real audio file " + fn + (ok ? "" : " err=" + err));
            if (ok)
            {
                const AudioClip* c = audio.getClip(fn);
                check(c != nullptr && c->durationSeconds() > 0.5 && c->wavBytes.empty(),
                      "3) Clip decoded with >0.5s duration and zero duplicate wavBytes RAM: " + fn);
            }
        }
        // Test simultaneous real playback (WAV ambience + MP3 screech + MP3 roll).
        const VoiceHandle v1 = audio.playClipEx("mixkit-crickets-and-insects-in-the-wild-ambience-39.wav", 0.5f, AudioChannel::Music, 1.0f, true);
        const VoiceHandle v2 = audio.playClipEx("freesound_community-tire-roll-66552.mp3", 0.7f, AudioChannel::SFX, 1.25f, true);
        const VoiceHandle v3 = audio.playClipEx("Loud_tire_screech_du_#2-1798443864548.mp3", 0.6f, AudioChannel::SFX, 1.0f, false);
        check(v1 != 0 && v2 != 0 && v3 != 0 && audio.getActiveVoiceCount() == 3,
              "3) 3 real audio files (WAV + 2 MP3) play simultaneously");
        std::vector<float> buf(2048 * 2, 0.0f);
        audio.mixStereoFrames(buf.data(), 2048);
        check(rms(buf, 0, 2048) > 0.001f, "3) Mixed output of real WAV+MP3 clips is non-silent");
        const std::size_t beforeUnload = audio.getTotalClipMemoryBytes();
        audio.clearClips();
        check(beforeUnload > 0 && audio.getTotalClipMemoryBytes() == 0 && audio.getActiveVoiceCount() == 0,
              "3) clearClips() cleanly releases clip memory and stops active voices");
        audio.shutdown();
    }

    // 4) Memory optimization checks: lazy Mesh::vertices + TextureData::releaseCpuPixels().
    {
        std::vector<Vertex> verts(3000);
        for (std::size_t i = 0; i < verts.size(); ++i)
        {
            verts[i].px = static_cast<float>(i);
            verts[i].py = 1.0f;
            verts[i].pz = 0.0f;
        }
        Mesh m(verts, MeshType::CustomObj, "mem_test");
        const std::size_t beforeLazy = m.estimatedCpuBytes();
        check(beforeLazy == 3000 * sizeof(Vertex), "4) Interleaved Mesh does NOT eagerly duplicate position vector");
        const auto& pos = m.getVertices();
        check(pos.size() == 9000, "4) Lazy getVertices() populates on demand accurately");
        check(m.estimatedCpuBytes() > beforeLazy, "4) estimatedCpuBytes tracks lazy buffer");

        auto td = TextureLoader::createChecker("tex_mem", 256, 8);
        check(td->cpuBytes() == 256u * 256u * 4u, "4) Checker allocates RGBA8 buffer");
        td->releaseCpuPixels();
        check(td->cpuBytes() == 0 && td->cpuPixelsReleased && td->width == 256 && td->height == 256,
              "4) releaseCpuPixels() frees heap bytes while preserving dimensions & flag");
    }

    if (gFailures == 0)
    {
        std::cout << "AudioAndMemoryV374Test PASSED (all checks OK)\n";
        return 0;
    }
    std::cerr << "AudioAndMemoryV374Test FAILED (" << gFailures << " error(s))\n";
    return 1;
}
