# Tutorial 1: Building a C# Collectible Game (`SkyCollectorCS`)

In this tutorial you will inspect, tweak, play, and export a complete playable C# game using Horizon Engine's public sample project `examples/SkyCollectorCS/`.

**What you will use (all public, MIT-licensed):**
- `examples/SkyCollectorCS/SkyCollectorCS.hproj`
- `examples/SkyCollectorCS/sky_collector_cs.hscene`
- `examples/SkyCollectorCS/PlayerController.cs`
- `examples/SkyCollectorCS/CoinSpinner.cs`
- `examples/SkyCollectorCS/HazardPatrol.cs`
- `examples/SkyCollectorCS/GameManager.cs`

---

## Step 1: Launch the Project in Horizon Studio

From the repository root:

```powershell
.\build\release\Horizon.exe --project examples\SkyCollectorCS\SkyCollectorCS.hproj
```

*(Note: `SkyCollectorCS.hproj` lists `ENGINE_VERSION "0.32.0"` because it is a backward-compatible sample project; Horizon Engine `v0.39.2` opens it directly.)*

Alternatively, double-click `Horizon.exe` and use **File → Open Project...** to select `examples/SkyCollectorCS/SkyCollectorCS.hproj`.

---

## Step 2: Inspect the Scene Hierarchy

In the **Hierarchy** panel (`Ctrl+1`), notice how responsibilities map to entities:

- **Player** (tagged `"player"`): physics collider + `SkyCollectorCS.PlayerController`.
- **Coins** (tagged `"coin"`): trigger colliders + `SkyCollectorCS.CoinSpinner`.
- **Hazards** (tagged `"hazard"`): moving obstacles + `SkyCollectorCS.HazardPatrol`.
- **GameManager** (named `"GameManager"`): central state + `SkyCollectorCS.GameManager`.

---

## Step 3: Understand the Four Scripts

### `GameManager.cs` — Score, Lives & Built-in Audio

On `Start()`, `GameManager` counts every coin in the scene via `Scene.FindAllByTag("coin").Length`. Whenever a coin is collected or the player takes damage, it plays built-in procedural SFX (`"coin"`, `"win"`, `"hit"`, `"lose"`) and logs status messages to the Console.

```csharp
CoinsRemaining = Scene.FindAllByTag("coin").Length;
Debug.Log($"SkyCollectorCS GameManager started! Coins to collect: {CoinsRemaining}");
```

### `PlayerController.cs` — Movement, Jump & Respawn

`PlayerController` reads keyboard state (`WASD` / Arrow keys + `Space`), checks `Entity.Physics.IsGrounded` before jumping, plays `"jump"`, and respawns at `SpawnPoint` if the player falls below `Y < -6.0f` or triggers a `"hazard"` entity.

```csharp
if (Input.GetKeyDown(KeyCode.Space) && Entity.Physics.IsGrounded)
{
    vel.Y = JumpForce;
    Audio.Play("jump", 0.65f);
}
```

### `CoinSpinner.cs` — Rotation & Trigger Pickup

```csharp
[SerializeField] public float SpinSpeed = 115.0f;
[SerializeField] public int ScoreValue = 100;
```

In `OnTriggerEnter(Entity other)`, it ignores non-`"player"` contacts, hides itself (`Entity.IsVisible = false`), and calls `gameManager?.AddCoinScore(ScoreValue)`.

### `HazardPatrol.cs` — Sinusoidal Motion

Caches its starting `origin` in `Awake()` and oscillates smoothly along the X axis using `MathF.Sin(Time.ElapsedTime * Speed + PhaseOffset) * Amplitude`.

---

## Step 4: Tune Gameplay via `[SerializeField]`

1. Select the **Player** entity in the Hierarchy.
2. In the **Inspector → C# Scripts** section (`Ctrl+2`), adjust:
   - `MoveSpeed` (default `7.0`)
   - `JumpForce` (default `8.4`)
   - `SpawnPoint` (default `(0, 1.4, 5.5)`)
3. Select a coin entity and adjust `SpinSpeed` or `ScoreValue`.
4. Save the scene (`Ctrl+S`). Horizon writes your tweaked fields into `HORIZON_SCENE 2` (`SCRIPT` / `SCRIPT_FIELD` lines) and preserves them across C# hot-reloads.

---

## Step 5: Playtest (`F5`)

1. Press **`F5`** (or click **Play**) to enter Play mode.
2. Move with `WASD` or Arrow keys and jump with `Space`.
3. Watch the **Console** panel for score, remaining coin count, lives, and victory/game-over logs.
4. Press **`F5`** again to stop and return to your edited scene state.

---

## Step 6: Run or Export as a Standalone Game

To launch the sample directly without editor chrome:

```powershell
.\build\release\Horizon.exe --game examples\SkyCollectorCS\SkyCollectorCS.hproj
```

To package it for sharing, open the **Build & Export** tab in the bottom drawer (`Ctrl+3`) and export using the `Release` profile. Horizon performs strict validation, copies `Horizon.exe`, `managed/`, `.hproj`, scene, `asset_registry.hreg`, and `scripts/SkyCollectorCS.Scripts.dll` atomically into your target directory, and writes `export_manifest.txt` and `RunGame.bat`.

---

## Next Steps

- [Tutorial 2: Importing GLB Models & Authoring PBR `.hmat` Materials](02-glb-and-pbr-materials.md)
- [C# Scripting Guide (`Horizon.Core`, ABI v4)](../developer-guide/csharp-scripting.md)
- [Projects & Export Manual](../manual/projects-and-export.md)
