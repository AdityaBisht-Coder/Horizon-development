/**
 * @file AnimationSystem.hpp
 * @brief Keyframe animation clips, quaternion math, CPU skinning structures, and glTF animation loader (C++ library).
 */
#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/Scene/Transform.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace horizon
{
    /// @brief Public struct Quat declared in AnimationSystem.hpp.
    struct Quat
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 1.0f;

        [[nodiscard]] Quat normalized() const noexcept;
        [[nodiscard]] static Quat slerp(const Quat& a, const Quat& b, float t) noexcept;
        [[nodiscard]] static Quat fromEulerDeg(const Vec3& eulerDeg) noexcept;
        [[nodiscard]] Vec3 toEulerDeg() const noexcept;
        [[nodiscard]] Mat4 toMatrix() const noexcept;
    };

    /// @brief Public enumeration AnimationInterpolation declared in AnimationSystem.hpp.
    enum class AnimationInterpolation
    {
        Step,
        Linear,
        CubicSpline
    };

    /// @brief Public enumeration AnimationPath declared in AnimationSystem.hpp.
    enum class AnimationPath
    {
        Translation,
        Rotation,
        Scale
    };

    /// @brief Public struct AnimationChannel declared in AnimationSystem.hpp.
    struct AnimationChannel
    {
        std::string targetNodeName;
        int targetNodeIndex = -1;
        AnimationPath path = AnimationPath::Translation;
        AnimationInterpolation interpolation = AnimationInterpolation::Linear;

        std::vector<float> times;
        std::vector<Vec3> vecValues;       // Translation / Scale (or CubicSpline: inTangent, value, outTangent)
        std::vector<Quat> quatValues;      // Rotation (or CubicSpline: inTangent, value, outTangent)
    };

    /// @brief Public struct AnimationClip declared in AnimationSystem.hpp.
    struct AnimationClip
    {
        std::string name;
        float duration = 0.0f;
        std::vector<AnimationChannel> channels;

        [[nodiscard]] bool isValid() const noexcept { return !channels.empty() && duration >= 0.0f; }
    };

    /// @brief Public struct SkinJoint declared in AnimationSystem.hpp.
    struct SkinJoint
    {
        std::string name;
        int parentJointIndex = -1;
        Mat4 inverseBindMatrix = Mat4::identity();
        Vec3 bindTranslation = Vec3(0.0f, 0.0f, 0.0f);
        Quat bindRotation{};
        Vec3 bindScale = Vec3(1.0f, 1.0f, 1.0f);
    };

    /// @brief Public struct SkinData declared in AnimationSystem.hpp.
    struct SkinData
    {
        std::string name;
        std::vector<SkinJoint> joints;
    };

    /// @brief Public struct VertexSkinWeight declared in AnimationSystem.hpp.
    struct VertexSkinWeight
    {
        std::uint16_t joints[4] = { 0, 0, 0, 0 };
        float weights[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    };

    /// @brief Public struct PoseSample declared in AnimationSystem.hpp.
    struct PoseSample
    {
        Vec3 position = Vec3(0.0f, 0.0f, 0.0f);
        Quat rotation{};
        Vec3 scale = Vec3(1.0f, 1.0f, 1.0f);
        bool hasPosition = false;
        bool hasRotation = false;
        bool hasScale = false;
    };

    // Real-time keyframe animation evaluator with looping, speed, pause/resume, and crossfade blending.
    // Performs zero heap allocations inside update() when target buffers are pre-reserved.
    /// @brief Public class AnimationPlayer declared in AnimationSystem.hpp.
    class AnimationPlayer
    {
    public:
        void play(const AnimationClip* clip, bool loop = true, float speed = 1.0f) noexcept;
        void crossFadeTo(const AnimationClip* clip, float blendDurationSec, bool loop = true, float speed = 1.0f) noexcept;
        void pause() noexcept;
        void resume() noexcept;
        void stop() noexcept;
        void seek(float timeSeconds) noexcept;
        void setSpeed(float speed) noexcept;
        void setLooping(bool loop) noexcept;

        void advance(float deltaTime) noexcept;

        [[nodiscard]] bool isPlaying() const noexcept { return playing && !paused && activeClip != nullptr; }
        [[nodiscard]] bool isPaused() const noexcept { return paused; }
        [[nodiscard]] bool isLooping() const noexcept { return looping; }
        [[nodiscard]] bool isBlending() const noexcept { return blendFromClip != nullptr && blendDuration > 0.0f && blendElapsed < blendDuration; }
        [[nodiscard]] float getTime() const noexcept { return currentTime; }
        [[nodiscard]] float getSpeed() const noexcept { return playbackSpeed; }
        [[nodiscard]] float getBlendWeight() const noexcept;
        [[nodiscard]] const AnimationClip* getActiveClip() const noexcept { return activeClip; }

        // Evaluates a single target node pose (position/rotation/scale) at current time including active crossfade blend.
        void sampleNodePose(const std::string& nodeName, PoseSample& outPose) const noexcept;
        void sampleNodePose(int nodeIndex, PoseSample& outPose) const noexcept;

        // Evaluates a glTF clip directly into a Transform (Euler degrees matching Horizon Mat4::fromTRS).
        void applyToTransform(const std::string& nodeName, Transform& transform) const noexcept;

        // Evaluates global joint skinning matrices into pre-allocated outPalette (zero allocations when sized >= jointCount).
        static void computeSkinPalette(
            const SkinData& skin,
            const std::vector<PoseSample>& localJointPoses,
            std::vector<Mat4>& outGlobalJoints,
            std::vector<Mat4>& outPalette
        );

        // Portable CPU linear blend skinning for OpenGL 3.3 Core compatibility.
        static void applyCpuSkinning(
            const std::vector<Vertex>& bindVertices,
            const std::vector<VertexSkinWeight>& weights,
            const std::vector<Mat4>& skinPalette,
            std::vector<Vertex>& outSkinnedVertices
        );

        static float sampleClipTime(const AnimationClip& clip, float time, bool loop) noexcept;
        static Vec3 sampleVec3Channel(const AnimationChannel& ch, float time) noexcept;
        static Quat sampleQuatChannel(const AnimationChannel& ch, float time) noexcept;

    private:
        void sampleClipForNode(const AnimationClip* clip, float time, const std::string* nodeName, int nodeIndex, PoseSample& outPose) const noexcept;

        const AnimationClip* activeClip = nullptr;
        const AnimationClip* blendFromClip = nullptr;
        float currentTime = 0.0f;
        float blendFromTime = 0.0f;
        float blendDuration = 0.0f;
        float blendElapsed = 0.0f;
        float playbackSpeed = 1.0f;
        bool looping = true;
        bool playing = false;
        bool paused = false;
    };

    // Loads glTF/GLB animation clips & skeletal skin metadata independently of static mesh loading.
    /// @brief Public class GltfAnimationLoader declared in AnimationSystem.hpp.
    class GltfAnimationLoader
    {
    public:
        static bool loadFromFile(
            const std::string& filepath,
            std::vector<AnimationClip>& outClips,
            std::vector<SkinData>& outSkins,
            std::string* errorMessage = nullptr
        );
    };

    // Frame-rate-independent procedural transform animation utilities (NOT rigid-body vehicle physics).
    namespace ProceduralAnimation
    {
        void spinLocal(Transform& transform, const Vec3& degPerSec, float dt) noexcept;
        void oscillatePosition(Transform& transform, const Vec3& basePos, const Vec3& axis, float amplitude, float frequencyHz, float elapsedTime) noexcept;
        void pulseScale(Transform& transform, const Vec3& baseScale, float amplitude, float frequencyHz, float elapsedTime) noexcept;

        // Vehicle-oriented procedural transform helpers.
        void applyWheelSpin(Transform& wheelTransform, float angularVelocityRadPerSec, float dt, const Vec3& localAxis = Vec3(1.0f, 0.0f, 0.0f)) noexcept;
        void applySteeringAngle(Transform& pivotTransform, float targetSteerDeg, float maxSteerDeg, float turnSpeedDegPerSec, float dt) noexcept;
        void applySuspensionOffset(Transform& bodyTransform, float restHeight, float targetCompression, float targetPitchDeg, float targetRollDeg, float responseRate, float dt) noexcept;
    }
}
