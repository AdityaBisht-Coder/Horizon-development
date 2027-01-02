import { useState } from 'react';
import {
  ArrowRight,
  BookOpen,
  Code2,
  Download,
  ExternalLink,
  GitBranch,
  Maximize2,
  ShieldCheck,
  Terminal,
} from 'lucide-react';
import { ArchitectureDiagram } from '../components/ArchitectureDiagram';
import { CodeBlock } from '../components/CodeBlock';
import { ScreenshotLightbox } from '../components/ScreenshotLightbox';
import {
  DOC_PORTAL_LINKS,
  PageRoute,
  SITE,
  VERIFIED_SCREENSHOTS,
  VerifiedScreenshot,
} from '../data/site';

interface HomePageProps {
  onNavigate: (route: PageRoute) => void;
}

const CS_SNIPPET = `using Horizon.Core;

namespace SkyCollectorCS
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

const BUILD_SNIPPET = `git clone https://github.com/AdityaBisht-Coder/Horizon-development.git
cd Horizon-development

# Configure & build Release (Jolt v5.7.0 ON, FMOD OFF — pure MIT build)
cmake -S . -B build/release_nofmod -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DHORIZON_ENABLE_FMOD=OFF
cmake --build build/release_nofmod --target Horizon

# Launch Horizon Studio (add --physics jolt to use Jolt v5.7.0)
.\\build\\release_nofmod\\Horizon.exe

# Run the included C# reference project
.\\build\\release_nofmod\\Horizon.exe --game examples\\SkyCollectorCS\\SkyCollectorCS.hproj`;

const SUBSYSTEM_SHOWCASE = [
  {
    title: 'Rendering Architecture',
    tag: 'GL 3.3 Core',
    body: 'Forward PBR pipeline with GPU InstancedGroup batches, Gribb–Hartmann frustum culling, and multi-level LODGroup hysteresis built for integrated GPUs.',
  },
  {
    title: 'Materials & PBR',
    tag: '.hmat',
    body: 'Cook-Torrance GGX shading, normal/emissive/AO maps, alpha cutoff & blending, KHR_materials_pbrSpecularGlossiness import, and live FBO previews.',
  },
  {
    title: 'Lighting & Shadows',
    tag: 'PCF 3×3',
    body: 'Texel-snapped directional depth shadow mapping (1024px / 2048px), up to 8 active point lights, Radiance .hdr skyboxes, and height-based FogSettings.',
  },
  {
    title: 'Post-Processing',
    tag: 'Scoped',
    body: 'ACES filmic tone mapping and optional single-pass bright-threshold Soft Glow. Multi-pass separable HDR bloom, SSAO, and SSR are deferred.',
  },
  {
    title: 'Physics Integration',
    tag: 'Dual Backend',
    body: 'Built-in spatial-hash AABB/Sphere/Capsule PhysicsWorld (default) plus pinned Jolt Physics v5.7.0 (ON by default, selected via --physics jolt).',
  },
  {
    title: 'Audio Architecture',
    tag: '32-Voice 3D',
    body: '44.1 kHz stereo WaveOut software mixer with 3D spatial attenuation/panning and Windows Media Foundation decoding. Optional FMOD adapter stays OFF.',
  },
  {
    title: 'Animation',
    tag: 'C++ Library',
    body: 'AnimationSystem supports quaternion keyframes, glTF animation loading, crossfading, and CPU skinning in C++ and CTest (Editor wiring planned).',
  },
  {
    title: 'Scripting',
    tag: 'C-ABI v4',
    body: 'Dynamic .NET 8+ CoreCLR host via hostfxr with safe Horizon.Core APIs, serialized fields, vehicle telemetry, and validate-before-unload hot-reload.',
  },
  {
    title: 'World Generation',
    tag: 'C++ Library',
    body: 'Modular src/WorldGen/ library for deterministic chunk streaming, biome/noise sampling, road networks, and .hmap MapRegistry configs.',
  },
  {
    title: 'Editor & Viewport',
    tag: 'ImGui',
    body: 'Horizon Studio provides resizable split panes, Hierarchy parenting, mixed-value Inspector, Möller–Trumbore ray picking, and Move/Rotate/Scale gizmos.',
  },
  {
    title: 'Asset Management',
    tag: 'Registry v2',
    body: 'Portable relative paths, stable FNV-1a GUIDs (.hreg), .obj/.gltf/.glb import (cgltf), PNG/JPG/BMP/TGA/PPM/.hdr textures, and transactional opens.',
  },
  {
    title: 'Performance Profiling',
    tag: 'Async GPU',
    body: 'Non-blocking GL_TIME_ELAPSED query ring separating Shadow and Main GPU time, 2×2 real-time graphs, 5 quality presets, and --run-benchmarks export.',
  },
];

export function HomePage({ onNavigate }: HomePageProps) {
  const [activeShotIdx, setActiveShotIdx] = useState(0);
  const [lightboxShot, setLightboxShot] = useState<VerifiedScreenshot | null>(null);

  const activeShot = VERIFIED_SCREENSHOTS[activeShotIdx];

  const go = (r: PageRoute) => (e: React.MouseEvent<HTMLAnchorElement>) => {
    e.preventDefault();
    onNavigate(r);
  };

  return (
    <>
      {/* A. Hero Section */}
      <section className="home-hero">
        <div className="container hero-grid">
          <div>
            <div className="hero-meta-row">
              <span className="pill pill-brass">{SITE.versionTag}</span>
              <span className="pill">{SITE.coreLang}</span>
              <span className="pill">{SITE.graphicsApi}</span>
              <span className="pill">MIT License</span>
            </div>

            <h1 className="hero-title">HORIZON ENGINE</h1>
            <p className="hero-motto">{SITE.motto}</p>
            <p className="hero-sub">
              A free, open-source C++20 game engine and desktop editor from{' '}
              <strong style={{ color: 'var(--text-bright)' }}>{SITE.brand}</strong>. Combines
              OpenGL 3.3 Core PBR rendering, a responsive native editor, Jolt Physics v5.7.0, and
              .NET 8+ CoreCLR C# scripting without multi-gigabyte bloat.
            </p>

            <div className="hero-ctas">
              <a href="#features" onClick={go('features')} className="btn btn-primary">
                Explore the Engine
                <ArrowRight size={15} />
              </a>
              <a href="#docs" onClick={go('docs')} className="btn btn-secondary">
                <BookOpen size={15} />
                View Documentation
              </a>
              <a href={SITE.repoUrl} target="_blank" rel="noreferrer" className="btn btn-ghost">
                GitHub
                <ExternalLink size={13} />
              </a>
            </div>

            <div className="hero-spec-strip" aria-label="Core specifications">
              <div>
                <span className="hero-spec-label">Editor</span>
                <span className="hero-spec-value">Horizon Studio</span>
              </div>
              <div>
                <span className="hero-spec-label">Scripting</span>
                <span className="hero-spec-value">C# · C-ABI v4</span>
              </div>
              <div>
                <span className="hero-spec-label">Physics</span>
                <span className="hero-spec-value">Horizon + Jolt 5.7</span>
              </div>
            </div>
          </div>

          <div>
            <div className="capture-frame">
              <div className="capture-bar">
                <span className="capture-bar-title">{activeShot.title}</span>
                <span>{activeShot.version}</span>
              </div>
              <button
                type="button"
                className="capture-img-btn"
                onClick={() => setLightboxShot(activeShot)}
                aria-label={`Inspect ${activeShot.title} at full resolution`}
              >
                <img src={activeShot.src} alt={activeShot.alt} />
                <span className="capture-expand-hint">
                  <Maximize2 size={11} /> Inspect
                </span>
              </button>
              <div className="capture-tabs" role="tablist" aria-label="Horizon Studio screenshots">
                {VERIFIED_SCREENSHOTS.map((shot, idx) => (
                  <button
                    key={shot.id}
                    type="button"
                    role="tab"
                    aria-selected={idx === activeShotIdx}
                    className={`capture-tab${idx === activeShotIdx ? ' active' : ''}`}
                    onClick={() => setActiveShotIdx(idx)}
                  >
                    {shot.shortLabel}
                  </button>
                ))}
              </div>
            </div>
            <p className="capture-caption">{activeShot.caption}</p>
          </div>
        </div>
      </section>

      {/* B & C. Engine Showcase / Verified Capabilities */}
      <section className="section">
        <div className="container">
          <div className="section-head">
            <div>
              <div className="eyebrow">Engine Showcase · Verified in {SITE.versionTag}</div>
              <h2 className="section-title">Twelve core subsystems, accurately scoped.</h2>
              <p className="section-lead">
                Every capability below is verified directly against the current repository source
                tree and automated tests. Library-only and scoped features are labeled honestly.
              </p>
            </div>
            <a href="#features" onClick={go('features')} className="btn btn-secondary btn-sm">
              Full Feature Matrix <ArrowRight size={14} />
            </a>
          </div>

          <div className="subsystem-grid">
            {SUBSYSTEM_SHOWCASE.map((item) => (
              <article key={item.title} className="subsystem-cell">
                <h3>
                  <span>{item.title}</span>
                  <span className="sub-tag">{item.tag}</span>
                </h3>
                <p>{item.body}</p>
              </article>
            ))}
          </div>
        </div>
      </section>

      {/* Technical Highlight: C++20 Core + C# Scripting */}
      <section className="section section-alt">
        <div className="container">
          <div className="grid grid-2" style={{ alignItems: 'center', gap: '2.25rem' }}>
            <div>
              <div className="eyebrow">Native Core · Managed Gameplay</div>
              <h2 className="section-title">C++20 performance with safe, hot-reloadable C#.</h2>
              <p className="section-lead" style={{ marginBottom: '1rem' }}>
                Engine rendering, physics, audio, and asset I/O execute in C++20. Gameplay scripts
                inherit from <code className="inline-code">GameBehaviour</code> inside a dynamic
                .NET 8+ CoreCLR host over versioned <code className="inline-code">C-ABI v4</code>,
                using tombstone-protected <code className="inline-code">uint64_t</code> entity IDs
                instead of raw pointers.
              </p>
              <p style={{ fontSize: '0.88rem', color: 'var(--text-muted)', margin: '0 0 1.2rem' }}>
                Candidate DLLs are loaded and validated from memory inside a collectible{' '}
                <code className="inline-code">AssemblyLoadContext</code> before replacing live
                scripts—preventing a compile error from crashing an active session.
              </p>
              <a href="#docs" onClick={go('docs')} className="btn btn-secondary btn-sm">
                <Code2 size={14} /> Read Scripting SDK Guide
              </a>
            </div>
            <div>
              <CodeBlock
                code={CS_SNIPPET}
                lang="csharp"
                label="examples/SkyCollectorCS/CoinSpinner.cs"
              />
            </div>
          </div>
        </div>
      </section>

      {/* D. Horizon Studio */}
      <section className="section">
        <div className="container">
          <div className="section-head">
            <div>
              <div className="eyebrow">Desktop Editor</div>
              <h2 className="section-title">Horizon Studio</h2>
              <p className="section-lead">
                Built with Dear ImGui v1.91.9b in Graphite, Dark Charcoal, Antique Brass, and Warm
                Silver. All images below are genuine captures from this repository—click any frame
                to inspect at full resolution.
              </p>
            </div>
            <a href="#showcase" onClick={go('showcase')} className="btn btn-ghost btn-sm">
              View Showcase &amp; Examples <ArrowRight size={14} />
            </a>
          </div>

          <div className="grid grid-2">
            {VERIFIED_SCREENSHOTS.map((shot) => (
              <article key={shot.id} className="studio-card">
                <button
                  type="button"
                  className="capture-img-btn"
                  onClick={() => setLightboxShot(shot)}
                  aria-label={`Open full-size screenshot: ${shot.title}`}
                >
                  <img src={shot.src} alt={shot.alt} loading="lazy" />
                  <span className="capture-expand-hint">
                    <Maximize2 size={11} /> Full size
                  </span>
                </button>
                <div className="studio-card-body">
                  <h3>{shot.title}</h3>
                  <p>{shot.caption}</p>
                </div>
              </article>
            ))}
          </div>
        </div>
      </section>

      {/* E. Architecture */}
      <section className="section section-alt">
        <div className="container">
          <div className="section-head">
            <div>
              <div className="eyebrow">System Architecture</div>
              <h2 className="section-title">Explicit ownership, zero hidden singletons.</h2>
              <p className="section-lead">
                Derived directly from <code className="inline-code">include/horizon/Engine.hpp</code>{' '}
                and <code className="inline-code">docs/architecture/overview.md</code>. Every
                subsystem initializes in deterministic stages and unwinds in reverse order on error.
              </p>
            </div>
            <a
              href={`${SITE.docsBlobBase}/architecture/overview.md`}
              target="_blank"
              rel="noreferrer"
              className="btn btn-secondary btn-sm"
            >
              Architecture Docs <ExternalLink size={13} />
            </a>
          </div>

          <ArchitectureDiagram />
        </div>
      </section>

      {/* F. Getting Started */}
      <section className="section">
        <div className="container">
          <div className="grid grid-2" style={{ gap: '2rem', alignItems: 'start' }}>
            <div>
              <div className="eyebrow">Getting Started</div>
              <h2 className="section-title">Clone, build, and launch in minutes.</h2>
              <p className="section-lead" style={{ marginBottom: '1rem' }}>
                Standard public builds require zero proprietary SDKs. CMake fetches GLFW 3.4, Dear
                ImGui v1.91.9b, and Jolt Physics v5.7.0 automatically; OpenGL/STB/cgltf headers are
                already vendored in <code className="inline-code">external/</code>.
              </p>
              <div className="table-wrap">
                <table>
                  <thead>
                    <tr>
                      <th>Prerequisite</th>
                      <th>Requirement</th>
                    </tr>
                  </thead>
                  <tbody>
                    <tr>
                      <td><strong>OS</strong></td>
                      <td>Windows 10 / 11 (x64)</td>
                    </tr>
                    <tr>
                      <td><strong>Compiler</strong></td>
                      <td>Visual Studio 2022+ (MSVC C++20)</td>
                    </tr>
                    <tr>
                      <td><strong>Build Tool</strong></td>
                      <td>CMake 3.20+ &amp; Git (NMake or Ninja)</td>
                    </tr>
                    <tr>
                      <td><strong>GPU</strong></td>
                      <td>OpenGL 3.3 Core (integrated GPU OK)</td>
                    </tr>
                    <tr>
                      <td><strong>C# Runtime</strong></td>
                      <td>.NET 8.0+ x64 Runtime (optional SDK)</td>
                    </tr>
                  </tbody>
                </table>
              </div>
            </div>
            <div>
              <CodeBlock
                code={BUILD_SNIPPET}
                lang="powershell"
                label="Verified public MIT build (x64 Native Tools prompt)"
              />
              <div style={{ display: 'flex', flexWrap: 'wrap', gap: '0.6rem', marginTop: '0.75rem' }}>
                <a href={SITE.buildingUrl} target="_blank" rel="noreferrer" className="btn btn-secondary btn-sm">
                  <Terminal size={14} /> Full BUILDING.md <ExternalLink size={12} />
                </a>
                <a href="#download" onClick={go('download')} className="btn btn-ghost btn-sm">
                  <Download size={14} /> Windows Installer
                </a>
              </div>
            </div>
          </div>
        </div>
      </section>

      {/* G. Documentation */}
      <section className="section section-alt">
        <div className="container">
          <div className="section-head">
            <div>
              <div className="eyebrow">Documentation</div>
              <h2 className="section-title">Guides, architecture specs, and API references.</h2>
              <p className="section-lead">
                Browse the searchable in-app portal or open the canonical Markdown guides and
                generated API reference portals on GitHub.
              </p>
            </div>
            <a href="#docs" onClick={go('docs')} className="btn btn-primary btn-sm">
              <BookOpen size={14} /> Open Docs Portal
            </a>
          </div>

          <div className="grid grid-3">
            {DOC_PORTAL_LINKS.map((link) => (
              <a
                key={link.title}
                href={link.href}
                target={link.external ? '_blank' : undefined}
                rel={link.external ? 'noreferrer' : undefined}
                download={link.kind === 'PDF Handbook' ? SITE.handbookName : undefined}
                className="card"
                style={{ display: 'flex', flexDirection: 'column', justifyContent: 'space-between' }}
              >
                <div>
                  <span className="pill pill-brass" style={{ marginBottom: '0.65rem' }}>
                    {link.kind}
                  </span>
                  <h3>{link.title}</h3>
                  <p style={{ marginTop: '0.35rem' }}>{link.description}</p>
                </div>
                <span className="card-foot" style={{ display: 'inline-flex', alignItems: 'center', gap: '0.3rem', color: 'var(--brass-bright)' }}>
                  {link.kind === 'PDF Handbook' ? 'Download PDF' : 'Read guide'}
                  {link.external ? <ExternalLink size={11} /> : <ArrowRight size={11} />}
                </span>
              </a>
            ))}
          </div>
        </div>
      </section>

      {/* H & I. Releases & Community */}
      <section className="section">
        <div className="container">
          <div className="grid grid-2" style={{ gap: '1.5rem' }}>
            <div className="card card-static" style={{ borderTop: '2px solid var(--brass)' }}>
              <div className="card-head">
                <div className="card-icon"><Download size={16} /></div>
                <h3>Releases &amp; Downloads — {SITE.versionTag}</h3>
              </div>
              <p style={{ marginBottom: '0.85rem' }}>
                Public MIT Windows x64 installer (FMOD-free, Jolt v5.7.0 enabled) verified on
                GitHub Releases alongside SHA-256 checksums and the 58-page Official Handbook PDF.
              </p>
              <div style={{ fontFamily: 'var(--font-mono)', fontSize: '0.74rem', color: 'var(--text-muted)', marginBottom: '1rem' }}>
                <div>Installer: {SITE.installerName} ({SITE.installerSize})</div>
                <div>Handbook: {SITE.handbookName} ({SITE.handbookSize})</div>
              </div>
              <div style={{ display: 'flex', flexWrap: 'wrap', gap: '0.55rem' }}>
                <a href={SITE.installerUrl} className="btn btn-primary btn-sm">
                  <Download size={14} /> Download Setup
                </a>
                <a href={SITE.releaseV0392Url} target="_blank" rel="noreferrer" className="btn btn-secondary btn-sm">
                  Release Notes <ExternalLink size={12} />
                </a>
                <a href="#download" onClick={go('download')} className="btn btn-ghost btn-sm">
                  All Releases
                </a>
              </div>
            </div>

            <div className="card card-static">
              <div className="card-head">
                <div className="card-icon"><GitBranch size={16} /></div>
                <h3>Community &amp; Contribution</h3>
              </div>
              <p style={{ marginBottom: '0.85rem' }}>
                Horizon Engine is developed transparently in the open under the MIT License. Bug
                reports, pull requests, and documentation improvements are welcome.
              </p>
              <div style={{ display: 'flex', flexWrap: 'wrap', gap: '0.55rem', marginBottom: '0.9rem' }}>
                <a href={SITE.repoUrl} target="_blank" rel="noreferrer" className="btn btn-secondary btn-sm">
                  Repository <ExternalLink size={12} />
                </a>
                <a href={SITE.issuesUrl} target="_blank" rel="noreferrer" className="btn btn-secondary btn-sm">
                  Issues <ExternalLink size={12} />
                </a>
                <a href={SITE.contributingUrl} target="_blank" rel="noreferrer" className="btn btn-ghost btn-sm">
                  Contributing <ExternalLink size={12} />
                </a>
                <a href={SITE.licenseUrl} target="_blank" rel="noreferrer" className="btn btn-ghost btn-sm">
                  <ShieldCheck size={13} /> MIT License
                </a>
              </div>
              <p style={{ fontSize: '0.8rem', color: 'var(--text-muted)' }}>
                Horizon Drive is a separate proprietary game built with Horizon Engine. No private
                game assets or commercial SDK binaries are included in this repository.
              </p>
            </div>
          </div>
        </div>
      </section>

      <ScreenshotLightbox shot={lightboxShot} onClose={() => setLightboxShot(null)} />
    </>
  );
}
