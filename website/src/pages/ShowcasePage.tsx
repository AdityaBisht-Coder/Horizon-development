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
