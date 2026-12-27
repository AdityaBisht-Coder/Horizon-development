import { useState } from 'react';
import { FEATURE_CATEGORIES, FeatureStatus } from '../data/features';

const STATUS_META: Record<FeatureStatus, { label: string; cls: string }> = {
  implemented: { label: 'Implemented', cls: 'pill-ok' },
  partial: { label: 'Partial / Scoped', cls: 'pill-partial' },
  planned: { label: 'Planned / Not Implemented', cls: 'pill-planned' },
};

export function FeaturesPage() {
  const [filter, setFilter] = useState<'all' | FeatureStatus>('all');

  return (
    <>
      <section className="page-hero">
        <div className="container">
          <div className="eyebrow">Verified Against v0.32.0 Source</div>
          <h1>Engine Features</h1>
          <p>
            Every capability listed below is audited directly against the Horizon Engine v0.32.0
            codebase—clearly separating implemented systems, scoped partial features, and planned
            future work.
          </p>
        </div>
      </section>

      <section className="section-tight">
        <div className="container">
          <div className="filter-bar" role="group" aria-label="Filter features by status">
            {(['all', 'implemented', 'partial', 'planned'] as const).map((st) => (
              <button
                key={st}
                type="button"
                className={`filter-pill${filter === st ? ' active' : ''}`}
                onClick={() => setFilter(st)}
              >
                {st === 'all' ? 'All Features' : STATUS_META[st].label}
              </button>
            ))}
          </div>

          <div style={{ display: 'flex', flexDirection: 'column', gap: '2.5rem' }}>
            {FEATURE_CATEGORIES.map((cat) => {
              const visibleItems = cat.items.filter((it) => filter === 'all' || it.status === filter);
              if (visibleItems.length === 0) return null;
              return (
                <section key={cat.id} aria-labelledby={`feat-${cat.id}`}>
                  <h2 id={`feat-${cat.id}`} style={{ margin: '0 0 0.35rem', color: 'var(--silver-bright)', fontSize: '1.4rem' }}>
                    {cat.title}
                  </h2>
                  <p style={{ margin: '0 0 1.1rem', color: 'var(--silver-muted)', fontSize: '0.95rem' }}>
                    {cat.description}
                  </p>
                  <div className="grid grid-2">
                    {visibleItems.map((it) => {
                      const sm = STATUS_META[it.status];
                      return (
                        <article key={it.name} className="card card-static">
                          <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'flex-start', gap: '0.75rem', marginBottom: '0.6rem' }}>
                            <h3 style={{ margin: 0 }}>{it.name}</h3>
                            <span className={`pill ${sm.cls}`} style={{ flexShrink: 0 }}>{sm.label}</span>
                          </div>
                          <p style={{ marginBottom: '0.65rem' }}>{it.summary}</p>
                          <p style={{ fontSize: '0.84rem', color: 'var(--silver-muted)' }}>
                            <strong style={{ color: 'var(--brass-bright)' }}>Practical use:</strong> {it.useCase}
                          </p>
                        </article>
                      );
                    })}
                  </div>
                </section>
              );
            })}
          </div>
        </div>
      </section>
    </>
  );
}
