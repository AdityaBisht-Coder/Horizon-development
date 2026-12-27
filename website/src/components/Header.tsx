import { useState } from 'react';
import { Menu, X, Download } from 'lucide-react';
import { NAV_ITEMS, PageRoute, SITE } from '../data/site';

interface HeaderProps {
  route: PageRoute;
  onNavigate: (route: PageRoute) => void;
}

export function Header({ route, onNavigate }: HeaderProps) {
  const [mobileOpen, setMobileOpen] = useState(false);

  const handleNav = (id: PageRoute) => {
    onNavigate(id);
    setMobileOpen(false);
  };

  return (
    <header className="site-header">
      <div className="container header-inner">
        <a
          href="#home"
          className="brand"
          onClick={(e) => {
            e.preventDefault();
            handleNav('home');
          }}
        >
          <img src={SITE.logo} alt="Horizon Engine logo" className="brand-logo" />
          <span>{SITE.name}</span>
          <span className="brand-ver">{SITE.versionTag}</span>
        </a>

        <nav className="nav-desktop" aria-label="Primary">
          {NAV_ITEMS.map((item) => (
            <a
              key={item.id}
              href={`#${item.id}`}
              className={`nav-link${route === item.id ? ' active' : ''}`}
              aria-current={route === item.id ? 'page' : undefined}
              onClick={(e) => {
                e.preventDefault();
                handleNav(item.id);
              }}
            >
              {item.label}
            </a>
          ))}
        </nav>

        <div className="header-actions">
          <a
            href="#download"
            className="btn btn-primary btn-sm btn-desktop-only"
            onClick={(e) => {
              e.preventDefault();
              handleNav('download');
            }}
          >
            <Download size={15} />
            Download
          </a>
          <button
            type="button"
            className="mobile-toggle"
            aria-label={mobileOpen ? 'Close navigation menu' : 'Open navigation menu'}
            aria-expanded={mobileOpen}
            onClick={() => setMobileOpen((prev) => !prev)}
          >
            {mobileOpen ? <X size={20} /> : <Menu size={20} />}
          </button>
        </div>
      </div>

      <nav className={`nav-mobile${mobileOpen ? ' open' : ''}`} aria-label="Mobile">
        {NAV_ITEMS.map((item) => (
          <a
            key={item.id}
            href={`#${item.id}`}
            className={`nav-link${route === item.id ? ' active' : ''}`}
            aria-current={route === item.id ? 'page' : undefined}
            onClick={(e) => {
              e.preventDefault();
              handleNav(item.id);
            }}
          >
            {item.label}
          </a>
        ))}
        <a
          href="#download"
          className="btn btn-primary"
          style={{ marginTop: '0.5rem' }}
          onClick={(e) => {
            e.preventDefault();
            handleNav('download');
          }}
        >
          <Download size={16} />
          Download {SITE.versionTag}
        </a>
      </nav>
    </header>
  );
}
