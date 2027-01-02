import { ExternalLink, ShieldCheck } from 'lucide-react';
import { SITE } from '../data/site';

export function AboutPage() {
  return (
    <>
      <section className="page-hero">
        <div className="container">
          <div className="eyebrow">{SITE.brand}</div>
          <h1>About Horizon Engine</h1>
          <p>
            <strong>{SITE.motto}</strong> — An independent, free, and open-source C++20 game engine
            designed for clarity, accessibility, and real hardware performance.
          </p>
        </div>
      </section>

      <section className="section-tight">
        <div className="container">
          <div className="grid grid-2" style={{ marginBottom: '1.75rem' }}>
            <div className="card card-static">
              <h3>Mission</h3>
              <p>
                Modern commercial engines offer vast ecosystems, yet often demand tens of gigabytes
                of disk space, dedicated GPUs, and complex licensing. Horizon Engine offers a
                compact, readable 3D engine and desktop editor that students, indie developers, and
                C++/C# engineers can inspect and understand end to end.
              </p>
            </div>
            <div className="card card-static">
              <h3>Engineering Principles</h3>
              <ul style={{ margin: '0.35rem 0 0', paddingLeft: '1.2rem', color: 'var(--text)', fontSize: '0.9rem' }}>
                <li>Lightweight C++20 core and fast OpenGL 3.3 Core renderer.</li>
                <li>Explicit subsystem ownership with reverse-order teardown.</li>
                <li>Human-readable, atomic project and scene text formats.</li>
                <li>Zero paywalled essential features under the MIT License.</li>
                <li>Honest documentation of implemented systems and limits.</li>
              </ul>
            </div>
          </div>

          <div className="card card-static" style={{ marginBottom: '1.75rem' }}>
            <div style={{ display: 'flex', alignItems: 'center', gap: '0.5rem', marginBottom: '0.5rem' }}>
              <ShieldCheck size={17} style={{ color: 'var(--brass-bright)' }} />
              <h3 style={{ margin: 0 }}>Open Source &amp; Governance</h3>
            </div>
            <p style={{ marginBottom: '0.9rem' }}>
              Horizon Engine and Horizon Studio ({SITE.versionTag}) are licensed under the{' '}
              <strong>MIT License</strong> ({SITE.testSummary}; {SITE.testSuiteCount}).
            </p>
            <div style={{ display: 'flex', flexWrap: 'wrap', gap: '0.55rem' }}>
              <a href={SITE.repoUrl} target="_blank" rel="noreferrer" className="btn btn-primary btn-sm">
                GitHub Repository <ExternalLink size={12} />
              </a>
              <a href={SITE.licenseUrl} target="_blank" rel="noreferrer" className="btn btn-secondary btn-sm">
                MIT License <ExternalLink size={12} />
              </a>
              <a href={SITE.noticesUrl} target="_blank" rel="noreferrer" className="btn btn-ghost btn-sm">
                Third-Party Notices <ExternalLink size={12} />
              </a>
              <a href={SITE.contributingUrl} target="_blank" rel="noreferrer" className="btn btn-ghost btn-sm">
                Contributing <ExternalLink size={12} />
              </a>
              <a href={SITE.securityUrl} target="_blank" rel="noreferrer" className="btn btn-ghost btn-sm">
                Security Policy <ExternalLink size={12} />
              </a>
              <a href={SITE.cocUrl} target="_blank" rel="noreferrer" className="btn btn-ghost btn-sm">
                Code of Conduct <ExternalLink size={12} />
              </a>
            </div>
          </div>

          <div className="card card-static" style={{ marginBottom: '2rem', borderColor: 'var(--brass-border)' }}>
            <h3 style={{ margin: '0 0 0.45rem' }}>Product Separation: Horizon Engine vs. Horizon Drive</h3>
            <p>
              <strong>Horizon Engine</strong> and <strong>Horizon Studio</strong> are free,
              open-source software licensed under MIT. <strong>Horizon Drive</strong> is a separate
              proprietary commercial game built on Horizon Engine. No proprietary game assets,
              vehicle models, audio recordings, FMOD banks, or commercial maps are distributed in
              this public repository or its installers.
            </p>
          </div>

          <h2 style={{ margin: '0 0 0.8rem', color: 'var(--text-bright)' }}>Brand Palette</h2>
          <div className="grid grid-4">
            {[
              { name: 'Deep Graphite', hex: '#0F1012', role: 'Backdrop & Header' },
              { name: 'Graphite', hex: '#151619', role: 'Primary Canvas' },
              { name: 'Panel Charcoal', hex: '#1C1E23', role: 'Surfaces & Cards' },
              { name: 'Antique Brass', hex: '#C59B4E', role: 'Primary Accent' },
            ].map((sw) => (
              <div key={sw.hex} className="card card-static" style={{ padding: '0.95rem' }}>
                <div
                  style={{
                    height: 40,
                    borderRadius: 4,
                    background: sw.hex,
                    border: '1px solid var(--border-strong)',
                    marginBottom: '0.6rem',
                  }}
                />
                <div style={{ fontWeight: 700, color: 'var(--text-bright)', fontSize: '0.9rem' }}>{sw.name}</div>
                <div style={{ fontFamily: 'var(--font-mono)', fontSize: '0.76rem', color: 'var(--brass-bright)' }}>{sw.hex}</div>
                <div style={{ fontSize: '0.76rem', color: 'var(--text-muted)' }}>{sw.role}</div>
              </div>
            ))}
          </div>
        </div>
      </section>
    </>
  );
}
