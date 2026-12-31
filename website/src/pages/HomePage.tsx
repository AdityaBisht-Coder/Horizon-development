import {
  ArrowRight,
  BookOpen,
  Box,
  Cpu,
  Download,
  ExternalLink,
  FileCode2,
  Gauge,
  Layers,
  ShieldCheck,
  Sparkles,
} from 'lucide-react';
import { CodeBlock } from '../components/CodeBlock';
import { StudioSchematic } from '../components/StudioSchematic';
import { PageRoute, SHOWCASE_EXAMPLES, SITE } from '../data/site';

interface HomePageProps {
  onNavigate: (route: PageRoute) => void;
}

const CS_SNIPPET = `using Horizon.Core;

namespace GameScripts
{
    public class CoinSpinner : GameBehaviour
    {
        [SerializeField] public float SpinSpeed = 115.0f;

        public override void Update(float deltaTime)
        {
            Transform.Rotate(new Vec3(0f, SpinSpeed * deltaTime, 0f));
        }
    }
}`;

export function HomePage({ onNavigate }: HomePageProps) {
  const go = (r: PageRoute) => (e: React.MouseEvent<HTMLAnchorElement>) => {
    e.preventDefault();
    onNavigate(r);
  };

  return (
    <>
      <section className="home-hero">
        <div className="container hero-grid">
          <div>
            <div className="hero-meta-row">
              <span className="pill pill-brass">{SITE.versionTag}</span>
              <span className="pill">MIT Open Source</span>
              <span className="pill">{SITE.platform}</span>
            </div>

            <div className="hero-brand-lockup">
              <img src={SITE.logo} alt="Horizon Engine emblem" />
              <span style={{ fontWeight: 700, fontSize: '1.05rem', color: 'var(--silver-bright)' }}>
                {SITE.name}
              </span>
            </div>

            <h1 className="hero-title">
              Build Beyond <span>Limits.</span>
            </h1>
            <p className="hero-sub">
              A lightweight, free, and open-source 3D game engine built in C++20 and OpenGL 3.3 Core
              with .NET 8+ CoreCLR C# scripting (C-ABI v4), optional Jolt Physics v5.7.0, and GPU
              instancing—engineered to stay fast on integrated graphics and everyday PCs.
            </p>

            <div className="hero-ctas">
              <a href="#download" onClick={go('download')} className="btn btn-primary">
                <Download size={17} />
                Download Horizon
              </a>
              <a href="#docs" onClick={go('docs')} className="btn btn-secondary">
                <BookOpen size={17} />
                Explore Documentation
              </a>
              <a href={SITE.repoUrl} target="_blank" rel="noreferrer" className="btn btn-ghost">
                GitHub
                <ExternalLink size={14} />
              </a>
            </div>

            <div className="hero-facts">
              <span><Cpu size={14} /> C++20 Native Core</span>
              <span><FileCode2 size={14} /> C# CoreCLR (C-ABI v4)</span>
              <span><Gauge size={14} /> {SITE.installerSize}</span>
            </div>
          </div>

          <StudioSchematic />
        </div>
      </section>

      <section className="section">
        <div className="container">
          <div className="eyebrow">Key Capabilities</div>
          <h2 className="section-title">Everything you need for compact 3D games—nothing you don’t.</h2>
          <p className="section-lead" style={{ marginBottom: '2rem' }}>
            No multi-gigabyte downloads, no paid seats, and no hidden runtime bloat. Every subsystem is
            lightweight, readable, and verified against automated tests.
          </p>

          <div className="grid grid-3">
            <article className="card">
              <div className="card-icon"><Sparkles size={19} /></div>
              <h3>OpenGL 3.3 Core PBR</h3>
              <p>
                Cook-Torrance GGX shading, screen-space normal mapping, PCF 3×3 directional shadows,
                skybox, ACES tone mapping, and a fast Low preset for integrated GPUs.
              </p>
            </article>
            <article className="card">
              <div className="card-icon"><FileCode2 size={19} /></div>
              <h3>Real C# CoreCLR Scripting</h3>
              <p>
                Hosts .NET 8+ dynamically via <code className="inline-code">hostfxr</code> with
                stable C-ABI v4, safe <code className="inline-code">Horizon.Core.dll</code> SDK,
                physics/vehicle telemetry APIs, and collectible ALC hot-reloading.
              </p>
            </article>
            <article className="card">
              <div className="card-icon"><Box size={19} /></div>
              <h3>Spatial-Grid Physics</h3>
              <p>
                Uniform spatial-hash broadphase, Box (AABB), Sphere, and Capsule colliders, triggers,
                32-bit layers/masks, exact raycasting, and sphere overlap queries.
              </p>
            </article>
            <article className="card">
              <div className="card-icon"><Layers size={19} /></div>
              <h3>Portable Asset Pipeline</h3>
              <p>
                Stable FNV-1a GUID registry v2 (<code className="inline-code">.hreg</code>), reusable{' '}
                <code className="inline-code">.hmat</code> PBR materials with live FBO preview,{' '}
                glTF 2.0/GLB (<code className="inline-code">cgltf</code>), PNG/JPEG (<code className="inline-code">stb_image</code>),
                and hardened BMP/TGA/PPM decoders.
              </p>
            </article>
            <article className="card">
              <div className="card-icon"><ShieldCheck size={19} /></div>
              <h3>Reliable Editor &amp; Exports</h3>
              <p>
                Pre-edit undo/redo transactions, Unsaved Changes protection, Load Error modals,
                profile-aware atomic staged exports, and rich <code className="inline-code">export_manifest.txt</code>.
              </p>
            </article>
            <article className="card">
              <div className="card-icon"><Gauge size={19} /></div>
              <h3>Built for Modest Hardware</h3>
              <p>
                Lightweight Dear ImGui editor, zero bloated third-party frameworks, 2.65 MB installer,
                async GPU Profiler, and 19/19 CTest suites passing in Release and Debug at MSVC <code className="inline-code">/W4</code>.
              </p>
            </article>
          </div>
        </div>
      </section>

      <section className="section section-alt">
        <div className="container">
          <div className="grid grid-2" style={{ alignItems: 'center', gap: '2.5rem' }}>
            <div>
              <div className="eyebrow">C++20 Core · C# Gameplay</div>
              <h2 className="section-title">Write safe gameplay without sacrificing native speed.</h2>
              <p className="section-lead" style={{ marginBottom: '1.25rem' }}>
                Engine internals stay fast and deterministic in C++20. Game scripts derive from{' '}
                <code className="inline-code">GameBehaviour</code> in pure safe C# using stable{' '}
                <code className="inline-code">uint64_t</code> entity IDs—never raw native pointers.
              </p>
              <a href="#features" onClick={go('features')} className="btn btn-secondary">
                Inspect All Features
                <ArrowRight size={16} />
              </a>
            </div>
            <div>
              <CodeBlock code={CS_SNIPPET} lang="csharp" label="examples/SkyCollectorCS/CoinSpinner.cs" />
            </div>
          </div>
        </div>
      </section>

      <section className="section">
        <div className="container">
          <div className="eyebrow">Why Horizon Engine Exists</div>
          <h2 className="section-title">Transparent, accessible, and honest by design.</h2>
          <div className="grid grid-2" style={{ marginTop: '1.75rem' }}>
            <div className="card card-static">
              <h3>Philosophy</h3>
              <p>
                Students, indie hobbyists, and programmers shouldn’t need a 40 GB download or a high-end
                workstation to learn 3D game development. Horizon prioritizes clarity, fast launch times,
                human-readable text formats, and zero paid essential features under the MIT License.
              </p>
            </div>
            <div className="card card-static">
              <h3>Latest Release — {SITE.versionTag}</h3>
              <p>
                Version {SITE.version} delivers transactional project opening with safe rollback on
                missing or corrupted startup scenes, reusable <code className="inline-code">.hmat</code> PBR
                materials with live OpenGL FBO previews and synced undo/redo, async{' '}
                <code className="inline-code">GL_TIME_ELAPSED</code> GPU profiling, 5 reproducible benchmark
                scenarios, atomic saves, and 19/19 passing automated test suites.
              </p>
            </div>
          </div>
        </div>
      </section>

      <section className="section section-alt">
        <div className="container">
          <div className="eyebrow">Official Example Projects</div>
          <h2 className="section-title">Learn directly from working scenes and scripts.</h2>
          <div className="grid grid-2" style={{ marginTop: '1.75rem' }}>
            {SHOWCASE_EXAMPLES.map((ex) => (
              <div key={ex.id} className="card">
                <span className="pill pill-brass" style={{ marginBottom: '0.7rem' }}>{ex.badge}</span>
                <h3>{ex.name}</h3>
                <p style={{ marginBottom: '1rem' }}>{ex.summary}</p>
                <div style={{ display: 'flex', gap: '0.6rem', flexWrap: 'wrap' }}>
                  <a href="#showcase" onClick={go('showcase')} className="btn btn-secondary btn-sm">
                    View Details
                  </a>
                  <a href={ex.repoPath} target="_blank" rel="noreferrer" className="btn btn-ghost btn-sm">
                    Source on GitHub <ExternalLink size={12} />
                  </a>
                </div>
              </div>
            ))}
          </div>
        </div>
      </section>

      <section className="section">
        <div className="container" style={{ textAlign: 'center' }}>
          <div className="eyebrow">Open Source &amp; Community</div>
          <h2 className="section-title" style={{ marginInline: 'auto', maxWidth: 680 }}>
            Ready to start your first project with Horizon Engine?
          </h2>
          <p className="section-lead" style={{ margin: '0 auto 1.75rem' }}>
            Download the {SITE.versionTag} Windows installer, read the official PDF handbook, or
            inspect the full C++20 and C# source code on GitHub.
          </p>
          <div style={{ display: 'flex', justifyContent: 'center', gap: '0.75rem', flexWrap: 'wrap' }}>
            <a href="#download" onClick={go('download')} className="btn btn-primary">
              <Download size={17} /> Download {SITE.versionTag}
            </a>
            <a href={SITE.handbookFile} download={SITE.handbookName} className="btn btn-secondary">
              <BookOpen size={17} /> PDF Handbook
            </a>
            <a href={SITE.repoUrl} target="_blank" rel="noreferrer" className="btn btn-ghost">
              View on GitHub <ExternalLink size={14} />
            </a>
          </div>
        </div>
      </section>
    </>
  );
}
