import { ExternalLink } from 'lucide-react';
import { PageRoute, SITE } from '../data/site';

interface FooterProps {
  onNavigate: (route: PageRoute) => void;
}

export function Footer({ onNavigate }: FooterProps) {
  const go = (route: PageRoute) => (e: React.MouseEvent<HTMLAnchorElement>) => {
    e.preventDefault();
    onNavigate(route);
  };

  return (
    <footer className="site-footer">
      <div className="container">
        <div className="footer-grid">
          <div className="footer-col">
            <a href="#home" onClick={go('home')} className="brand" style={{ marginBottom: '0.65rem' }}>
              <img src={SITE.logo} alt="Horizon Engine emblem" className="brand-logo" />
              <span>{SITE.name}</span>
            </a>
            <p style={{ margin: '0 0 0.45rem', fontSize: '0.86rem', color: 'var(--brass-bright)', fontWeight: 500 }}>
              {SITE.motto}
            </p>
            <p style={{ margin: 0, fontSize: '0.84rem', color: 'var(--text-muted)', maxWidth: 330 }}>
              {SITE.brand} — free and open-source MIT-licensed C++20 game engine with OpenGL 3.3 Core
              rendering, Horizon Studio, and .NET 8+ CoreCLR C# scripting.
            </p>
          </div>

          <div className="footer-col">
            <h4>Engine</h4>
            <ul>
              <li><a href="#features" onClick={go('features')}>Features</a></li>
              <li><a href="#showcase" onClick={go('showcase')}>Showcase</a></li>
              <li><a href="#roadmap" onClick={go('roadmap')}>Roadmap</a></li>
              <li><a href="#about" onClick={go('about')}>About</a></li>
            </ul>
          </div>

          <div className="footer-col">
            <h4>Documentation</h4>
            <ul>
              <li><a href="#docs" onClick={go('docs')}>Docs Portal</a></li>
              <li><a href={SITE.handbookFile} download={SITE.handbookName}>PDF Handbook ({SITE.versionTag})</a></li>
              <li>
                <a href={`${SITE.docsBlobBase}/architecture/overview.md`} target="_blank" rel="noreferrer">
                  Architecture <ExternalLink size={11} style={{ display: 'inline', verticalAlign: 'middle' }} />
                </a>
              </li>
              <li>
                <a href={`${SITE.docsBlobBase}/api/index.md`} target="_blank" rel="noreferrer">
                  API Reference <ExternalLink size={11} style={{ display: 'inline', verticalAlign: 'middle' }} />
                </a>
              </li>
            </ul>
          </div>

          <div className="footer-col">
            <h4>Project</h4>
            <ul>
              <li>
                <a href={SITE.repoUrl} target="_blank" rel="noreferrer">
                  GitHub <ExternalLink size={11} style={{ display: 'inline', verticalAlign: 'middle' }} />
                </a>
              </li>
              <li>
                <a href={SITE.releasesUrl} target="_blank" rel="noreferrer">
                  Releases <ExternalLink size={11} style={{ display: 'inline', verticalAlign: 'middle' }} />
                </a>
              </li>
              <li>
                <a href={SITE.issuesUrl} target="_blank" rel="noreferrer">
                  Issues <ExternalLink size={11} style={{ display: 'inline', verticalAlign: 'middle' }} />
                </a>
              </li>
              <li>
                <a href={SITE.licenseUrl} target="_blank" rel="noreferrer">
                  MIT License <ExternalLink size={11} style={{ display: 'inline', verticalAlign: 'middle' }} />
                </a>
              </li>
            </ul>
          </div>
        </div>

        <div className="footer-bottom">
          <span>
            &copy; 2026 Horizon Engine contributors · {SITE.brand} · MIT License · Horizon Drive is a separate proprietary game
          </span>
          <span style={{ fontFamily: 'var(--font-mono)', fontSize: '0.75rem' }}>
            {SITE.versionTag} · {SITE.graphicsApi} · {SITE.platform}
          </span>
        </div>
      </div>
    </footer>
  );
}
