import { useState } from 'react';
import { Archive, BookOpen, ChevronDown, Download, ExternalLink, FileCheck2, ShieldCheck } from 'lucide-react';
import { CodeBlock } from '../components/CodeBlock';
import { FAQ_ITEMS, PREVIOUS_RELEASES, SITE } from '../data/site';

export function DownloadPage() {
  const [openFaq, setOpenFaq] = useState<number | null>(0);

  return (
    <>
      <section className="page-hero">
        <div className="container">
          <div className="eyebrow">Release Center · {SITE.versionTag}</div>
          <h1>Releases &amp; Downloads</h1>
          <p>
            Official public MIT releases for Windows x64—FMOD-free with Jolt Physics v5.7.0
            enabled by default and zero proprietary game assets.
          </p>
        </div>
      </section>

      <section className="section-tight">
        <div className="container">
          <div className="grid grid-2" style={{ marginBottom: '1.75rem' }}>
            <div className="card card-static" style={{ borderTop: '2px solid var(--brass)' }}>
              <span className="pill pill-brass" style={{ marginBottom: '0.75rem' }}>
                Latest Stable · Windows x64
              </span>
              <h2 style={{ margin: '0 0 0.45rem', color: 'var(--text-bright)', fontSize: '1.4rem' }}>
                Horizon Engine {SITE.versionTag} Setup
              </h2>
              <p style={{ marginBottom: '0.9rem', fontSize: '0.9rem' }}>
                Inno Setup 6 wizard hosted directly on GitHub Releases. Includes Horizon Studio,
                managed C# assemblies, the <code className="inline-code">SkyCollectorCS</code>{' '}
                example, and .NET 8+ runtime detection.
              </p>
              <div style={{ fontFamily: 'var(--font-mono)', fontSize: '0.73rem', color: 'var(--text-muted)', marginBottom: '1rem', wordBreak: 'break-all' }}>
                <div>File: {SITE.installerName}</div>
                <div>Size: {SITE.installerSize}</div>
                <div>SHA-256: {SITE.installerSha256}</div>
              </div>
              <div style={{ display: 'flex', flexWrap: 'wrap', gap: '0.55rem' }}>
                <a href={SITE.installerUrl} className="btn btn-primary btn-sm">
                  <Download size={15} /> Download Installer
                </a>
                <a href={SITE.checksumsUrl} className="btn btn-secondary btn-sm">
                  <FileCheck2 size={14} /> Checksums
                </a>
                <a href={SITE.releaseV0392Url} target="_blank" rel="noreferrer" className="btn btn-ghost btn-sm">
                  Release Page <ExternalLink size={12} />
                </a>
              </div>
            </div>

            <div className="card card-static">
              <span className="pill" style={{ marginBottom: '0.75rem' }}>Official Documentation · PDF</span>
              <h2 style={{ margin: '0 0 0.45rem', color: 'var(--text-bright)', fontSize: '1.4rem' }}>
                Official Handbook {SITE.versionTag}
              </h2>
              <p style={{ marginBottom: '0.9rem', fontSize: '0.9rem' }}>
                58-page technical reference covering installation, Horizon Studio workflows,
                rendering, PBR materials, asset registry v2, physics, audio, C++20, and C# scripting.
              </p>
              <div style={{ fontFamily: 'var(--font-mono)', fontSize: '0.73rem', color: 'var(--text-muted)', marginBottom: '1rem', wordBreak: 'break-all' }}>
                <div>File: {SITE.handbookName}</div>
                <div>Size: {SITE.handbookSize}</div>
                <div>SHA-256: {SITE.handbookSha256}</div>
              </div>
              <div style={{ display: 'flex', flexWrap: 'wrap', gap: '0.55rem' }}>
                <a href={SITE.handbookFile} download={SITE.handbookName} className="btn btn-secondary btn-sm">
                  <BookOpen size={14} /> Download PDF
                </a>
                <a href={SITE.handbookReleaseUrl} target="_blank" rel="noreferrer" className="btn btn-ghost btn-sm">
                  GitHub Mirror <ExternalLink size={12} />
                </a>
              </div>
            </div>
          </div>

          <div className="callout callout-warn">
            <strong>Unsigned Community Build:</strong> The Windows installer is not yet Authenticode
            code-signed, so SmartScreen may display an unknown publisher prompt. Verify the SHA-256
            checksum or compile from source using <code className="inline-code">BUILDING.md</code>.
          </div>

          <h2 style={{ margin: '2.25rem 0 0.7rem', color: 'var(--text-bright)' }}>
            Release Notes — {SITE.versionTag}
          </h2>
          <div className="card card-static">
            <div style={{ display: 'flex', alignItems: 'center', gap: '0.5rem', marginBottom: '0.5rem' }}>
              <ShieldCheck size={17} style={{ color: 'var(--brass-bright)' }} />
              <h3 style={{ margin: 0 }}>Jolt Physics Runtime Connection &amp; Vehicle Dynamics</h3>
            </div>
            <ul style={{ margin: '0.4rem 0 0', paddingLeft: '1.25rem', color: 'var(--text)', fontSize: '0.9rem' }}>
              <li>Connected <code className="inline-code">HorizonJolt</code> (Jolt Physics v5.7.0, MIT) directly to <code className="inline-code">ScriptEngine</code> via an isolated PIMPL state with zero Jolt header leaks.</li>
              <li>Added <code className="inline-code">--physics horizon|jolt</code> CLI flag and Editor backend selector; built-in Horizon Physics remains the default with zero silent fallback.</li>
              <li>Fixed Jolt anti-roll bar stiffness units, applied lateral tire forces at the contact patch, and regularized low-speed longitudinal slip.</li>
              <li>Preserved <code className="inline-code">kScriptingAbiVersion = 4</code>, <code className="inline-code">HORIZON_SCENE 2</code>, and <code className="inline-code">.hveh</code> compatibility across all C# scripts.</li>
            </ul>
            <div style={{ marginTop: '0.9rem' }}>
              <a href={SITE.changelogUrl} target="_blank" rel="noreferrer" className="btn btn-ghost btn-sm">
                Full CHANGELOG.md <ExternalLink size={12} />
              </a>
            </div>
          </div>

          <h2 style={{ margin: '2.25rem 0 0.7rem', color: 'var(--text-bright)' }}>Build Requirements &amp; Quick Start</h2>
          <CodeBlock
            lang="powershell"
            label="Verify checksum, .NET runtime, or build from source"
            code={`Get-FileHash .\\HorizonEngine-${SITE.version}-Setup.exe -Algorithm SHA256\ndotnet --list-runtimes\n\n# Build public MIT Release from source (x64 Native Tools prompt)\ncmake -S . -B build/release_nofmod -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DHORIZON_ENABLE_FMOD=OFF\ncmake --build build/release_nofmod --target Horizon`}
          />

          <h2 style={{ margin: '2.5rem 0 0.7rem', color: 'var(--text-bright)', display: 'flex', alignItems: 'center', gap: '0.5rem' }}>
            <Archive size={19} style={{ color: 'var(--brass-bright)' }} /> Previous Releases
          </h2>
          <p style={{ margin: '0 0 1rem', color: 'var(--text-muted)', fontSize: '0.9rem' }}>
            Archived releases linked directly to tracked repository artifacts and official GitHub Release tags.
          </p>
          <div className="grid grid-2">
            {PREVIOUS_RELEASES.map((rel) => (
              <article key={rel.version} className="card card-static">
                <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center', gap: '0.5rem', marginBottom: '0.55rem' }}>
                  <span className="pill">{rel.tag}</span>
                  <a href={rel.releaseUrl} target="_blank" rel="noreferrer" style={{ fontSize: '0.76rem', fontFamily: 'var(--font-mono)' }}>
                    GitHub Release <ExternalLink size={11} style={{ display: 'inline', verticalAlign: 'middle' }} />
                  </a>
                </div>
                <h3 style={{ margin: '0 0 0.25rem' }}>{rel.title}</h3>
                <p style={{ margin: '0 0 0.85rem', fontSize: '0.86rem' }}>{rel.notes}</p>
                <div style={{ display: 'flex', flexWrap: 'wrap', gap: '0.45rem' }}>
                  {rel.installer && (
                    <a href={rel.installer.href} download={rel.installer.name} className="btn btn-secondary btn-sm">
                      <Download size={13} /> Installer
                    </a>
                  )}
                  {rel.handbook && (
                    <a href={rel.handbook.href} download={rel.handbook.name} className="btn btn-ghost btn-sm">
                      <BookOpen size={13} /> Handbook PDF
                    </a>
                  )}
                </div>
              </article>
            ))}
          </div>

          <h2 style={{ margin: '2.5rem 0 0.8rem', color: 'var(--text-bright)' }}>Frequently Asked Questions</h2>
          <div className="faq-list">
            {FAQ_ITEMS.map((item, idx) => {
              const isOpen = openFaq === idx;
              return (
                <div key={item.q} className="faq-item">
                  <button
                    type="button"
                    className="faq-q"
                    aria-expanded={isOpen}
                    onClick={() => setOpenFaq(isOpen ? null : idx)}
                  >
                    <span>{item.q}</span>
                    <ChevronDown
                      size={17}
                      style={{
                        flexShrink: 0,
                        transform: isOpen ? 'rotate(180deg)' : 'rotate(0deg)',
                        color: 'var(--brass-bright)',
                      }}
                    />
                  </button>
                  {isOpen && <div className="faq-a">{item.a}</div>}
                </div>
              );
            })}
          </div>
        </div>
      </section>
    </>
  );
}
