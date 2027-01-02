import { useState } from 'react';
import { ExternalLink, FolderGit2, Maximize2 } from 'lucide-react';
import { ScreenshotLightbox } from '../components/ScreenshotLightbox';
import { SHOWCASE_EXAMPLES, VERIFIED_SCREENSHOTS, VerifiedScreenshot } from '../data/site';

export function ShowcasePage() {
  const [lightboxShot, setLightboxShot] = useState<VerifiedScreenshot | null>(null);

  return (
    <>
      <section className="page-hero">
        <div className="container">
          <div className="eyebrow">Verified Repository Captures &amp; Projects</div>
          <h1>Showcase</h1>
          <p>
            Genuine Horizon Studio captures and open-source example projects included directly in
            this repository. No fabricated mockups or private Horizon Drive assets are shown here.
          </p>
        </div>
      </section>

      <section className="section-tight">
        <div className="container">
          <div className="eyebrow">Horizon Studio Captures</div>
          <h2 style={{ margin: '0 0 1rem', color: 'var(--text-bright)' }}>Real Editor Screenshots</h2>
          <div className="grid grid-2" style={{ marginBottom: '2.75rem' }}>
            {VERIFIED_SCREENSHOTS.map((shot) => (
              <figure key={shot.id} className="studio-card" style={{ margin: 0 }}>
                <button
                  type="button"
                  className="capture-img-btn"
                  onClick={() => setLightboxShot(shot)}
                  aria-label={`Inspect ${shot.title}`}
                >
                  <img src={shot.src} alt={shot.alt} loading="lazy" />
                  <span className="capture-expand-hint">
                    <Maximize2 size={11} /> Full size
                  </span>
                </button>
                <figcaption className="studio-card-body">
                  <h3>{shot.title}</h3>
                  <p>{shot.caption}</p>
                  <div style={{ marginTop: '0.45rem', fontFamily: 'var(--font-mono)', fontSize: '0.7rem', color: 'var(--text-faint)' }}>
                    {shot.version} · {shot.repoSource}
                  </div>
                </figcaption>
              </figure>
            ))}
          </div>

          <div className="eyebrow">Open-Source Example Projects</div>
          <h2 style={{ margin: '0 0 1rem', color: 'var(--text-bright)' }}>Included in This Repository</h2>
          <div className="grid grid-2">
            {SHOWCASE_EXAMPLES.map((ex) => (
              <article key={ex.id} className="card card-static" style={{ display: 'flex', flexDirection: 'column', gap: '0.85rem' }}>
                <div>
                  <span className="pill pill-brass" style={{ marginBottom: '0.6rem' }}>{ex.badge}</span>
                  <h3 style={{ fontSize: '1.15rem' }}>{ex.name}</h3>
                </div>
                <p>{ex.summary}</p>
                <p style={{ fontSize: '0.84rem', color: 'var(--text-muted)' }}>
                  <strong style={{ color: 'var(--brass-bright)' }}>Controls:</strong> {ex.controls}
                </p>
                <div style={{ display: 'flex', flexWrap: 'wrap', gap: '0.38rem' }}>
                  {ex.tech.map((t) => (
                    <span key={t} className="pill">{t}</span>
                  ))}
                </div>
                <div style={{ fontFamily: 'var(--font-mono)', fontSize: '0.74rem', color: 'var(--text-muted)' }}>
                  <div style={{ display: 'flex', alignItems: 'center', gap: '0.35rem', color: 'var(--text-bright)', marginBottom: '0.2rem' }}>
                    <FolderGit2 size={13} style={{ color: 'var(--brass-bright)' }} />
                    {ex.path}
                  </div>
                  <div>{ex.files.join(' · ')}</div>
                </div>
                <div>
                  <a href={ex.repoPath} target="_blank" rel="noreferrer" className="btn btn-secondary btn-sm">
                    Browse Source on GitHub <ExternalLink size={12} />
                  </a>
                </div>
              </article>
            ))}
          </div>
        </div>
      </section>

      <ScreenshotLightbox shot={lightboxShot} onClose={() => setLightboxShot(null)} />
    </>
  );
}
