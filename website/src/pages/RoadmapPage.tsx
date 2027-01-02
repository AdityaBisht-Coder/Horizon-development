import { ROADMAP_GROUPS } from '../data/roadmap';
import { SITE } from '../data/site';

export function RoadmapPage() {
  return (
    <>
      <section className="page-hero">
        <div className="container">
          <div className="eyebrow">Transparent Development Plan</div>
          <h1>Roadmap</h1>
          <p>
            Grounded in Git history, <code className="inline-code">CHANGELOG.md</code>, and{' '}
            <code className="inline-code">docs/ROADMAP.md</code> as of {SITE.versionTag}. Future
            targets carry no promised release dates.
          </p>
        </div>
      </section>

      <section className="section-tight">
        <div className="container" style={{ display: 'flex', flexDirection: 'column', gap: '2.5rem' }}>
          {ROADMAP_GROUPS.map((group) => (
            <section key={group.id} aria-labelledby={`rm-${group.id}`}>
              <div style={{ display: 'flex', flexWrap: 'wrap', alignItems: 'center', gap: '0.6rem', marginBottom: '0.3rem' }}>
                <h2 id={`rm-${group.id}`} style={{ margin: 0, color: 'var(--text-bright)', fontSize: '1.35rem' }}>
                  {group.title}
                </h2>
                <span className={`pill pill-${group.tone}`}>{group.badge}</span>
              </div>
              <p style={{ margin: '0 0 1rem', color: 'var(--text-muted)', fontSize: '0.92rem' }}>
                {group.description}
              </p>

              <div className="grid grid-2">
                {group.items.map((item) => (
                  <article key={item.title} className="card card-static">
                    {item.version && (
                      <span className="pill pill-brass" style={{ marginBottom: '0.5rem' }}>
                        {item.version}
                      </span>
                    )}
                    <h3 style={{ marginTop: 0 }}>{item.title}</h3>
                    <p style={{ marginTop: '0.35rem' }}>{item.detail}</p>
                  </article>
                ))}
              </div>
            </section>
          ))}
        </div>
      </section>
    </>
  );
}
