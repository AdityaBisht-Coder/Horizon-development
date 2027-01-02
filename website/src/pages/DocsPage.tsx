import { useMemo, useState } from 'react';
import { BookOpen, ExternalLink, Search } from 'lucide-react';
import { CodeBlock } from '../components/CodeBlock';
import { DOC_SECTIONS, DocBlock } from '../data/docs';
import { DOC_PORTAL_LINKS, SITE } from '../data/site';

function renderBlock(blk: DocBlock, idx: number) {
  switch (blk.type) {
    case 'p':
      return <p key={idx}>{blk.text}</p>;
    case 'h3':
      return <h3 key={idx}>{blk.text}</h3>;
    case 'ul':
      return (
        <ul key={idx}>
          {(blk.items ?? []).map((it) => (
            <li key={it}>{it}</li>
          ))}
        </ul>
      );
    case 'ol':
      return (
        <ol key={idx}>
          {(blk.items ?? []).map((it) => (
            <li key={it}>{it}</li>
          ))}
        </ol>
      );
    case 'code':
      return <CodeBlock key={idx} code={blk.code ?? ''} lang={blk.lang} label={blk.label} />;
    case 'callout':
      return (
        <div key={idx} className={`callout${blk.variant === 'warn' ? ' callout-warn' : ''}`}>
          <strong>{blk.variant === 'warn' ? 'Limitation: ' : 'Note: '}</strong>
          {blk.text}
        </div>
      );
    case 'table':
      return (
        <div key={idx} className="table-wrap">
          <table>
            <thead>
              <tr>
                {(blk.headers ?? []).map((h) => (
                  <th key={h}>{h}</th>
                ))}
              </tr>
            </thead>
            <tbody>
              {(blk.rows ?? []).map((row, ri) => (
                <tr key={ri}>
                  {row.map((cell, ci) => (
                    <td key={ci}>{ci === 0 ? <strong>{cell}</strong> : cell}</td>
                  ))}
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      );
    default:
      return null;
  }
}

export function DocsPage() {
  const [activeId, setActiveId] = useState(DOC_SECTIONS[0].id);
  const [query, setQuery] = useState('');

  const filtered = useMemo(() => {
    const q = query.trim().toLowerCase();
    if (!q) return DOC_SECTIONS;
    return DOC_SECTIONS.filter((sec) => {
      const hay = [
        sec.title,
        sec.summary,
        sec.sourceRef,
        ...sec.keywords,
        ...sec.blocks.flatMap((b) => [
          b.text ?? '',
          b.code ?? '',
          ...(b.items ?? []),
          ...(b.rows ?? []).flat(),
        ]),
      ]
        .join(' ')
        .toLowerCase();
      return hay.includes(q);
    });
  }, [query]);

  const activeSection = filtered.find((s) => s.id === activeId) ?? filtered[0] ?? null;

  return (
    <>
      <section className="page-hero">
        <div className="container" style={{ display: 'flex', flexWrap: 'wrap', alignItems: 'flex-end', justifyContent: 'space-between', gap: '1rem' }}>
          <div>
            <div className="eyebrow">Documentation · {SITE.versionTag}</div>
            <h1>Technical Documentation</h1>
            <p>
              Searchable quick reference synced with the repository Markdown guides, Doxygen C++
              headers, DocFX C# XML docs, and Official Technical Handbook ({SITE.versionTag}).
            </p>
          </div>
          <a href={SITE.handbookFile} download={SITE.handbookName} className="btn btn-secondary btn-sm">
            <BookOpen size={15} />
            PDF Handbook ({SITE.versionTag})
          </a>
        </div>
      </section>

      <div className="container docs-layout">
        <aside className="docs-sidebar" aria-label="Documentation navigation">
          <div className="docs-search">
            <Search size={14} />
            <input
              type="search"
              value={query}
              onChange={(e) => setQuery(e.target.value)}
              placeholder="Search documentation..."
              aria-label="Search documentation"
            />
          </div>
          <div className="docs-nav-list">
            {filtered.map((sec) => (
              <button
                key={sec.id}
                type="button"
                className={`docs-nav-btn${activeSection?.id === sec.id ? ' active' : ''}`}
                onClick={() => setActiveId(sec.id)}
              >
                {sec.title}
              </button>
            ))}
            {filtered.length === 0 && (
              <p style={{ fontSize: '0.83rem', color: 'var(--text-muted)', margin: '0.5rem 0' }}>
                No matching sections for “{query}”.
              </p>
            )}
          </div>

          <div style={{ marginTop: '1.1rem', paddingTop: '0.9rem', borderTop: '1px solid var(--border)' }}>
            <div style={{ fontSize: '0.7rem', fontFamily: 'var(--font-mono)', textTransform: 'uppercase', letterSpacing: '0.08em', color: 'var(--brass-bright)', marginBottom: '0.5rem' }}>
              Full Guides on GitHub
            </div>
            <ul style={{ listStyle: 'none', margin: 0, padding: 0, display: 'flex', flexDirection: 'column', gap: '0.35rem' }}>
              {DOC_PORTAL_LINKS.filter((l) => l.external).map((l) => (
                <li key={l.title}>
                  <a href={l.href} target="_blank" rel="noreferrer" style={{ fontSize: '0.8rem', color: 'var(--text-muted)', display: 'inline-flex', alignItems: 'center', gap: '0.3rem' }}>
                    {l.title} <ExternalLink size={10} />
                  </a>
                </li>
              ))}
            </ul>
          </div>
        </aside>

        <article className="docs-article">
          {activeSection ? (
            <>
              <div style={{ display: 'flex', flexWrap: 'wrap', alignItems: 'center', gap: '0.45rem', marginBottom: '0.6rem' }}>
                <span className="pill pill-brass">{SITE.versionTag}</span>
                <span className="pill" style={{ fontSize: '0.7rem' }}>
                  Source: {activeSection.sourceRef}
                </span>
              </div>
              <h2>{activeSection.title}</h2>
              <p style={{ color: 'var(--text-muted)', marginTop: 0, marginBottom: '1.15rem' }}>
                {activeSection.summary}
              </p>
              {activeSection.blocks.map((blk, idx) => renderBlock(blk, idx))}
            </>
          ) : (
            <p>Clear the search box to browse all documentation sections.</p>
          )}
        </article>
      </div>
    </>
  );
}
