"""Part V — Programming with Horizon (Chapters 19–21)."""

PART = {
    "key": "part5",
    "part_num": "Part V",
    "title": "Programming with Horizon",
    "subtitle": "Understanding the C++20 native architecture, .NET CoreCLR C# scripting, and writing your first script.",
    "intro": (
        "Horizon Engine gives you two complementary ways to build: extend the fast native engine core in "
        "C++20, or write safe, hot-reloadable gameplay behaviors in C# powered by .NET 8+ CoreCLR."
    ),
    "chapters": [
        {
            "num": 19,
            "key": "ch19",
            "title": "Understanding the C++ Engine Architecture",
            "blocks": [
                ("lead", "Horizon's native core is intentionally clean, modular, and readable. You do not need to navigate millions of lines of macros to trace how a frame reaches your monitor."),
                ("h2", "19.1 Explicit Initialization &amp; Safe Shutdown"),
                ("p", "In v0.31.0, <code>Engine</code> tracks startup progress with an explicit <code>EngineInitStage</code> enum rather than loose booleans. If any step fails (window creation, OpenGL/GLAD, ImGui, FBO, renderer, audio, or standalone project loading), <code>Engine::shutdown()</code> releases only the subsystems that actually initialized, in strict reverse order—preventing double-destruction or invalid backend calls."),
                ("code", "cpp",
                 "// Simplified from src/main.cpp\n"
                 "int main(int argc, char** argv)\n"
                 "{\n"
                 "    horizon::EngineLaunchOptions options;\n"
                 "    // Parses --game <project.hproj>, --scene <file.hscene>, --version\n"
                 "    horizon::Engine engine;\n"
                 "    if (!engine.initialize(1280, 720, horizon::getEngineTitle(), options))\n"
                 "        return 1;\n"
                 "    engine.run();\n"
                 "    return 0;\n"
                 "}",
                 "src/main.cpp entry point"),
                ("h2", "19.2 World Ownership &amp; Entity Lifetime"),
                ("p", "<code>World</code> owns every <code>GameObject</code> via <code>std::unique_ptr&lt;GameObject&gt;</code>. Never store raw <code>GameObject*</code> or <code>GameObject&amp;</code> references across undo/redo, scene loads, or Play Mode transitions—always store the stable <code>std::uint64_t</code> entity ID and look it up via <code>world.findObjectById(id)</code>. When an entity is deleted with <code>world.removeObject(id)</code>, its ID enters <code>destroyedIds</code> so future entities never alias it."),
                ("code", "cpp",
                 "// Safe ID-based lookup pattern across undo/redo or frames\n"
                 "const std::uint64_t heroId = world.createObject(\"Hero\").getId();\n"
                 "// Later (even after undo/redo or deletions):\n"
                 "if (world.isEntityAlive(heroId))\n"
                 "{\n"
                 "    if (horizon::GameObject* hero = world.findObjectById(heroId))\n"
                 "        hero->getTransform().position.y += 1.0f;\n"
                 "}",
                 "Recommended C++20 entity access pattern"),
                ("h2", "19.3 Communication Between Systems"),
                ("ul", [
                    "<b>Engine → Editor:</b> Passes an <code>EditorContext</code> struct bundling references to <code>World</code>, <code>AssetManager</code>, <code>Renderer</code>, <code>PhysicsWorld</code>, <code>AudioEngine</code>, <code>ScriptEngine</code>, <code>Profiler</code>, <code>ProjectConfig</code>, and <code>PlayableGame</code>.",
                    "<b>Engine → Renderer:</b> Reads <code>World</code> transforms, meshes, materials, and lights, draws shadow map + PBR + skybox + transparency + gizmos into either the offscreen viewport <code>Framebuffer</code> or window backbuffer.",
                    "<b>Engine → Scripting:</b> Binds an explicit <code>ScriptCallbackContext</code> containing <code>World*</code>, <code>AudioEngine*</code>, and <code>ScriptInputSnapshot*</code> before invoking managed lifecycle methods.",
                ]),
            ],
        },
        {
            "num": 20,
            "key": "ch20",
            "title": "C# Scripting",
            "blocks": [
                ("lead", "C# is Horizon Engine's primary gameplay scripting language. Rather than embedding a toy interpreter or fake code runner, Horizon dynamically hosts the <b>real .NET 8+ CoreCLR runtime</b> through <code>hostfxr</code>."),
                ("diagram", "scripting_abi"),
                ("h2", "20.1 CoreCLR Hosting &amp; C-ABI v4"),
                ("ul", [
                    "<b><code>Horizon.Core.dll</code>:</b> Pure safe C# public SDK (<code>Vec3</code>, <code>KeyCode</code>, <code>AudioChannel</code>, <code>HitResult</code>, <code>SerializeFieldAttribute</code>, <code>Entity</code>, <code>GameBehaviour</code>, <code>Transform</code>, <code>Material</code>, <code>PhysicsBody</code>, <code>Input</code>, <code>Time</code>, <code>Debug</code>, <code>Audio</code>, <code>Physics</code>, <code>Scene</code>). No <code>unsafe</code> code required in user scripts.",
                    "<b><code>Horizon.Runtime.dll</code>:</b> Managed host that bridges native C-ABI v4 function pointers (<code>kScriptingAbiVersion = 4</code>, compile-time layout checked via <code>static_assert</code> in <code>ScriptInterop.hpp</code>) and pins <code>EngineBridge</code> safely against garbage collection.",
                    "<b>No file locking:</b> User script DLLs are loaded via <code>MemoryStream</code> inside a <b>collectible <code>AssemblyLoadContext</code></b> (<code>isCollectible: true</code>), allowing recompilation while Horizon Studio runs.",
                    "<b>Validate-Before-Unload Hot-Reload (v0.31.0):</b> Reloading loads and validates the candidate assembly <i>before</i> unloading the previous ALC. If a reload fails, your previously working scripts stay intact.",
                    "<b>Exception Isolation:</b> Every managed lifecycle call is wrapped in <code>try/catch</code>. Errors are counted, logged to the Console panel with stack traces, and never crash C++ or block sibling scripts.",
                ]),
                ("h2", "20.2 Script Lifecycle Callbacks"),
                ("table",
                 ["Method", "When Called", "Typical Use"],
                 [
                     ["<code>Awake()</code>", "Immediately after scripts instantiate", "Cache starting positions (e.g., <code>HazardPatrol.origin</code>)"],
                     ["<code>Start()</code>", "After <code>Awake()</code> completes on all scripts", "Safe place for <code>Scene.FindByName</code> &amp; <code>GetComponent&lt;T&gt;()</code>"],
                     ["<code>Update(float dt)</code>", "Every frame while active", "Input polling, movement, rotation, timers"],
                     ["<code>FixedUpdate(float fdt)</code>", "Fixed physics timestep (1/60 s)", "Deterministic physics/velocity adjustments"],
                     ["<code>OnCollisionEnter(Entity)</code>", "Solid collision contact", "Impact sounds, bouncing, damage"],
                     ["<code>OnTriggerEnter(Entity)</code>", "Trigger volume overlap", "Coins, checkpoints, hazard zones"],
                     ["<code>OnDestroy()</code>", "At most once on destroy/unload", "Cleanup (guarded against duplicate firing in v0.31.0)"],
                 ],
                 [0.29, 0.34, 0.37]),
                ("h2", "20.3 Compiler Discovery Priority (v0.31.0)"),
                ("p", "<code>ScriptCompiler::findCSharpCompiler()</code> searches in strict order: (1) explicit user path via <code>setConfiguredCompilerPath()</code>, (2) <code>HORIZON_CSC</code> / <code>CSC</code> environment variables, (3) Visual Studio Build Tools / Community / Pro / Enterprise Roslyn <code>csc.exe</code>, and (4) installed <code>.NET SDK</code> Roslyn <code>csc.dll</code>."),
                ("callout", "LIMITATION", "Horizon Studio does not include a built-in breakpoint debugger. Pass <code>/debug:portable</code> PDBs (enabled by <code>ScriptCompiler</code>) and attach an external debugger such as Visual Studio, VS Code, or Rider. Also note: CoreCLR itself can only initialize once per OS process, while user script assemblies reload freely."),
            ],
        },
        {
            "num": 21,
            "key": "ch21",
            "title": "Creating Your First Script",
            "blocks": [
                ("lead", "Let's create, compile, attach, and run a real C# <code>GameBehaviour</code> script that spins an object smoothly and exposes an editable speed property in the Inspector."),
                ("h2", "21.1 Step 1 — Generate a Script Template"),
                ("p", "Open the bottom drawer in Horizon Studio, switch to the <b>C# Scripting</b> tab, type <code>SpinObject</code> into <b>New Script</b>, pick <code>Rotator</code> from the template dropdown (templates: <code>Behaviour</code>, <code>PlayerController</code>, <code>TriggerZone</code>, <code>Rotator</code>), and click <b>Create .cs</b>. Horizon creates <code>scripts/SpinObject.cs</code>."),
                ("code", "csharp",
                 "using Horizon.Core;\n\n"
                 "namespace GameScripts\n"
                 "{\n"
                 "    public class SpinObject : GameBehaviour\n"
                 "    {\n"
                 "        [SerializeField] public float SpinSpeed = 90.0f;\n\n"
                 "        public override void Update(float deltaTime)\n"
                 "        {\n"
                 "            Transform.Rotate(new Vec3(0f, SpinSpeed * deltaTime, 0f));\n"
                 "        }\n"
                 "    }\n"
                 "}",
                 "scripts/SpinObject.cs — verified Horizon.Core API"),
                ("h2", "21.2 Step 2 — Compile the Script Assembly"),
                ("p", "You can compile scripts into a <code>.dll</code> referencing <code>managed/Horizon.Core.dll</code> using Roslyn <code>csc.exe</code> (or generate a <code>.csproj</code> via <b>Build → Generate C# .csproj</b> to edit in VS Code / Visual Studio / Rider):"),
                ("code", "powershell",
                 "csc.exe /target:library /nologo /nostdlib+ /noconfig /optimize+ /debug:portable `\n"
                 "  /out:scripts\\MyGame.Scripts.dll `\n"
                 "  /reference:\"C:\\Program Files\\dotnet\\shared\\Microsoft.NETCore.App\\8.0.29\\System.Private.CoreLib.dll\" `\n"
                 "  /reference:\"C:\\Program Files\\dotnet\\shared\\Microsoft.NETCore.App\\8.0.29\\System.Runtime.dll\" `\n"
                 "  /reference:\"C:\\Program Files\\dotnet\\shared\\Microsoft.NETCore.App\\8.0.29\\netstandard.dll\" `\n"
                 "  /reference:managed\\Horizon.Core.dll `\n"
                 "  scripts\\SpinObject.cs",
                 "Example Roslyn command (adjust .NET runtime folder to match your PC)"),
                ("h2", "21.3 Step 3 — Load, Attach &amp; Test"),
                ("ol", [
                    "In the <b>C# Scripting</b> tab, enter <code>scripts/MyGame.Scripts.dll</code> in <b>Script DLL</b> and click <b>Load</b>.",
                    "Select a cube or pyramid in the <b>Hierarchy</b>.",
                    "In the <b>Inspector → C# Scripts</b> section, attach <code>GameScripts.SpinObject</code>.",
                    "Edit the reflected <code>SpinSpeed</code> field right in the Inspector (for example, <code>140</code>).",
                    "Press <b>F5 (Play Mode)</b>. The object spins immediately at 140°/s!",
                    "Modify the <code>.cs</code> file, recompile the DLL, and click <b>Hot-Reload</b>—your serialized <code>SpinSpeed</code> value is preserved.",
                ]),
                ("callout", "ERROR", "<b>\"Required C# script assembly missing\" during export or load:</b> Confirm the path in your <code>.hproj</code> (<code>SCRIPT_ASSEMBLY</code>) matches your compiled <code>.dll</code> path relative to the project root, and check the <b>C# Scripting</b> tab diagnostics for Roslyn syntax errors."),
            ],
        },
    ],
}
