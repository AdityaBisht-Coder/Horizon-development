# Horizon Engine — Animation System (`v0.37.5`)

**Headers:** [AnimationSystem.hpp](file:///C:/Users/msbis/OneDrive/Desktop/ProjectHorizon/include/horizon/Animation/AnimationSystem.hpp)  
**Source:** [AnimationSystem.cpp](file:///C:/Users/msbis/OneDrive/Desktop/ProjectHorizon/src/Animation/AnimationSystem.cpp)

## Architecture Overview

Horizon Engine separates animation into three modular layers:

1. **Keyframe Clips & Evaluator (`AnimationClip`, `AnimationChannel`, `AnimationPlayer`)**
   - Supports `Translation` (`Vec3`), `Rotation` (`Quat`, SLERP), and `Scale` (`Vec3`).
   - Supports `Step`, `Linear`, and `CubicSpline` (Hermite) interpolation.
   - `AnimationPlayer` handles `play()`, `pause()`, `resume()`, `stop()`, `seek()`, `setSpeed()`, `setLooping()`, and `crossFadeTo()` blending between two clips with **zero heap allocations** inside `advance()`.
   - `Quat` matches Horizon's exact `Mat4::fromTRS = T * Rz * Ry * Rx * S` Euler convention.

2. **Skeletal Skinning (`SkinData`, `SkinJoint`, `VertexSkinWeight`)**
   - `GltfAnimationLoader::loadFromFile()` parses glTF `animations`, `samplers`, `channels`, and `skins` (joint hierarchies + inverse bind matrices) via `cgltf`.
   - `AnimationPlayer::computeSkinPalette()` and `AnimationPlayer::applyCpuSkinning()` provide portable CPU linear blend skinning compatible with OpenGL 3.3 Core and integrated GPUs.
   - *Honest note on project assets:* All 16 downloaded `.glb` files in `Game assets/` contain **0 animations and 0 skins**. `GltfAnimationLoader` is verified against a controlled synthetic animated glTF test fixture in `AnimationAndCameraV373Test`.

3. **Procedural Transform Animation (`ProceduralAnimation` C++ / `ProceduralAnim` C#)**
   - Frame-rate-independent helpers for objects that have no imported keyframes:
     - `spinLocal(transform, degPerSec, dt)`
     - `oscillatePosition(transform, basePos, axis, amplitude, frequencyHz, elapsedTime)`
     - `pulseScale(transform, baseScale, amplitude, frequencyHz, elapsedTime)`
     - `applyWheelSpin(wheelTransform, angularVelocityRadPerSec, dt, localAxis)`
     - `applySteeringAngle(pivotTransform, targetSteerDeg, maxSteerDeg, turnSpeedDegPerSec, dt)`
     - `applySuspensionOffset(bodyTransform, restHeight, targetCompression, targetPitchDeg, targetRollDeg, responseRate, dt)`
   - **Important distinction:** These are **transform-based visual animation helpers**, not a rigid-body tire-force vehicle physics solver.

## Example (C++)

```cpp
std::vector<horizon::AnimationClip> clips;
std::vector<horizon::SkinData> skins;
std::string err;
if (horizon::GltfAnimationLoader::loadFromFile("assets/models/rig.gltf", clips, skins, &err) && !clips.empty()) {
    horizon::AnimationPlayer player;
    player.play(&clips[0], /*loop=*/true, /*speed=*/1.0f);
    player.advance(deltaTime);
    player.applyToTransform("AnimBone", targetObject.getTransform());
}
```
