import { useState } from 'react';
import { FEATURE_CATEGORIES, FeatureStatus } from '../data/features';
import { SITE } from '../data/site';

const STATUS_META: Record<FeatureStatus, { label: string; cls: string }> = {
  implemented: { label: 'Implemented', cls: 'pill-ok' },
  partial: { label: 'Scoped / Library', cls: 'pill-partial' },
  planned: { label: 'Planned', cls: 'pill-planned' },
};

export function FeaturesPage() {
  const [filter, setFilter] = useState<'all' | FeatureStatus>('all');

  return (
    <>
      <section className="page-hero">
        <div className="container">
          <div className="eyebrow">Audited Against {SITE.versionTag} Source</div>
          <h1>Technical Features</h1>
          <p>
            Capabilities verified directly against the Horizon Engine {SITE.versionTag} repository—
            distinguishing core runtime systems, library-only or scoped modules, and unscheduled
            planned targets.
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
                aria-pressed={filter === st}
                className={`filter-pill${filter === st ? ' active' : ''}`}
                onClick={() => setFilter(st)}
              >
                {st === 'all' ? 'All Systems' : STATUS_META[st].label}
              </button>
            ))}
          </div>

          <div style={{ display: 'flex', flexDirection: 'column', gap: '2.5rem' }}>
            {FEATURE_CATEGORIES.map((cat) => {
              const visibleItems = cat.items.filter((it) => filter === 'all' || it.status === filter);
              if (visibleItems.length === 0) return null;
              return (
                <section key={cat.id} aria-labelledby={`feat-${cat.id}`}>
                  <h2 id={`feat-${cat.id}`} style={{ margin: '0 0 0.3rem', color: 'var(--text-bright)', fontSize: '1.35rem' }}>
                    {cat.title}
                  </h2>
                  <p style={{ margin: '0 0 1rem', color: 'var(--text-muted)', fontSize: '0.93rem' }}>
                    {cat.description}
                  </p>
                  <div className="grid grid-2">
                    {visibleItems.map((it) => {
                      const sm = STATUS_META[it.status];
                      return (
                        <article key={it.name} className="card card-static">
                          <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'flex-start', gap: '0.75rem', marginBottom: '0.55rem' }}>
                            <h3 style={{ margin: 0 }}>{it.name}</h3>
                            <span className={`pill ${sm.cls}`} style={{ flexShrink: 0 }}>{sm.label}</span>
                          </div>
                          <p style={{ marginBottom: '0.6rem' }}>{it.summary}</p>
                          <p style={{ fontSize: '0.83rem', color: 'var(--text-muted)' }}>
                            <strong style={{ color: 'var(--brass-bright)' }}>Why it matters:</strong>{' '}
                            {it.whyItMatters}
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
