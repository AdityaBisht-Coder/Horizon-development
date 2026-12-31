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
            <a href="#home" onClick={go('home')} className="brand" style={{ marginBottom: '0.75rem' }}>
              <img src={SITE.logo} alt="Horizon Engine logo" className="brand-logo" />
              <span>{SITE.name}</span>
            </a>
            <p style={{ margin: 0, fontSize: '0.88rem', color: 'var(--silver-muted)', maxWidth: 320 }}>
              A lightweight, free, and open-source 3D game engine written in C++20 with OpenGL 3.3 Core
              and genuine .NET 8+ CoreCLR C# scripting.
            </p>
          </div>

          <div className="footer-col">
            <h4>Product</h4>
            <ul>
              <li><a href="#features" onClick={go('features')}>Features</a></li>
              <li><a href="#download" onClick={go('download')}>Download {SITE.versionTag}</a></li>
              <li><a href="#showcase" onClick={go('showcase')}>Showcase</a></li>
              <li><a href="#roadmap" onClick={go('roadmap')}>Roadmap</a></li>
            </ul>
          </div>

          <div className="footer-col">
            <h4>Resources</h4>
            <ul>
              <li><a href="#docs" onClick={go('docs')}>Documentation Portal</a></li>
              <li><a href={SITE.handbookFile} download={SITE.handbookName}>PDF Handbook</a></li>
              <li><a href="#about" onClick={go('about')}>About &amp; Philosophy</a></li>
              <li>
                <a href={SITE.dotnetUrl} target="_blank" rel="noreferrer">
                  .NET 8.0 Runtime <ExternalLink size={11} style={{ display: 'inline', verticalAlign: 'middle' }} />
                </a>
              </li>
            </ul>
          </div>

          <div className="footer-col">
            <h4>Open Source</h4>
            <ul>
              <li>
                <a href={SITE.repoUrl} target="_blank" rel="noreferrer">
                  GitHub Repository <ExternalLink size={11} style={{ display: 'inline', verticalAlign: 'middle' }} />
                </a>
              </li>
              <li>
                <a href={SITE.releasesUrl} target="_blank" rel="noreferrer">
                  Releases <ExternalLink size={11} style={{ display: 'inline', verticalAlign: 'middle' }} />
                </a>
              </li>
              <li>
                <a href={`${SITE.repoUrl}/blob/main/LICENSE`} target="_blank" rel="noreferrer">
                  MIT License <ExternalLink size={11} style={{ display: 'inline', verticalAlign: 'middle' }} />
                </a>
              </li>
            </ul>
          </div>
        </div>

        <div className="footer-bottom">
          <span>&copy; 2026 Horizon Engine contributors · MIT License · Horizon Drive is a separate proprietary game</span>
          <span style={{ fontFamily: 'var(--font-mono)', fontSize: '0.78rem' }}>
            Current Release: {SITE.versionTag} · {SITE.graphicsApi} · {SITE.platform}
          </span>
        </div>
      </div>
    </footer>
  );
}
