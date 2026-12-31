#include "horizon/Animation/AnimationSystem.hpp"
#include "horizon/Camera.hpp"
#include "horizon/Core/Version.hpp"
#include "horizon/Scene/World.hpp"
#include "horizon/Scripting/ScriptEngine.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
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

    bool nearf(float a, float b, float eps = 0.02f) noexcept
    {
        return std::fabs(a - b) <= eps;
    }

    void writeBinary(const fs::path& p, const std::vector<std::uint8_t>& bytes)
    {
        fs::create_directories(p.parent_path());
        std::ofstream f(p, std::ios::binary | std::ios::trunc);
        f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }

    void writeText(const fs::path& p, const std::string& text)
    {
        fs::create_directories(p.parent_path());
        std::ofstream f(p, std::ios::out | std::ios::trunc);
        f << text;
    }
}

int main()
{
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path root = fs::temp_directory_path() / ("horizon_v373_anim_cam_" + std::to_string(stamp));
    fs::create_directories(root);

    check(!std::string(kVersionString).empty(), "Version string is non-empty");
    check(kScriptingAbiVersion >= 3, "Scripting ABI version is >= 3");

    // 1) Keyframe interpolation (Step, Linear, CubicSpline) + Quat SLERP.
    {
        AnimationChannel lin;
        lin.targetNodeName = "Box";
        lin.path = AnimationPath::Translation;
        lin.interpolation = AnimationInterpolation::Linear;
        lin.times = { 0.0f, 2.0f };
        lin.vecValues = { Vec3(0, 0, 0), Vec3(10, 4, -2) };
        const Vec3 mid = AnimationPlayer::sampleVec3Channel(lin, 1.0f);
        check(nearf(mid.x, 5.0f) && nearf(mid.y, 2.0f) && nearf(mid.z, -1.0f), "1) Linear Vec3 midpoint");

        AnimationChannel step = lin;
        step.interpolation = AnimationInterpolation::Step;
        const Vec3 st = AnimationPlayer::sampleVec3Channel(step, 1.9f);
        check(nearf(st.x, 0.0f), "1) Step holds previous keyframe");

        AnimationChannel cubic;
        cubic.path = AnimationPath::Translation;
        cubic.interpolation = AnimationInterpolation::CubicSpline;
        cubic.times = { 0.0f, 1.0f };
        // [inTangent, value, outTangent] per keyframe
        cubic.vecValues = {
            Vec3(0, 0, 0), Vec3(0, 0, 0), Vec3(0, 4, 0),
            Vec3(0, -4, 0), Vec3(10, 0, 0), Vec3(0, 0, 0)
        };
        const Vec3 cm = AnimationPlayer::sampleVec3Channel(cubic, 0.5f);
        check(nearf(cm.x, 5.0f, 0.1f) && cm.y > 0.5f, "1) CubicSpline Hermite curves smoothly upward");

        AnimationChannel rot;
        rot.targetNodeName = "Box";
        rot.path = AnimationPath::Rotation;
        rot.interpolation = AnimationInterpolation::Linear;
        rot.times = { 0.0f, 1.0f };
        rot.quatValues = { Quat::fromEulerDeg(Vec3(0, 0, 0)), Quat::fromEulerDeg(Vec3(0, 90, 0)) };
        const Quat rq = AnimationPlayer::sampleQuatChannel(rot, 0.5f);
        check(nearf(rq.toEulerDeg().y, 45.0f, 0.5f), "1) Quat SLERP halfway yields 45 deg Y");
    }

    // 2) Playback, looping, speed, pause/resume, seek, crossfade blending.
    {
        AnimationClip clipA;
        clipA.name = "A";
        clipA.duration = 2.0f;
        AnimationChannel chA;
        chA.targetNodeName = "Mover";
        chA.path = AnimationPath::Translation;
        chA.times = { 0.0f, 2.0f };
        chA.vecValues = { Vec3(0, 0, 0), Vec3(10, 0, 0) };
        clipA.channels.push_back(chA);

        AnimationClip clipB;
        clipB.name = "B";
        clipB.duration = 2.0f;
        AnimationChannel chB;
        chB.targetNodeName = "Mover";
        chB.path = AnimationPath::Translation;
        chB.times = { 0.0f, 2.0f };
        chB.vecValues = { Vec3(20, 0, 0), Vec3(20, 0, 0) };
        clipB.channels.push_back(chB);

        AnimationPlayer player;
        player.play(&clipA, true, 2.0f);
        player.advance(0.5f); // speed 2x -> 1.0s
        check(nearf(player.getTime(), 1.0f), "2) Playback speed 2x advances time");
        player.pause();
        player.advance(1.0f);
        check(nearf(player.getTime(), 1.0f), "2) Pause freezes time");
        player.resume();
        player.advance(0.75f); // 1.0 + 1.5 = 2.5 -> wraps to 0.5
        check(nearf(player.getTime(), 0.5f), "2) Looping wraps clip time");

        player.play(&clipA, false, 1.0f);
        player.advance(5.0f);
        check(nearf(player.getTime(), 2.0f) && !player.isPlaying(), "2) Non-looping clamps at duration and stops");

        player.play(&clipA, true, 1.0f);
        player.seek(0.0f);
        player.crossFadeTo(&clipB, 1.0f, true, 1.0f);
        player.advance(0.5f);
        check(player.isBlending() && nearf(player.getBlendWeight(), 0.5f), "2) Crossfade blend weight = 0.5 midway");
        PoseSample blended;
        player.sampleNodePose("Mover", blended);
        check(blended.hasPosition && blended.position.x > 8.0f && blended.position.x < 16.0f,
              "2) Crossfade blends A & B positions smoothly");
    }

    // 3) Skeletal skin palette + CPU skinning.
    {
        SkinData skin;
        SkinJoint rootJ;
        rootJ.name = "Root";
        rootJ.parentJointIndex = -1;
        SkinJoint tipJ;
        tipJ.name = "Tip";
        tipJ.parentJointIndex = 0;
        tipJ.bindTranslation = Vec3(0, 1, 0);
        tipJ.inverseBindMatrix = Mat4::translation(Vec3(0, -1, 0));
        skin.joints = { rootJ, tipJ };

        std::vector<PoseSample> poses(2);
        poses[1].hasPosition = true;
        poses[1].position = Vec3(0, 1, 0);
        poses[1].hasRotation = true;
        poses[1].rotation = Quat::fromEulerDeg(Vec3(0, 0, -90.0f));

        std::vector<Mat4> globals, palette;
        AnimationPlayer::computeSkinPalette(skin, poses, globals, palette);

        Vertex v;
        v.px = 0.0f; v.py = 2.0f; v.pz = 0.0f;
        VertexSkinWeight w;
        w.joints[0] = 1; w.weights[0] = 1.0f;
        std::vector<Vertex> outVerts;
        AnimationPlayer::applyCpuSkinning({ v }, { w }, palette, outVerts);
        check(outVerts.size() == 1 && nearf(outVerts[0].px, 1.0f, 0.05f) && nearf(outVerts[0].py, 1.0f, 0.05f),
              "3) CPU skinning rotates vertex around Tip joint cleanly");
    }

    // 4) Controlled synthetic animated glTF fixture loaded through GltfAnimationLoader.
    {
        // Binary buffer:
        // offset 0: 2 float timestamps [0.0, 1.0] (8 bytes)
        // offset 16: 2 vec3 translations [(0,0,0), (0,5,0)] (24 bytes)
        // offset 48: 1 mat4 inverseBindMatrix (identity, 64 bytes)
        std::vector<std::uint8_t> bin(128, 0);
        const float ts[2] = { 0.0f, 1.0f };
        const float tr[6] = { 0,0,0,  0,5,0 };
        const Mat4 id = Mat4::identity();
        std::memcpy(bin.data() + 0, ts, sizeof(ts));
        std::memcpy(bin.data() + 16, tr, sizeof(tr));
        std::memcpy(bin.data() + 48, id.data(), 64);
        writeBinary(root / "anim.bin", bin);

        const std::string json = R"({
          "asset":{"version":"2.0"},
          "buffers":[{"uri":"anim.bin","byteLength":128}],
          "bufferViews":[
            {"buffer":0,"byteOffset":0,"byteLength":8},
            {"buffer":0,"byteOffset":16,"byteLength":24},
            {"buffer":0,"byteOffset":48,"byteLength":64}
          ],
          "accessors":[
            {"bufferView":0,"componentType":5126,"count":2,"type":"SCALAR","min":[0],"max":[1]},
            {"bufferView":1,"componentType":5126,"count":2,"type":"VEC3"},
            {"bufferView":2,"componentType":5126,"count":1,"type":"MAT4"}
          ],
          "nodes":[{"name":"AnimBone","translation":[0,0,0]}],
          "skins":[{"name":"TestSkin","joints":[0],"inverseBindMatrices":2}],
          "animations":[{
            "name":"Lift",
            "samplers":[{"input":0,"output":1,"interpolation":"LINEAR"}],
            "channels":[{"sampler":0,"target":{"node":0,"path":"translation"}}]
          }],
          "scenes":[{"nodes":[0]}],"scene":0
        })";
        const fs::path gltf = root / "anim_fixture.gltf";
        writeText(gltf, json);

        std::vector<AnimationClip> clips;
        std::vector<SkinData> skins;
        std::string err;
        check(GltfAnimationLoader::loadFromFile(gltf.string(), clips, skins, &err), "4) Synthetic animated glTF loads: " + err);
        check(clips.size() == 1 && clips[0].name == "Lift" && nearf(clips[0].duration, 1.0f), "4) Clip 'Lift' duration 1.0s");
        check(skins.size() == 1 && skins[0].joints.size() == 1, "4) Skin 'TestSkin' loaded with 1 joint");
        if (!clips.empty())
        {
            AnimationPlayer pl;
            pl.play(&clips[0], false, 1.0f);
            pl.advance(0.5f);
            Transform tf;
            pl.applyToTransform("AnimBone", tf);
            check(nearf(tf.position.y, 2.5f), "4) glTF Lift clip drives Transform.y = 2.5 at t=0.5s");
        }
    }

    // 5) Procedural animation helpers (wheel spin, steering, suspension, oscillate, pulse).
    {
        Transform wheel, pivot, body;
        ProceduralAnimation::applyWheelSpin(wheel, 3.14159265f, 1.0f); // 180 deg/s * 1s
        check(nearf(wheel.rotation.x, 180.0f, 0.5f), "5) Wheel spin 180 deg in 1s at pi rad/s");
        ProceduralAnimation::applySteeringAngle(pivot, 50.0f, 30.0f, 60.0f, 1.0f);
        check(nearf(pivot.rotation.y, 30.0f, 0.1f), "5) Steering clamped to max 30 deg");
        ProceduralAnimation::applySuspensionOffset(body, 1.0f, 0.1f, 2.0f, -1.5f, 100.0f, 1.0f);
        check(nearf(body.position.y, 0.9f, 0.02f) && nearf(body.rotation.x, 2.0f, 0.05f), "5) Suspension smoothly tracks target");
    }

    // 6) Live C# Camera, Input Axis/Mouse, WorldPosition, Hierarchy & ProceduralAnim integration test!
#if defined(HORIZON_MANAGED_DIR) && defined(HORIZON_ROSLYN_CSC)
    {
        const fs::path managedDir(HORIZON_MANAGED_DIR);
        const fs::path rtConfig = managedDir / "Horizon.runtimeconfig.json";
        const fs::path rtDll = managedDir / "Horizon.Runtime.dll";
        const fs::path coreDll = managedDir / "Horizon.Core.dll";
        const std::string csc = HORIZON_ROSLYN_CSC;

        if (!csc.empty() && fs::exists(rtConfig) && fs::exists(rtDll) && fs::exists(coreDll))
        {
            const fs::path csSrc = root / "CamAnimTest.cs";
            const fs::path outDll = root / "CamAnimTest.dll";
            writeText(csSrc, R"(
using Horizon.Core;

public class ChaseCamTestScript : GameBehaviour
{
    public override void Update(float dt)
    {
        float h = Input.GetAxis("Horizontal");
        float v = Input.GetAxis("Vertical");
        if (h > 0.5f && v > 0.5f)
        {
            Transform.Translate(new Vec3(h * 2f * dt, 0f, v * 4f * dt));
        }
        Entity wheel = Entity.FindChildByName("WheelFL");
        if (wheel.IsValid)
        {
            ProceduralAnim.SpinLocal(wheel, new Vec3(180f, 0f, 0f), dt);
        }
        Camera.FieldOfView = 62f;
        Camera.FollowTarget(Transform.WorldPosition, new Vec3(0f, 3f, -6f), 1.0f, 100f, dt);
    }
}
)");

            // Discover latest .NET shared directory for csc refs (matches CMake).
            fs::path refDir;
            for (const char* maj : { "10.", "9.", "8." })
            {
                const fs::path base = R"(C:\Program Files\dotnet\shared\Microsoft.NETCore.App)";
                if (!fs::is_directory(base)) break;
                for (const auto& e : fs::directory_iterator(base))
                {
                    if (e.is_directory() && e.path().filename().string().rfind(maj, 0) == 0)
                    {
                        refDir = e.path();
                        break;
                    }
                }
                if (!refDir.empty()) break;
            }

            if (!refDir.empty())
            {
                const std::string cmd =
                    "\"\"" + csc + "\" /target:library /nologo /nostdlib+ /noconfig /optimize+ /nullable:disable"
                    " \"/out:" + outDll.string() + "\""
                    " \"/reference:" + (refDir / "System.Private.CoreLib.dll").string() + "\""
                    " \"/reference:" + (refDir / "System.Runtime.dll").string() + "\""
                    " \"/reference:" + (refDir / "System.Collections.dll").string() + "\""
                    " \"/reference:" + (refDir / "netstandard.dll").string() + "\""
                    " \"/reference:" + coreDll.string() + "\""
                    " \"" + csSrc.string() + "\"\"";
                const int rc = std::system(cmd.c_str());
                check(rc == 0 && fs::exists(outDll), "6) Roslyn compiles C# camera/anim test script");

                if (rc == 0)
                {
                    ScriptEngine se;
                    std::string err;
                    check(se.initialize(rtConfig, rtDll, &err), "6) CoreCLR initializes ABI v3: " + err);
                    check(se.loadAssembly(outDll, &err), "6) Test DLL loads: " + err);

                    World w;
                    Camera cam;
                    AudioEngine audio;
                    audio.initialize(true);
                    ScriptInputSnapshot inp;
                    inp.setKey(68, true); // D -> Horizontal = +1
                    inp.setKey(87, true); // W -> Vertical = +1
                    inp.setMouseButton(0, true);
                    inp.setMouseState(100.0f, 200.0f, 5.0f, -3.0f, 1.5f);

                    GameObject& car = w.createObject("Car");
                    car.getTransform().position = Vec3(0, 0, 0);
                    car.addScript("ChaseCamTestScript");
                    GameObject& wheel = w.createObject("WheelFL");
                    w.reparentObject(wheel.getId(), car.getId());

                    se.bindContext(&w, &audio, &inp, &cam);
                    se.startScripts(w);
                    se.updateScripts(w, 0.5f);

                    check(se.getExceptionCount() == 0, "6) Zero C# exceptions during Update (err=" + se.getLastError() + ")");
                    check(nearf(car.getTransform().position.x, 1.0f, 0.05f) && nearf(car.getTransform().position.z, 2.0f, 0.05f),
                          "6) Input.GetAxis moved Car via C#");
                    check(nearf(wheel.getTransform().rotation.x, 90.0f, 0.5f),
                          "6) C# FindChildByName + ProceduralAnim.SpinLocal spun WheelFL 90 deg");
                    check(nearf(cam.getZoom(), 62.0f, 0.2f), "6) C# Camera.FieldOfView set to 62 deg");
                    const float* cp = cam.getPosition();
                    check(nearf(cp[0], 1.0f, 0.1f) && nearf(cp[1], 3.0f, 0.1f) && nearf(cp[2], -4.0f, 0.1f),
                          "6) C# Camera.FollowTarget positioned chase camera behind Car");
                    se.stopScripts(w);
                    se.shutdown();
                }
            }
        }
    }
#endif

    std::error_code ec;
    fs::remove_all(root, ec);

    if (gFailures == 0)
    {
        std::cout << "AnimationAndCameraV373Test PASSED (all checks OK)\n";
        return 0;
    }
    std::cerr << "AnimationAndCameraV373Test FAILED (" << gFailures << " error(s))\n";
    return 1;
}
