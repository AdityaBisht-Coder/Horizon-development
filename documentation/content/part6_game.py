"""Part VI — Build Your First Game (Chapters 22–24)."""

PART = {
    "key": "part6",
    "part_num": "Part VI",
    "title": "Build Your First Game",
    "subtitle": "Build, debug, and export a complete playable 3D collectible game using verified Horizon Engine v0.39.2 features.",
    "intro": (
        "Theory clicks when you build something real. In this part, you will build "
        "Horizon Starter: The Collectible Adventure—based directly on the verified APIs powering "
        "examples/SkyCollectorCS/—then test, debug, and export it as a standalone Windows game."
    ),
    "chapters": [
        {
            "num": 22,
            "key": "ch22",
            "title": "Project Tutorial: Horizon Starter — The Collectible Adventure",
            "blocks": [
                ("lead", "In <b>Horizon Starter: The Collectible Adventure</b>, the player navigates a sunlit floating arena, dodges a patrolling red hazard, collects glowing golden pyramids (coins), and reaches a goal beacon once all coins are collected—earning chimes, victory fanfare, and Console score updates."),
                ("diagram", "dev_workflow"),
                ("callout", "LIMITATION", "<b>Honest HUD Note:</b> Horizon v0.39.2 does <b>not</b> include a built-in in-game 2D Canvas UI overlay editor for score text. Score, lives, remaining coins, and win/lose messages are tracked on <code>GameManager</code> (visible live in the Inspector via <code>[SerializeField]</code>), logged to the Console via <code>Debug.Log</code>, and signaled audibly via <code>Audio.Play(\"coin\" / \"hit\" / \"win\" / \"lose\")</code>."),
                ("h2", "Stage 1–2 — Create Project &amp; Main Scene"),
                ("ol", [
                    "Launch Horizon Studio → <b>File → New Project...</b>",
                    "Set Name to <code>CollectibleAdventure</code>, Location to <code>Documents\\Horizon Projects</code>, Template to <b>Empty 3D (PBR)</b>, and click <b>Create Project</b>.",
                    "Open <b>File → Save Scene</b> (<code>Ctrl+S</code>) to confirm <code>scenes/main.hscene</code> saves cleanly.",
                ]),
                ("h2", "Stage 3–5 — Build Environment, Player &amp; Lighting"),
                ("ol", [
                    "Select <code>Ground</code> in the Hierarchy. Set Position <code>(0, -0.5, 0)</code>, Scale <code>(18, 1, 18)</code>, Material <code>albedoMap = grid</code>, <code>roughness = 0.72</code>, Physics <b>Enabled</b>, Type <code>Static</code>.",
                    "Select <code>SunLight</code>. Ensure Light Type is <code>Directional</code>, Intensity <code>1.25</code>, Direction <code>(-0.45, -1, -0.35)</code>.",
                    "Rename <code>BrassCube</code> (or create a Cube) to <code>Player</code>, Tag <code>player</code>, Position <code>(0, 1.4, 5.5)</code>, Scale <code>(0.9, 0.9, 0.9)</code>, Color <code>(0.18, 0.72, 1.0)</code>, Metallic <code>0.3</code>, Roughness <code>0.35</code>, Physics <b>Enabled</b>, Type <code>Dynamic</code>, Restitution <code>0.05</code>, Friction <code>0.7</code>.",
                    "Select <b>Create → Empty Object</b>, rename it to <code>GameManager</code> (Mesh = <code>None</code>).",
                ]),
                ("h2", "Stage 6–7 — Add Collectibles, Hazard &amp; Trigger Physics"),
                ("ol", [
                    "Create a <b>Pyramid</b>, name it <code>Coin_1</code>, Tag <code>coin</code>, Position <code>(0, 0.9, 1.5)</code>, Scale <code>(0.65, 0.65, 0.65)</code>, Color <code>(1.0, 0.82, 0.14)</code>, Metallic <code>0.9</code>, Roughness <code>0.22</code>. Enable Physics: Type <code>Static</code>, check <b><code>isTrigger</code></b>.",
                    "Duplicate (<code>Ctrl+D</code>) <code>Coin_1</code> into <code>Coin_2</code> at <code>(-3.2, 0.9, 2.5)</code> and <code>Coin_3</code> at <code>(3.2, 0.9, 2.5)</code>.",
                    "Create a <b>Cube</b>, name it <code>Hazard_1</code>, Tag <code>hazard</code>, Position <code>(0, 0.55, -1.0)</code>, Scale <code>(1.1, 1.1, 1.1)</code>, Color <code>(0.95, 0.22, 0.22)</code>. Enable Physics: Type <code>Kinematic</code>, check <b><code>isTrigger</code></b>.",
                    "Create a <b>Cylinder</b>, name it <code>Goal</code>, Tag <code>goal</code>, Position <code>(0, 0.5, -5.5)</code>, Scale <code>(1.2, 1.0, 1.2)</code>, Color <code>(0.77, 0.61, 0.31)</code>, Emissive Intensity <code>0.4</code>. Enable Physics: Type <code>Static</code>, check <b><code>isTrigger</code></b>.",
                ]),
                ("h2", "Stage 8–12 — Create C# Gameplay Scripts"),
                ("p", "Create the following C# scripts under <code>scripts/</code> (these match the verified <code>Horizon.Core</code> API used in <code>examples/SkyCollectorCS/</code>, extended with a Goal check):"),
                ("code", "csharp",
                 "using Horizon.Core;\n\n"
                 "namespace CollectibleAdventure\n"
                 "{\n"
                 "    public class GameManager : GameBehaviour\n"
                 "    {\n"
                 "        [SerializeField] public int Score = 0;\n"
                 "        [SerializeField] public int CoinsRemaining = 0;\n"
                 "        [SerializeField] public int Lives = 3;\n"
                 "        [SerializeField] public bool HasWon = false;\n"
                 "        [SerializeField] public bool IsGameOver = false;\n\n"
                 "        public override void Start()\n"
                 "        {\n"
                 "            Score = 0;\n"
                 "            Lives = 3;\n"
                 "            HasWon = false;\n"
                 "            IsGameOver = false;\n"
                 "            CoinsRemaining = Scene.FindAllByTag(\"coin\").Length;\n"
                 "            Debug.Log($\"Adventure started! Coins remaining: {CoinsRemaining}\");\n"
                 "        }\n\n"
                 "        public void AddCoinScore(int points)\n"
                 "        {\n"
                 "            if (HasWon || IsGameOver) return;\n"
                 "            Score += points;\n"
                 "            if (CoinsRemaining > 0) CoinsRemaining--;\n"
                 "            Audio.Play(\"coin\", 0.75f);\n"
                 "            Debug.Log($\"Coin! Score: {Score} | Left: {CoinsRemaining}\");\n"
                 "        }\n\n"
                 "        public void TryFinishAtGoal()\n"
                 "        {\n"
                 "            if (HasWon || IsGameOver) return;\n"
                 "            if (CoinsRemaining <= 0)\n"
                 "            {\n"
                 "                HasWon = true;\n"
                 "                Audio.Play(\"win\", 0.85f);\n"
                 "                Debug.Log(\"VICTORY! You collected all coins and reached the goal!\");\n"
                 "            }\n"
                 "            else\n"
                 "            {\n"
                 "                Debug.LogWarning($\"Collect {CoinsRemaining} more coin(s) before the Goal!\");\n"
                 "            }\n"
                 "        }\n\n"
                 "        public void DamagePlayer()\n"
                 "        {\n"
                 "            if (HasWon || IsGameOver) return;\n"
                 "            Lives--;\n"
                 "            Audio.Play(\"hit\", 0.8f);\n"
                 "            if (Lives <= 0)\n"
                 "            {\n"
                 "                IsGameOver = true;\n"
                 "                Audio.Play(\"lose\", 0.85f);\n"
                 "                Debug.LogWarning(\"GAME OVER!\");\n"
                 "            }\n"
                 "        }\n"
                 "    }\n"
                 "}",
                 "scripts/GameManager.cs"),
                ("code", "csharp",
                 "using Horizon.Core;\n\n"
                 "namespace CollectibleAdventure\n"
                 "{\n"
                 "    public class PlayerController : GameBehaviour\n"
                 "    {\n"
                 "        [SerializeField] public float MoveSpeed = 7.0f;\n"
                 "        [SerializeField] public float JumpForce = 8.4f;\n"
                 "        [SerializeField] public Vec3 SpawnPoint = new Vec3(0f, 1.4f, 5.5f);\n"
                 "        private GameManager gm;\n"
                 "        private float hitCooldown;\n\n"
                 "        public override void Start()\n"
                 "        {\n"
                 "            var e = Scene.FindByName(\"GameManager\");\n"
                 "            if (e.IsValid) gm = e.GetComponent<GameManager>();\n"
                 "        }\n\n"
                 "        public override void Update(float deltaTime)\n"
                 "        {\n"
                 "            if (hitCooldown > 0f) hitCooldown -= deltaTime;\n"
                 "            Vec3 dir = Vec3.Zero;\n"
                 "            if (Input.GetKey(KeyCode.W) || Input.GetKey(KeyCode.Up)) dir.Z -= 1f;\n"
                 "            if (Input.GetKey(KeyCode.S) || Input.GetKey(KeyCode.Down)) dir.Z += 1f;\n"
                 "            if (Input.GetKey(KeyCode.A) || Input.GetKey(KeyCode.Left)) dir.X -= 1f;\n"
                 "            if (Input.GetKey(KeyCode.D) || Input.GetKey(KeyCode.Right)) dir.X += 1f;\n\n"
                 "            Vec3 vel = Entity.Physics.Velocity;\n"
                 "            if (dir.LengthSquared > 0f) { dir = dir.Normalized; vel.X = dir.X * MoveSpeed; vel.Z = dir.Z * MoveSpeed; }\n"
                 "            else { vel.X *= 0.85f; vel.Z *= 0.85f; }\n\n"
                 "            if (Input.GetKeyDown(KeyCode.Space) && Entity.Physics.IsGrounded)\n"
                 "            {\n"
                 "                vel.Y = JumpForce;\n"
                 "                Audio.Play(\"jump\", 0.65f);\n"
                 "            }\n"
                 "            Entity.Physics.Velocity = vel;\n"
                 "            if (Transform.Position.Y < -6.0f) Respawn();\n"
                 "        }\n\n"
                 "        public override void OnTriggerEnter(Entity other)\n"
                 "        {\n"
                 "            if (other.Tag == \"hazard\" && hitCooldown <= 0f) Respawn();\n"
                 "            else if (other.Tag == \"goal\") gm?.TryFinishAtGoal();\n"
                 "        }\n\n"
                 "        private void Respawn()\n"
                 "        {\n"
                 "            hitCooldown = 1.0f;\n"
                 "            Transform.Position = SpawnPoint;\n"
                 "            Entity.Physics.Velocity = Vec3.Zero;\n"
                 "            gm?.DamagePlayer();\n"
                 "        }\n"
                 "    }\n"
                 "}",
                 "scripts/PlayerController.cs"),
                ("p", "Also add <code>CoinSpinner.cs</code> (spins coins and calls <code>gm?.AddCoinScore(ScoreValue)</code> inside <code>OnTriggerEnter</code> when <code>other.Tag == \"player\"</code>, hiding itself via <code>Entity self = Entity; self.IsVisible = false;</code>) and <code>HazardPatrol.cs</code> (oscillates using <code>MathF.Sin(Time.ElapsedTime * Speed + PhaseOffset) * Amplitude</code>). Both files match <code>examples/SkyCollectorCS/</code> verbatim."),
                ("h2", "Stage 13–15 — Test, Save &amp; Export"),
                ("ol", [
                    "Compile all four <code>.cs</code> files into <code>scripts/CollectibleAdventure.Scripts.dll</code> referencing <code>managed/Horizon.Core.dll</code>.",
                    "Load the DLL in the <b>C# Scripting</b> tab, attach each script to its matching entity, and save your scene (<code>Ctrl+S</code>).",
                    "Press <b>F5</b> to play! Move with <b>WASD / Arrows</b>, jump with <b>Space</b>, collect all three coins, dodge the red hazard, and touch the brass <code>Goal</code> cylinder.",
                    "Press <b>F5</b> again to return safely to Editor Mode (your scene restores automatically).",
                    "Open <b>Build &amp; Export</b>, choose <code>Release</code>, enter an export path, and click <b>Export Standalone Game</b>.",
                ]),
                ("callout", "EXPECTED", "Upon touching all 3 coins and entering the Goal trigger, the <code>win</code> fanfare plays, <code>VICTORY! You collected all coins and reached the goal!</code> logs to the Console, and <code>GameManager.HasWon</code> becomes <code>true</code>."),
            ],
        },
        {
            "num": 23,
            "key": "ch23",
            "title": "Testing and Debugging",
            "blocks": [
                ("lead", "Catching bugs early keeps game development fun. Horizon provides built-in Console logging, FPS/physics profiling, exception isolation, and missing-asset diagnostics."),
                ("h2", "23.1 Using the Console &amp; Profiler Tabs"),
                ("ul", [
                    "<b>Console Tab:</b> Color-coded timestamps (Warm Silver = Info, Antique Brass = Warning, Red = Error). Toggle <code>Auto-scroll</code> or click <code>Clear</code> before each Play Mode test.",
                    "<b>Profiler Tab:</b> Displays live FPS, Frame ms (Avg / Min / Max), object counts, draw calls, triangles, active lights, <b><code>droppedPointLights</code></b>, and <b><code>PhysicsStats</code></b> (total bodies, broadphase candidate pairs vs. all-pairs baseline, narrowphase tests, collisions, step ms).",
                    "<b>C# Exception Counter:</b> Check <b>Exceptions</b> in the <b>C# Scripting</b> tab. Managed exceptions are caught safely, never crash the engine, and include class/method/stack info.",
                ]),
                ("h2", "23.2 Common Issues Checklist"),
                ("table",
                 ["Symptom", "Likely Cause", "Fix"],
                 [
                     ["Coin does not trigger", "<code>isTrigger</code> unchecked or mismatched <code>layer</code>/<code>mask</code>", "Enable <code>isTrigger</code> on coin &amp; confirm Player Tag is <code>player</code>."],
                     ["Player falls through floor", "Floor Physics disabled or Player missing collider", "Set Floor to <code>Static</code> and Player to <code>Dynamic</code>."],
                     ["Script edits not visible", "Forgot to recompile DLL or click <b>Hot-Reload</b>", "Recompile <code>*.Scripts.dll</code>, then click <b>Hot-Reload</b>."],
                     ["Texture looks missing/stale", "Path outside project root or replaced externally", "Move asset into <code>assets/</code> and click <b>Reimport Changed</b>."],
                 ],
                 [0.28, 0.34, 0.38]),
            ],
        },
        {
            "num": 24,
            "key": "ch24",
            "title": "Exporting and Distributing Games",
            "blocks": [
                ("lead", "In v0.31.0, <b><code>BuildPipeline</code></b> performs a strict, profile-aware, <b>atomic staged export</b> so broken or half-copied builds are never reported as successful."),
                ("diagram", "export_pipeline"),
                ("h2", "24.1 Build Profiles &amp; Strict Validation"),
                ("ul", [
                    "<b><code>Development</code> profile:</b> Selects <code>build/development/Horizon.exe</code> (Debug build with symbols).",
                    "<b><code>Release</code> profile:</b> Selects <code>build/release/Horizon.exe</code> (optimized Release build).",
                    "<b>Hard validation errors:</b> Missing engine executable, missing startup scene, missing configured <code>SCRIPT_ASSEMBLY</code> DLL, or missing required managed runtime files when scripts are configured. On any error, the temporary <code>.staging-*</code> folder is deleted and the target output folder is untouched.",
                    "<b>Portable paths &amp; spaces:</b> Export output paths containing spaces and nested <code>assets/</code> subdirectories are fully supported. Generated <code>RunGame.bat</code> quotes paths safely and uses <code>cd /d \"%~dp0\"</code>.",
                ]),
                ("h2", "24.2 Exported Game Folder &amp; Manifest"),
                ("p", "A successful export contains <code>&lt;GameName&gt;.exe</code>, <code>&lt;GameName&gt;.hproj</code>, <code>asset_registry.hreg</code> (if present), your startup scene, <code>managed/</code>, your script assembly, nested <code>assets/</code>, <code>RunGame.bat</code>, and a detailed <b><code>export_manifest.txt</code></b> recording <code>EngineVersion</code>, <code>ProjectVersion</code>, <code>Profile</code>, <code>SourceExecutable</code>, <code>BuildTimestamp</code> (UTC), <code>RuntimeRequirements</code>, <code>IncludedAssetCount</code>, <code>Files</code>, and <code>Status: SUCCESS</code>."),
                ("h2", "24.3 Sharing Your Game"),
                ("p", "Zip the entire exported folder and share it. Recipients on Windows 10/11 x64 need an OpenGL 3.3 GPU and (for C# scripted games) the <b>.NET 8+ x64 Runtime</b>. They do <i>not</i> need Horizon Studio, CMake, MSVC, or the .NET SDK."),
                ("h2", "24.4 Packaging the Engine Distribution (Maintainers)"),
                ("code", "powershell",
                 "powershell -ExecutionPolicy Bypass -File scripts/package_game.ps1 -BuildDir build/release -OutputDir dist/HorizonEngine-v0.32.0\n"
                 "powershell -ExecutionPolicy Bypass -File tools/build_installer.ps1 -OverwriteExisting",
                 "Package engine snapshot & build Windows installer"),
            ],
        },
    ],
}
