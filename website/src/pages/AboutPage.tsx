import { ExternalLink, ShieldCheck } from 'lucide-react';
import { SITE } from '../data/site';

export function AboutPage() {
  return (
    <>
      <section className="page-hero">
        <div className="container">
          <div className="eyebrow">Mission &amp; Principles</div>
          <h1>About Horizon Engine</h1>
          <p>
            An independent, lightweight 3D game engine focused on clarity, hardware accessibility, and
            honest open-source engineering.
          </p>
        </div>
      </section>

      <section className="section-tight">
        <div className="container">
          <div className="grid grid-2" style={{ marginBottom: '2rem' }}>
            <div className="card card-static">
              <h3>Why Horizon Engine Was Created</h3>
              <p>
                Modern commercial engines offer extraordinary power, but often demand gigabytes of disk
                space, high-end GPUs, steep learning curves, and complex licensing terms. Horizon Engine
                exists to give learners, students, indie hobbyists, and C++/C# developers a clean, fast
                3D environment they can actually understand from end to end.
              </p>
            </div>
            <div className="card card-static">
              <h3>Design Philosophy</h3>
              <ul style={{ margin: 0, paddingLeft: '1.2rem', color: 'var(--silver)', fontSize: '0.92rem' }}>
                <li>Lightweight native C++20 core &amp; small installer footprint.</li>
                <li>OpenGL 3.3 Core compatibility for integrated graphics.</li>
                <li>Modular, human-readable project and scene formats.</li>
                <li>Zero paid essential features—100% MIT open source.</li>
                <li>Honest documentation of both strengths and limitations.</li>
              </ul>
            </div>
          </div>

          <div className="card card-static" style={{ marginBottom: '2rem' }}>
            <div style={{ display: 'flex', alignItems: 'center', gap: '0.5rem', marginBottom: '0.5rem' }}>
              <ShieldCheck size={18} style={{ color: 'var(--brass-bright)' }} />
              <h3 style={{ margin: 0 }}>Open Source &amp; Licensing</h3>
            </div>
            <p style={{ marginBottom: '1rem' }}>
              Horizon Engine is licensed under the permissive <strong>MIT License</strong>. You are free
              to inspect, fork, learn from, modify, and distribute projects built with Horizon Engine.
              The official development baseline is <strong>{SITE.versionTag}</strong> ({SITE.testSummary}).
            </p>
            <div style={{ display: 'flex', flexWrap: 'wrap', gap: '0.65rem' }}>
              <a href={SITE.repoUrl} target="_blank" rel="noreferrer" className="btn btn-primary btn-sm">
                GitHub Repository <ExternalLink size={13} />
              </a>
              <a href={`${SITE.repoUrl}/blob/main/LICENSE`} target="_blank" rel="noreferrer" className="btn btn-secondary btn-sm">
                View MIT License <ExternalLink size={13} />
              </a>
              <a href={`${SITE.repoUrl}/blob/main/THIRD_PARTY_NOTICES.md`} target="_blank" rel="noreferrer" className="btn btn-ghost btn-sm">
                Third-Party Notices <ExternalLink size={13} />
              </a>
              <a href={`${SITE.repoUrl}/blob/main/BUILDING.md`} target="_blank" rel="noreferrer" className="btn btn-ghost btn-sm">
                Build &amp; Contribute Guide <ExternalLink size={13} />
              </a>
            </div>
          </div>

          <div className="card card-static" style={{ marginBottom: '2rem', borderColor: 'rgba(197, 155, 78, 0.35)' }}>
            <h3 style={{ margin: '0 0 0.5rem' }}>Horizon Engine vs. Horizon Drive</h3>
            <p style={{ margin: 0 }}>
              <strong>Horizon Engine</strong> (and the <strong>Horizon Studio</strong> editor) are free,
              open-source software licensed under the MIT License. <strong>Horizon Drive</strong> is a
              separate, proprietary commercial game project built using Horizon Engine. No proprietary
              Horizon Drive source assets, vehicle models, audio recordings, FMOD banks, or commercial
              game maps are distributed in the public engine repository or installers.
            </p>
          </div>

          <h2 style={{ margin: '0 0 0.85rem', color: 'var(--silver-bright)' }}>Brand &amp; Visual Identity</h2>
          <div className="grid grid-4">
            {[
              { name: 'Graphite', hex: '#16171A', role: 'Primary Canvas' },
              { name: 'Dark Charcoal', hex: '#1F2126', role: 'Panels & Cards' },
              { name: 'Antique Brass', hex: '#C59B4E', role: 'Primary Accent' },
              { name: 'Warm Silver', hex: '#C8C4BC', role: 'Typography & Secondary' },
            ].map((sw) => (
              <div key={sw.hex} className="card card-static" style={{ padding: '1rem' }}>
                <div
                  style={{
                    height: 46,
                    borderRadius: 6,
                    background: sw.hex,
                    border: '1px solid var(--border-strong)',
                    marginBottom: '0.65rem',
                  }}
                />
                <div style={{ fontWeight: 700, color: 'var(--silver-bright)', fontSize: '0.92rem' }}>{sw.name}</div>
                <div style={{ fontFamily: 'var(--font-mono)', fontSize: '0.78rem', color: 'var(--brass-bright)' }}>{sw.hex}</div>
                <div style={{ fontSize: '0.78rem', color: 'var(--silver-muted)' }}>{sw.role}</div>
              </div>
            ))}
          </div>
        </div>
      </section>
    </>
  );
}
