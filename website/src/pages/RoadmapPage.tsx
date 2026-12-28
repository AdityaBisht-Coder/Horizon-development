import { ROADMAP_GROUPS } from '../data/roadmap';

export function RoadmapPage() {
  return (
    <>
      <section className="page-hero">
        <div className="container">
          <div className="eyebrow">Transparent Development Plan</div>
          <h1>Roadmap</h1>
          <p>
            Grounded in the actual Git history, CHANGELOG.md, and <code className="inline-code">docs/ROADMAP.md</code>
            for Horizon Engine v0.37.0. Planned targets carry no promised release dates.
          </p>
        </div>
      </section>

      <section className="section-tight">
        <div className="container" style={{ display: 'flex', flexDirection: 'column', gap: '2.5rem' }}>
          {ROADMAP_GROUPS.map((group) => (
            <section key={group.id} aria-labelledby={`rm-${group.id}`}>
              <div style={{ display: 'flex', flexWrap: 'wrap', alignItems: 'center', gap: '0.65rem', marginBottom: '0.35rem' }}>
                <h2 id={`rm-${group.id}`} style={{ margin: 0, color: 'var(--silver-bright)', fontSize: '1.4rem' }}>
                  {group.title}
                </h2>
                <span className={`pill pill-${group.tone}`}>{group.badge}</span>
              </div>
              <p style={{ margin: '0 0 1rem', color: 'var(--silver-muted)', fontSize: '0.94rem' }}>
                {group.description}
              </p>

              <div className="grid grid-2">
                {group.items.map((item) => (
                  <article key={item.title} className="card card-static">
                    {item.version && (
                      <span className="pill pill-brass" style={{ marginBottom: '0.55rem' }}>
                        {item.version}
                      </span>
                    )}
                    <h3 style={{ marginTop: 0 }}>{item.title}</h3>
                    <p>{item.detail}</p>
                    {item.bullets && (
                      <ul style={{ margin: '0.65rem 0 0', paddingLeft: '1.2rem', color: 'var(--silver)', fontSize: '0.88rem', display: 'flex', flexDirection: 'column', gap: '0.28rem' }}>
                        {item.bullets.map((b) => (
                          <li key={b}>{b}</li>
                        ))}
                      </ul>
                    )}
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
