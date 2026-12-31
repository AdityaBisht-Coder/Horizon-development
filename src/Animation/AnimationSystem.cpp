#include "horizon/Animation/AnimationSystem.hpp"

#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif
#include "cgltf.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace horizon
{
    namespace
    {
        constexpr float kDegToRad = 0.017453292519943295f;
        constexpr float kRadToDeg = 57.29577951308232f;
        constexpr float kTwoPi = 6.283185307179586f;

        std::size_t findKeyframeIndex(const std::vector<float>& times, float t) noexcept
        {
            if (times.size() < 2) return 0;
            const auto it = std::upper_bound(times.begin(), times.end(), t);
            if (it == times.begin()) return 0;
            const std::size_t idx = static_cast<std::size_t>(std::distance(times.begin(), it) - 1);
            return std::min(idx, times.size() - 2);
        }

        Vec3 lerpVec3(const Vec3& a, const Vec3& b, float t) noexcept
        {
            return Vec3(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t);
        }

        Vec3 cubicHermiteVec3(const Vec3& p0, const Vec3& m0, const Vec3& p1, const Vec3& m1, float t, float dt) noexcept
        {
            const float t2 = t * t;
            const float t3 = t2 * t;
            const float h00 = 2.0f * t3 - 3.0f * t2 + 1.0f;
            const float h10 = t3 - 2.0f * t2 + t;
            const float h01 = -2.0f * t3 + 3.0f * t2;
            const float h11 = t3 - t2;
            return Vec3(
                h00 * p0.x + h10 * (m0.x * dt) + h01 * p1.x + h11 * (m1.x * dt),
                h00 * p0.y + h10 * (m0.y * dt) + h01 * p1.y + h11 * (m1.y * dt),
                h00 * p0.z + h10 * (m0.z * dt) + h01 * p1.z + h11 * (m1.z * dt)
            );
        }

        Quat cubicHermiteQuat(const Quat& p0, const Quat& m0, const Quat& p1, const Quat& m1, float t, float dt) noexcept
        {
            const float t2 = t * t;
            const float t3 = t2 * t;
            const float h00 = 2.0f * t3 - 3.0f * t2 + 1.0f;
            const float h10 = t3 - 2.0f * t2 + t;
            const float h01 = -2.0f * t3 + 3.0f * t2;
            const float h11 = t3 - t2;
            Quat q{
                h00 * p0.x + h10 * (m0.x * dt) + h01 * p1.x + h11 * (m1.x * dt),
                h00 * p0.y + h10 * (m0.y * dt) + h01 * p1.y + h11 * (m1.y * dt),
                h00 * p0.z + h10 * (m0.z * dt) + h01 * p1.z + h11 * (m1.z * dt),
                h00 * p0.w + h10 * (m0.w * dt) + h01 * p1.w + h11 * (m1.w * dt)
            };
            return q.normalized();
        }

        float moveTowards(float current, float target, float maxDelta) noexcept
        {
            const float diff = target - current;
            if (std::fabs(diff) <= maxDelta) return target;
            return current + std::copysign(maxDelta, diff);
        }
    }

    Quat Quat::normalized() const noexcept
    {
        const float len2 = x * x + y * y + z * z + w * w;
        if (len2 < 1e-12f) return Quat{};
        const float inv = 1.0f / std::sqrt(len2);
        return Quat{ x * inv, y * inv, z * inv, w * inv };
    }

    Quat Quat::slerp(const Quat& a, const Quat& bRaw, float t) noexcept
    {
        const float ct = std::clamp(t, 0.0f, 1.0f);
        Quat b = bRaw;
        float dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
        if (dot < 0.0f)
        {
            dot = -dot;
            b = Quat{ -b.x, -b.y, -b.z, -b.w };
        }
        if (dot > 0.9995f)
        {
            return Quat{
                a.x + (b.x - a.x) * ct,
                a.y + (b.y - a.y) * ct,
                a.z + (b.z - a.z) * ct,
                a.w + (b.w - a.w) * ct
            }.normalized();
        }
        const float theta0 = std::acos(std::clamp(dot, -1.0f, 1.0f));
        const float theta = theta0 * ct;
        const float sinTheta = std::sin(theta);
        const float sinTheta0 = std::sin(theta0);
        const float s0 = std::cos(theta) - dot * sinTheta / sinTheta0;
        const float s1 = sinTheta / sinTheta0;
        return Quat{
            s0 * a.x + s1 * b.x,
            s0 * a.y + s1 * b.y,
            s0 * a.z + s1 * b.z,
            s0 * a.w + s1 * b.w
        }.normalized();
    }

    // Matches Horizon Mat4::fromTRS rotation order: R = Rz * Ry * Rx.
    Quat Quat::fromEulerDeg(const Vec3& eulerDeg) noexcept
    {
        const float hx = eulerDeg.x * kDegToRad * 0.5f;
        const float hy = eulerDeg.y * kDegToRad * 0.5f;
        const float hz = eulerDeg.z * kDegToRad * 0.5f;
        const float cx = std::cos(hx), sx = std::sin(hx);
        const float cy = std::cos(hy), sy = std::sin(hy);
        const float cz = std::cos(hz), sz = std::sin(hz);
        return Quat{
            sx * cy * cz - cx * sy * sz,
            cx * sy * cz + sx * cy * sz,
            cx * cy * sz - sx * sy * cz,
            cx * cy * cz + sx * sy * sz
        }.normalized();
    }

    Vec3 Quat::toEulerDeg() const noexcept
    {
        const Mat4 m = toMatrix();
        const float sinY = std::clamp(-m.m[2], -1.0f, 1.0f);
        const float ry = std::asin(sinY);
        const float cosY = std::cos(ry);
        float rx = 0.0f;
        float rz = 0.0f;
        if (std::fabs(cosY) > 1e-5f)
        {
            rx = std::atan2(m.m[6], m.m[10]);
            rz = std::atan2(m.m[1], m.m[0]);
        }
        else
        {
            rz = 0.0f;
            rx = std::atan2(-m.m[9], m.m[5]);
        }
        return Vec3(rx * kRadToDeg, ry * kRadToDeg, rz * kRadToDeg);
    }

    Mat4 Quat::toMatrix() const noexcept
    {
        const Quat q = normalized();
        const float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
        const float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
        const float wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
        Mat4 out = Mat4::identity();
        out.m[0] = 1.0f - 2.0f * (yy + zz);
        out.m[1] = 2.0f * (xy + wz);
        out.m[2] = 2.0f * (xz - wy);
        out.m[4] = 2.0f * (xy - wz);
        out.m[5] = 1.0f - 2.0f * (xx + zz);
        out.m[6] = 2.0f * (yz + wx);
        out.m[8] = 2.0f * (xz + wy);
        out.m[9] = 2.0f * (yz - wx);
        out.m[10] = 1.0f - 2.0f * (xx + yy);
        return out;
    }

    void AnimationPlayer::play(const AnimationClip* clip, bool loop, float speed) noexcept
    {
        activeClip = clip;
        blendFromClip = nullptr;
        blendDuration = 0.0f;
        blendElapsed = 0.0f;
        currentTime = 0.0f;
        blendFromTime = 0.0f;
        looping = loop;
        playbackSpeed = speed;
        playing = (clip != nullptr);
        paused = false;
    }

    void AnimationPlayer::crossFadeTo(const AnimationClip* clip, float blendDurationSec, bool loop, float speed) noexcept
    {
        if (clip == activeClip) return;
        if (!activeClip || blendDurationSec <= 1e-4f)
        {
            play(clip, loop, speed);
            return;
        }
        blendFromClip = activeClip;
        blendFromTime = currentTime;
        blendDuration = blendDurationSec;
        blendElapsed = 0.0f;
        activeClip = clip;
        currentTime = 0.0f;
        looping = loop;
        playbackSpeed = speed;
        playing = (clip != nullptr);
        paused = false;
    }

    void AnimationPlayer::pause() noexcept { paused = true; }
    void AnimationPlayer::resume() noexcept { if (activeClip) paused = false; }

    void AnimationPlayer::stop() noexcept
    {
        playing = false;
        paused = false;
        currentTime = 0.0f;
        blendFromClip = nullptr;
        blendDuration = 0.0f;
        blendElapsed = 0.0f;
    }

    void AnimationPlayer::seek(float timeSeconds) noexcept
    {
        if (!activeClip) { currentTime = 0.0f; return; }
        currentTime = sampleClipTime(*activeClip, timeSeconds, looping);
    }

    void AnimationPlayer::setSpeed(float speed) noexcept { playbackSpeed = speed; }
    void AnimationPlayer::setLooping(bool loop) noexcept { looping = loop; }

    float AnimationPlayer::getBlendWeight() const noexcept
    {
        if (!isBlending()) return 1.0f;
        return std::clamp(blendElapsed / blendDuration, 0.0f, 1.0f);
    }

    void AnimationPlayer::advance(float deltaTime) noexcept
    {
        if (!playing || paused || !activeClip) return;
        const float dt = deltaTime * playbackSpeed;
        currentTime += dt;
        if (activeClip->duration > 0.0f)
        {
            if (looping)
            {
                currentTime = sampleClipTime(*activeClip, currentTime, true);
            }
            else if (currentTime >= activeClip->duration)
            {
                currentTime = activeClip->duration;
                playing = false;
            }
            else if (currentTime < 0.0f)
            {
                currentTime = 0.0f;
                playing = false;
            }
        }
        if (blendFromClip)
        {
            blendFromTime = sampleClipTime(*blendFromClip, blendFromTime + dt, true);
            blendElapsed += std::fabs(deltaTime);
            if (blendElapsed >= blendDuration)
            {
                blendFromClip = nullptr;
                blendDuration = 0.0f;
                blendElapsed = 0.0f;
            }
        }
    }

    float AnimationPlayer::sampleClipTime(const AnimationClip& clip, float time, bool loop) noexcept
    {
        if (clip.duration <= 1e-6f) return 0.0f;
        if (!loop) return std::clamp(time, 0.0f, clip.duration);
        float w = std::fmod(time, clip.duration);
        if (w < 0.0f) w += clip.duration;
        return w;
    }

    Vec3 AnimationPlayer::sampleVec3Channel(const AnimationChannel& ch, float time) noexcept
    {
        if (ch.times.empty() || ch.vecValues.empty()) return Vec3(0.0f, 0.0f, 0.0f);
        if (ch.interpolation == AnimationInterpolation::CubicSpline)
        {
            const std::size_t kCount = ch.times.size();
            if (ch.vecValues.size() < kCount * 3) return ch.vecValues[0];
            if (time <= ch.times.front()) return ch.vecValues[1];
            if (time >= ch.times.back()) return ch.vecValues[(kCount - 1) * 3 + 1];
            const std::size_t i = findKeyframeIndex(ch.times, time);
            const float t0 = ch.times[i], t1 = ch.times[i + 1];
            const float dt = std::max(t1 - t0, 1e-6f);
            const float u = std::clamp((time - t0) / dt, 0.0f, 1.0f);
            return cubicHermiteVec3(
                ch.vecValues[i * 3 + 1], ch.vecValues[i * 3 + 2],
                ch.vecValues[(i + 1) * 3 + 1], ch.vecValues[(i + 1) * 3 + 0],
                u, dt
            );
        }
        if (time <= ch.times.front() || ch.times.size() == 1) return ch.vecValues.front();
        if (time >= ch.times.back()) return ch.vecValues.back();
        const std::size_t i = findKeyframeIndex(ch.times, time);
        if (ch.interpolation == AnimationInterpolation::Step) return ch.vecValues[i];
        const float dt = std::max(ch.times[i + 1] - ch.times[i], 1e-6f);
        const float u = std::clamp((time - ch.times[i]) / dt, 0.0f, 1.0f);
        return lerpVec3(ch.vecValues[i], ch.vecValues[i + 1], u);
    }

    Quat AnimationPlayer::sampleQuatChannel(const AnimationChannel& ch, float time) noexcept
    {
        if (ch.times.empty() || ch.quatValues.empty()) return Quat{};
        if (ch.interpolation == AnimationInterpolation::CubicSpline)
        {
            const std::size_t kCount = ch.times.size();
            if (ch.quatValues.size() < kCount * 3) return ch.quatValues[0];
            if (time <= ch.times.front()) return ch.quatValues[1].normalized();
            if (time >= ch.times.back()) return ch.quatValues[(kCount - 1) * 3 + 1].normalized();
            const std::size_t i = findKeyframeIndex(ch.times, time);
            const float t0 = ch.times[i], t1 = ch.times[i + 1];
            const float dt = std::max(t1 - t0, 1e-6f);
            const float u = std::clamp((time - t0) / dt, 0.0f, 1.0f);
            return cubicHermiteQuat(
                ch.quatValues[i * 3 + 1], ch.quatValues[i * 3 + 2],
                ch.quatValues[(i + 1) * 3 + 1], ch.quatValues[(i + 1) * 3 + 0],
                u, dt
            );
        }
        if (time <= ch.times.front() || ch.times.size() == 1) return ch.quatValues.front().normalized();
        if (time >= ch.times.back()) return ch.quatValues.back().normalized();
        const std::size_t i = findKeyframeIndex(ch.times, time);
        if (ch.interpolation == AnimationInterpolation::Step) return ch.quatValues[i].normalized();
        const float dt = std::max(ch.times[i + 1] - ch.times[i], 1e-6f);
        const float u = std::clamp((time - ch.times[i]) / dt, 0.0f, 1.0f);
        return Quat::slerp(ch.quatValues[i], ch.quatValues[i + 1], u);
    }

    void AnimationPlayer::sampleClipForNode(
        const AnimationClip* clip,
        float time,
        const std::string* nodeName,
        int nodeIndex,
        PoseSample& outPose
    ) const noexcept
    {
        if (!clip) return;
        for (const auto& ch : clip->channels)
        {
            const bool match = (nodeName && !nodeName->empty())
                ? (ch.targetNodeName == *nodeName)
                : (ch.targetNodeIndex == nodeIndex);
            if (!match) continue;
            if (ch.path == AnimationPath::Translation)
            {
                outPose.position = sampleVec3Channel(ch, time);
                outPose.hasPosition = true;
            }
            else if (ch.path == AnimationPath::Rotation)
            {
                outPose.rotation = sampleQuatChannel(ch, time);
                outPose.hasRotation = true;
            }
            else if (ch.path == AnimationPath::Scale)
            {
                outPose.scale = sampleVec3Channel(ch, time);
                outPose.hasScale = true;
            }
        }
    }

    void AnimationPlayer::sampleNodePose(const std::string& nodeName, PoseSample& outPose) const noexcept
    {
        outPose = PoseSample{};
        if (!activeClip) return;
        sampleClipForNode(activeClip, currentTime, &nodeName, -1, outPose);
        if (isBlending())
        {
            PoseSample fromPose;
            sampleClipForNode(blendFromClip, blendFromTime, &nodeName, -1, fromPose);
            const float w = getBlendWeight();
            if (fromPose.hasPosition && outPose.hasPosition)
                outPose.position = lerpVec3(fromPose.position, outPose.position, w);
            else if (fromPose.hasPosition && !outPose.hasPosition)
            { outPose.position = fromPose.position; outPose.hasPosition = true; }
            if (fromPose.hasRotation && outPose.hasRotation)
                outPose.rotation = Quat::slerp(fromPose.rotation, outPose.rotation, w);
            else if (fromPose.hasRotation && !outPose.hasRotation)
            { outPose.rotation = fromPose.rotation; outPose.hasRotation = true; }
            if (fromPose.hasScale && outPose.hasScale)
                outPose.scale = lerpVec3(fromPose.scale, outPose.scale, w);
            else if (fromPose.hasScale && !outPose.hasScale)
            { outPose.scale = fromPose.scale; outPose.hasScale = true; }
        }
    }

    void AnimationPlayer::sampleNodePose(int nodeIndex, PoseSample& outPose) const noexcept
    {
        outPose = PoseSample{};
        if (!activeClip) return;
        sampleClipForNode(activeClip, currentTime, nullptr, nodeIndex, outPose);
        if (isBlending())
        {
            PoseSample fromPose;
            sampleClipForNode(blendFromClip, blendFromTime, nullptr, nodeIndex, fromPose);
            const float w = getBlendWeight();
            if (fromPose.hasPosition && outPose.hasPosition) outPose.position = lerpVec3(fromPose.position, outPose.position, w);
            if (fromPose.hasRotation && outPose.hasRotation) outPose.rotation = Quat::slerp(fromPose.rotation, outPose.rotation, w);
            if (fromPose.hasScale && outPose.hasScale) outPose.scale = lerpVec3(fromPose.scale, outPose.scale, w);
        }
    }

    void AnimationPlayer::applyToTransform(const std::string& nodeName, Transform& transform) const noexcept
    {
        PoseSample pose;
        sampleNodePose(nodeName, pose);
        if (pose.hasPosition) transform.position = pose.position;
        if (pose.hasRotation) transform.rotation = pose.rotation.toEulerDeg();
        if (pose.hasScale) transform.scale = pose.scale;
    }

    void AnimationPlayer::computeSkinPalette(
        const SkinData& skin,
        const std::vector<PoseSample>& localJointPoses,
        std::vector<Mat4>& outGlobalJoints,
        std::vector<Mat4>& outPalette
    )
    {
        const std::size_t n = skin.joints.size();
        outGlobalJoints.resize(n);
        outPalette.resize(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto& j = skin.joints[i];
            const Vec3 pos = (i < localJointPoses.size() && localJointPoses[i].hasPosition)
                ? localJointPoses[i].position : j.bindTranslation;
            const Quat rot = (i < localJointPoses.size() && localJointPoses[i].hasRotation)
                ? localJointPoses[i].rotation : j.bindRotation;
            const Vec3 scl = (i < localJointPoses.size() && localJointPoses[i].hasScale)
                ? localJointPoses[i].scale : j.bindScale;
            const Mat4 local = Mat4::multiply(Mat4::translation(pos), Mat4::multiply(rot.toMatrix(), Mat4::scale(scl)));
            if (j.parentJointIndex >= 0 && static_cast<std::size_t>(j.parentJointIndex) < i)
                outGlobalJoints[i] = Mat4::multiply(outGlobalJoints[static_cast<std::size_t>(j.parentJointIndex)], local);
            else
                outGlobalJoints[i] = local;
            outPalette[i] = Mat4::multiply(outGlobalJoints[i], j.inverseBindMatrix);
        }
    }

    void AnimationPlayer::applyCpuSkinning(
        const std::vector<Vertex>& bindVertices,
        const std::vector<VertexSkinWeight>& weights,
        const std::vector<Mat4>& skinPalette,
        std::vector<Vertex>& outSkinnedVertices
    )
    {
        const std::size_t count = std::min(bindVertices.size(), weights.size());
        outSkinnedVertices.resize(count);
        for (std::size_t i = 0; i < count; ++i)
        {
            const Vertex& bv = bindVertices[i];
            const VertexSkinWeight& bw = weights[i];
            Vec3 pos(0.0f, 0.0f, 0.0f);
            Vec3 nrm(0.0f, 0.0f, 0.0f);
            float wSum = 0.0f;
            for (int k = 0; k < 4; ++k)
            {
                const float w = bw.weights[k];
                if (w <= 1e-6f || bw.joints[k] >= skinPalette.size()) continue;
                const Mat4& jm = skinPalette[bw.joints[k]];
                const Vec3 p = jm.transformPoint(Vec3(bv.px, bv.py, bv.pz));
                const Vec3 n = jm.transformDirection(Vec3(bv.nx, bv.ny, bv.nz));
                pos.x += p.x * w; pos.y += p.y * w; pos.z += p.z * w;
                nrm.x += n.x * w; nrm.y += n.y * w; nrm.z += n.z * w;
                wSum += w;
            }
            Vertex ov = bv;
            if (wSum > 1e-5f)
            {
                ov.px = pos.x; ov.py = pos.y; ov.pz = pos.z;
                const float nl = nrm.length();
                if (nl > 1e-5f) { ov.nx = nrm.x / nl; ov.ny = nrm.y / nl; ov.nz = nrm.z / nl; }
            }
            outSkinnedVertices[i] = ov;
        }
    }

    bool GltfAnimationLoader::loadFromFile(
        const std::string& filepath,
        std::vector<AnimationClip>& outClips,
        std::vector<SkinData>& outSkins,
        std::string* errorMessage
    )
    {
        outClips.clear();
        outSkins.clear();
        std::error_code ec;
        if (filepath.empty() || !std::filesystem::exists(filepath, ec))
        {
            if (errorMessage) *errorMessage = "glTF file not found: " + filepath;
            return false;
        }
        cgltf_options options{};
        cgltf_data* data = nullptr;
        if (cgltf_parse_file(&options, filepath.c_str(), &data) != cgltf_result_success || !data)
        {
            if (errorMessage) *errorMessage = "Failed to parse glTF animation file.";
            return false;
        }
        struct Cleanup { cgltf_data* d; ~Cleanup() { if (d) cgltf_free(d); } } cleanup{ data };
        if (cgltf_load_buffers(&options, data, filepath.c_str()) != cgltf_result_success)
        {
            if (errorMessage) *errorMessage = "Failed to load glTF animation buffers.";
            return false;
        }

        // Load skins (joint hierarchies + inverse bind matrices).
        outSkins.reserve(static_cast<std::size_t>(data->skins_count));
        for (cgltf_size s = 0; s < data->skins_count; ++s)
        {
            const cgltf_skin& src = data->skins[s];
            SkinData skin;
            skin.name = src.name ? src.name : ("Skin_" + std::to_string(s));
            std::unordered_map<const cgltf_node*, int> nodeToJoint;
            skin.joints.reserve(static_cast<std::size_t>(src.joints_count));
            for (cgltf_size j = 0; j < src.joints_count; ++j)
            {
                const cgltf_node* jn = src.joints[j];
                if (!jn) continue;
                nodeToJoint[jn] = static_cast<int>(skin.joints.size());
                SkinJoint sj;
                sj.name = jn->name ? jn->name : ("Joint_" + std::to_string(j));
                if (jn->has_translation) sj.bindTranslation = Vec3(jn->translation[0], jn->translation[1], jn->translation[2]);
                if (jn->has_rotation) sj.bindRotation = Quat{ jn->rotation[0], jn->rotation[1], jn->rotation[2], jn->rotation[3] }.normalized();
                if (jn->has_scale) sj.bindScale = Vec3(jn->scale[0], jn->scale[1], jn->scale[2]);
                if (src.inverse_bind_matrices && j < src.inverse_bind_matrices->count)
                {
                    float mat[16];
                    cgltf_accessor_read_float(src.inverse_bind_matrices, j, mat, 16);
                    for (int k = 0; k < 16; ++k) sj.inverseBindMatrix.m[k] = mat[k];
                }
                skin.joints.push_back(std::move(sj));
            }
            for (cgltf_size j = 0; j < src.joints_count && j < skin.joints.size(); ++j)
            {
                const cgltf_node* jn = src.joints[j];
                if (jn && jn->parent)
                {
                    const auto it = nodeToJoint.find(jn->parent);
                    if (it != nodeToJoint.end()) skin.joints[j].parentJointIndex = it->second;
                }
            }
            outSkins.push_back(std::move(skin));
        }

        // Load animation clips, channels & samplers.
        outClips.reserve(static_cast<std::size_t>(data->animations_count));
        for (cgltf_size a = 0; a < data->animations_count; ++a)
        {
            const cgltf_animation& src = data->animations[a];
            AnimationClip clip;
            clip.name = src.name ? src.name : ("Clip_" + std::to_string(a));
            for (cgltf_size c = 0; c < src.channels_count; ++c)
            {
                const cgltf_animation_channel& ch = src.channels[c];
                if (!ch.sampler || !ch.sampler->input || !ch.sampler->output || !ch.target_node) continue;
                AnimationChannel dst;
                dst.targetNodeName = ch.target_node->name ? ch.target_node->name : "";
                if (data->nodes)
                {
                    dst.targetNodeIndex = static_cast<int>(ch.target_node - data->nodes);
                }
                if (ch.target_path == cgltf_animation_path_type_translation) dst.path = AnimationPath::Translation;
                else if (ch.target_path == cgltf_animation_path_type_rotation) dst.path = AnimationPath::Rotation;
                else if (ch.target_path == cgltf_animation_path_type_scale) dst.path = AnimationPath::Scale;
                else continue;

                if (ch.sampler->interpolation == cgltf_interpolation_type_step) dst.interpolation = AnimationInterpolation::Step;
                else if (ch.sampler->interpolation == cgltf_interpolation_type_cubic_spline) dst.interpolation = AnimationInterpolation::CubicSpline;
                else dst.interpolation = AnimationInterpolation::Linear;

                const cgltf_accessor* inAcc = ch.sampler->input;
                const cgltf_accessor* outAcc = ch.sampler->output;
                dst.times.resize(static_cast<std::size_t>(inAcc->count));
                for (cgltf_size k = 0; k < inAcc->count; ++k)
                {
                    float t = 0.0f;
                    cgltf_accessor_read_float(inAcc, k, &t, 1);
                    dst.times[k] = t;
                    if (t > clip.duration) clip.duration = t;
                }
                if (dst.path == AnimationPath::Rotation)
                {
                    dst.quatValues.resize(static_cast<std::size_t>(outAcc->count));
                    for (cgltf_size k = 0; k < outAcc->count; ++k)
                    {
                        float q[4] = { 0, 0, 0, 1 };
                        cgltf_accessor_read_float(outAcc, k, q, 4);
                        dst.quatValues[k] = Quat{ q[0], q[1], q[2], q[3] };
                    }
                }
                else
                {
                    dst.vecValues.resize(static_cast<std::size_t>(outAcc->count));
                    for (cgltf_size k = 0; k < outAcc->count; ++k)
                    {
                        float v[3] = { 0, 0, 0 };
                        cgltf_accessor_read_float(outAcc, k, v, 3);
                        dst.vecValues[k] = Vec3(v[0], v[1], v[2]);
                    }
                }
                clip.channels.push_back(std::move(dst));
            }
            if (!clip.channels.empty()) outClips.push_back(std::move(clip));
        }
        if (errorMessage) errorMessage->clear();
        return true;
    }

    namespace ProceduralAnimation
    {
        void spinLocal(Transform& transform, const Vec3& degPerSec, float dt) noexcept
        {
            transform.rotation.x += degPerSec.x * dt;
            transform.rotation.y += degPerSec.y * dt;
            transform.rotation.z += degPerSec.z * dt;
        }

        void oscillatePosition(Transform& transform, const Vec3& basePos, const Vec3& axis, float amplitude, float frequencyHz, float elapsedTime) noexcept
        {
            const float offset = std::sin(elapsedTime * frequencyHz * kTwoPi) * amplitude;
            transform.position = basePos + axis * offset;
        }

        void pulseScale(Transform& transform, const Vec3& baseScale, float amplitude, float frequencyHz, float elapsedTime) noexcept
        {
            const float s = 1.0f + std::sin(elapsedTime * frequencyHz * kTwoPi) * amplitude;
            transform.scale = Vec3(baseScale.x * s, baseScale.y * s, baseScale.z * s);
        }

        void applyWheelSpin(Transform& wheelTransform, float angularVelocityRadPerSec, float dt, const Vec3& localAxis) noexcept
        {
            const float degDelta = angularVelocityRadPerSec * kRadToDeg * dt;
            wheelTransform.rotation.x += localAxis.x * degDelta;
            wheelTransform.rotation.y += localAxis.y * degDelta;
            wheelTransform.rotation.z += localAxis.z * degDelta;
        }

        void applySteeringAngle(Transform& pivotTransform, float targetSteerDeg, float maxSteerDeg, float turnSpeedDegPerSec, float dt) noexcept
        {
            const float clampedTarget = std::clamp(targetSteerDeg, -std::fabs(maxSteerDeg), std::fabs(maxSteerDeg));
            pivotTransform.rotation.y = moveTowards(pivotTransform.rotation.y, clampedTarget, std::max(0.0f, turnSpeedDegPerSec) * dt);
        }

        void applySuspensionOffset(Transform& bodyTransform, float restHeight, float targetCompression, float targetPitchDeg, float targetRollDeg, float responseRate, float dt) noexcept
        {
            const float blend = 1.0f - std::exp(-std::max(0.01f, responseRate) * std::max(0.0f, dt));
            const float targetY = restHeight - targetCompression;
            bodyTransform.position.y += (targetY - bodyTransform.position.y) * blend;
            bodyTransform.rotation.x += (targetPitchDeg - bodyTransform.rotation.x) * blend;
            bodyTransform.rotation.z += (targetRollDeg - bodyTransform.rotation.z) * blend;
        }
    }
}
