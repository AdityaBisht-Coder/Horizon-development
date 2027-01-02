import { useEffect } from 'react';
import { X } from 'lucide-react';
import { VerifiedScreenshot } from '../data/site';

interface ScreenshotLightboxProps {
  shot: VerifiedScreenshot | null;
  onClose: () => void;
}

export function ScreenshotLightbox({ shot, onClose }: ScreenshotLightboxProps) {
  useEffect(() => {
    if (!shot) return;
    const onKey = (e: KeyboardEvent) => {
      if (e.key === 'Escape') onClose();
    };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, [shot, onClose]);

  if (!shot) return null;

  return (
    <div
      className="lightbox-backdrop"
      role="dialog"
      aria-modal="true"
      aria-label={shot.title}
      onClick={onClose}
    >
      <div className="lightbox-panel" onClick={(e) => e.stopPropagation()}>
        <div className="lightbox-header">
          <h3>{shot.title}</h3>
          <button
            type="button"
            className="lightbox-close"
            onClick={onClose}
            aria-label="Close screenshot preview"
          >
            <X size={16} />
          </button>
        </div>
        <div className="lightbox-body">
          <img src={shot.src} alt={shot.alt} />
        </div>
        <div className="lightbox-footer">
          <span>{shot.caption}</span>
          <span style={{ fontFamily: 'var(--font-mono)', fontSize: '0.72rem', color: 'var(--text-muted)' }}>
            {shot.version} · {shot.repoSource}
          </span>
        </div>
      </div>
    </div>
  );
}
