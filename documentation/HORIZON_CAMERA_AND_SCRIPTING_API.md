# Horizon Engine — Camera & C# Scripting API (`v0.37.5`, ABI v3)

All C# scripts compile against `Horizon.Core.dll` and run inside the CoreCLR host (`Horizon.Runtime.dll`) via a stable `uint64_t` entity-ID C ABI (**ABI v3**). No raw native pointers are exposed to user scripts.

## New & Extended APIs in `v0.37.3+`

### `Horizon.Core.Camera`
| Member | Type / Signature | Description |
| :--- | :--- | :--- |
| `Position` | `Vec3` (get/set) | World-space camera position. |
| `Rotation` | `Vec3` (get/set) | `(pitch, yaw, 0)` in degrees. |
| `FieldOfView` | `float` (get/set) | Vertical FOV in degrees (clamped `15°–120°`). |
| `Forward` / `Right` | `Vec3` (get) | Normalized camera basis vectors. |
| `ProjectionMode` | `CameraProjectionMode` | `Perspective` (0) or `Orthographic` (1). |
| `OrthoSize` | `float` (get/set) | Orthographic vertical height (`>= 0.5`). |
| `LookAt(Vec3 target)` | `void` | Orients camera toward a world-space point. |
| `FollowTarget(targetPos, offset, lookHeight, smoothFactor, dt)` | `void` | Smooth exponential third-person chase camera. |

### `Horizon.Core.Input`
| Member | Signature | Description |
| :--- | :--- | :--- |
| `GetKey` / `GetKeyDown` / `GetKeyUp` | `bool (KeyCode)` | Keyboard state queries. |
| `GetMouseButton(int button)` | `bool` | Left (0), Right (1), Middle (2). |
| `MousePosition` | `Vec3` | Cursor screen position `(x, y, 0)`. |
| `MouseDelta` | `Vec3` | Frame delta `(dx, dy, 0)`. |
| `MouseScroll` | `float` | Vertical scroll wheel delta. |
| `GetAxis(string name)` | `float` | `"Horizontal"` (`A`/`D`/`Left`/`Right`), `"Vertical"` (`W`/`S`/`Up`/`Down`), `"Mouse X"`, `"Mouse Y"`, `"Mouse ScrollWheel"`. |

### `Transform` & `Entity` Hierarchy
- `Transform.WorldPosition` (`Vec3`, read-only): Computed through parent chain via `World::getWorldPosition()`.
- `Entity.Parent` (`Entity`, get/set): Safe hierarchy reparenting via `World::reparentObject()`.
- `Entity.FindChildByName(string name)`: Locates direct child entities (e.g., wheel pivots under a vehicle root).

### `Horizon.Core.ProceduralAnim`
- `Lerp(a, b, t)`, `MoveTowards(current, target, maxDelta)`, `LerpAngle(aDeg, bDeg, t)`, `SpinLocal(entity, degreesPerSec, dt)`.

## Working C# Example (Chase Camera & Wheel Spin)

```csharp
using Horizon.Core;

public class ShowcaseRigController : GameBehaviour
{
    public float FollowDistance = 6.0f;
    public float FollowHeight = 2.6f;

    public override void Update(float dt)
    {
        float throttle = Input.GetAxis("Vertical");
        float steer = Input.GetAxis("Horizontal");

        // Spin child wheels procedurally (separate pivot for front steering avoids Euler gimbal wobble).
        Entity wheelFL = Entity.FindChildByName("WheelFL");
        if (wheelFL.IsValid)
        {
            ProceduralAnim.SpinLocal(wheelFL, new Vec3(throttle * 360f, 0f, 0f), dt);
        }

        // Smooth third-person chase camera.
        Camera.FieldOfView = 58f;
        Camera.FollowTarget(
            Transform.WorldPosition,
            new Vec3(steer * 0.6f, FollowHeight, -FollowDistance),
            lookHeight: 0.9f,
            smoothFactor: 8.0f,
            dt: dt
        );
    }
}
```
