import { useEffect, useState } from 'react';
import { Footer } from './components/Footer';
import { Header } from './components/Header';
import { PageRoute, SITE } from './data/site';
import { AboutPage } from './pages/AboutPage';
import { DocsPage } from './pages/DocsPage';
import { DownloadPage } from './pages/DownloadPage';
import { FeaturesPage } from './pages/FeaturesPage';
import { HomePage } from './pages/HomePage';
import { RoadmapPage } from './pages/RoadmapPage';
import { ShowcasePage } from './pages/ShowcasePage';

const VALID_ROUTES: PageRoute[] = [
  'home',
  'features',
  'download',
  'docs',
  'showcase',
  'roadmap',
  'about',
];

const ROUTE_TITLES: Record<PageRoute, string> = {
  home: `${SITE.name} — Create Without Limits (${SITE.versionTag})`,
  features: `Features — ${SITE.name} ${SITE.versionTag}`,
  download: `Download — ${SITE.name} ${SITE.versionTag}`,
  docs: `Documentation — ${SITE.name} ${SITE.versionTag}`,
  showcase: `Showcase — ${SITE.name} ${SITE.versionTag}`,
  roadmap: `Roadmap — ${SITE.name} ${SITE.versionTag}`,
  about: `About — ${SITE.name} ${SITE.versionTag}`,
};

function readHashRoute(): PageRoute {
  const raw = window.location.hash.replace(/^#/, '').toLowerCase() as PageRoute;
  return VALID_ROUTES.includes(raw) ? raw : 'home';
}

export function App() {
  const [route, setRoute] = useState<PageRoute>(() => readHashRoute());

  useEffect(() => {
    const onHash = () => setRoute(readHashRoute());
    window.addEventListener('hashchange', onHash);
    return () => window.removeEventListener('hashchange', onHash);
  }, []);

  useEffect(() => {
    document.title = ROUTE_TITLES[route];
    window.scrollTo({ top: 0, behavior: 'auto' });
  }, [route]);

  const navigate = (next: PageRoute) => {
    if (window.location.hash !== `#${next}`) {
      window.location.hash = next;
    }
    setRoute(next);
  };

  return (
    <>
      <a href="#main-content" className="skip-link">
        Skip to content
      </a>
      <Header route={route} onNavigate={navigate} />
      <main id="main-content" key={route} className="page-shell">
        {route === 'home' && <HomePage onNavigate={navigate} />}
        {route === 'features' && <FeaturesPage />}
        {route === 'download' && <DownloadPage />}
        {route === 'docs' && <DocsPage />}
        {route === 'showcase' && <ShowcasePage />}
        {route === 'roadmap' && <RoadmapPage />}
        {route === 'about' && <AboutPage />}
      </main>
      <Footer onNavigate={navigate} />
    </>
  );
}
