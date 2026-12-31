import { ExternalLink, FolderGit2 } from 'lucide-react';
import { SHOWCASE_EXAMPLES } from '../data/site';

export function ShowcasePage() {
  return (
    <>
      <section className="page-hero">
        <div className="container">
          <div className="eyebrow">Official Repository Examples</div>
          <h1>Showcase</h1>
          <p>
            Real example projects included in the Horizon Engine repository. No fabricated community
            submissions or testimonials are listed here.
          </p>
        </div>
      </section>

      <section className="section-tight">
        <div className="container">
          <div className="eyebrow">Real Editor Captures</div>
          <h2 style={{ margin: '0 0 1rem', color: 'var(--silver-bright)' }}>Horizon Studio in Action</h2>
          <div className="grid grid-2" style={{ marginBottom: '2.5rem' }}>
            {[
              { src: './screenshots/editor_v034_populated.png', title: 'Populated Scene & Split-Pane Editor', cap: 'Real capture of Horizon Studio running OpenGL 3.3 Core PBR rendering, Hierarchy, Inspector, and Asset Browser.' },
              { src: './screenshots/material_editor_v0350.png', title: 'PBR Material Editor (.hmat)', cap: 'Isolated FBO live material preview with Sphere/Cube/Plane modes and texture slot validation.' },
              { src: './screenshots/profiler_v0370.png', title: 'Async GPU Profiler & Benchmarks', cap: 'Real-time FPS, CPU ms, async GL_TIME_ELAPSED GPU ms, and Win32 Working Set monitoring.' },
              { src: './screenshots/welcome_screen_v0341.png', title: 'Welcome Screen & Project Manager', cap: 'Transactional project creation and opening with Graphite & Antique Brass branding.' },
            ].map((s) => (
              <figure key={s.src} className="card card-static" style={{ margin: 0, padding: '0.85rem' }}>
                <img
                  src={s.src}
                  alt={s.title}
                  loading="lazy"
                  style={{ width: '100%', height: 240, objectFit: 'cover', borderRadius: 6, border: '1px solid var(--border-strong)', marginBottom: '0.75rem' }}
                />
                <figcaption>
                  <div style={{ fontWeight: 700, color: 'var(--silver-bright)', marginBottom: '0.2rem' }}>{s.title}</div>
                  <div style={{ fontSize: '0.82rem', color: 'var(--silver-muted)' }}>{s.cap}</div>
                </figcaption>
              </figure>
            ))}
          </div>

          <div className="eyebrow">Public Open-Source Examples</div>
          <h2 style={{ margin: '0 0 1rem', color: 'var(--silver-bright)' }}>Included Repository Projects</h2>
          <div className="grid grid-2">
            {SHOWCASE_EXAMPLES.map((ex) => (
              <article key={ex.id} className="card card-static" style={{ display: 'flex', flexDirection: 'column', gap: '1rem' }}>
                <div
                  style={{
                    height: 150,
                    borderRadius: 8,
                    background:
                      'linear-gradient(135deg, #1b1e25 0%, #2a2722 60%, #16171a 100%)',
                    border: `1px solid ${ex.accent}55`,
                    display: 'flex',
                    flexDirection: 'column',
                    alignItems: 'center',
                    justifyContent: 'center',
                    gap: '0.35rem',
                    padding: '1rem',
                    textAlign: 'center',
                  }}
                >
                  <span style={{ fontFamily: 'var(--font-mono)', fontSize: '0.72rem', color: ex.accent, letterSpacing: '0.08em', textTransform: 'uppercase' }}>
                    {ex.badge}
                  </span>
                  <span style={{ fontWeight: 700, fontSize: '1.2rem', color: 'var(--silver-bright)' }}>
                    {ex.name}
                  </span>
                  <span style={{ fontSize: '0.72rem', color: 'var(--silver-muted)' }}>
                    Preview card (no captured GUI screenshot yet)
                  </span>
                </div>

                <div>
                  <p style={{ marginBottom: '0.85rem' }}>{ex.summary}</p>
                  <p style={{ fontSize: '0.84rem', color: 'var(--silver-muted)', marginBottom: '0.85rem' }}>
                    <strong style={{ color: 'var(--brass-bright)' }}>Controls:</strong> {ex.controls}
                  </p>
                  <div style={{ display: 'flex', flexWrap: 'wrap', gap: '0.4rem', marginBottom: '0.9rem' }}>
                    {ex.tech.map((t) => (
                      <span key={t} className="pill">{t}</span>
                    ))}
                  </div>
                  <div style={{ fontFamily: 'var(--font-mono)', fontSize: '0.76rem', color: 'var(--silver-muted)', marginBottom: '1rem' }}>
                    <div style={{ display: 'flex', alignItems: 'center', gap: '0.35rem', color: 'var(--silver-bright)', marginBottom: '0.25rem' }}>
                      <FolderGit2 size={14} style={{ color: 'var(--brass-bright)' }} />
                      {ex.path}
                    </div>
                    <div>{ex.files.join(' · ')}</div>
                  </div>
                  <a href={ex.repoPath} target="_blank" rel="noreferrer" className="btn btn-secondary btn-sm">
                    Browse Source on GitHub <ExternalLink size={13} />
                  </a>
                </div>
              </article>
            ))}
          </div>
        </div>
      </section>
    </>
  );
}
