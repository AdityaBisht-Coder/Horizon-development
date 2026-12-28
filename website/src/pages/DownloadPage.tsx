import { useState } from 'react';
import { Archive, BookOpen, ChevronDown, Download, ExternalLink, ShieldCheck } from 'lucide-react';
import { CodeBlock } from '../components/CodeBlock';
import { FAQ_ITEMS, PREVIOUS_RELEASES, SITE } from '../data/site';

export function DownloadPage() {
  const [openFaq, setOpenFaq] = useState<number | null>(0);

  return (
    <>
      <section className="page-hero">
        <div className="container">
          <div className="eyebrow">Release Center · {SITE.versionTag}</div>
          <h1>Download Horizon Engine</h1>
          <p>
            Free, open source, and MIT licensed. Download the Windows x64 installer or the official
            57-page PDF handbook—both verified directly from this workspace.
          </p>
        </div>
      </section>

      <section className="section-tight">
        <div className="container">
          <div className="grid grid-2" style={{ marginBottom: '2rem' }}>
            <div className="card card-static" style={{ borderTop: '3px solid var(--brass)' }}>
              <span className="pill pill-brass" style={{ marginBottom: '0.8rem' }}>Recommended · Windows x64</span>
              <h2 style={{ margin: '0 0 0.45rem', color: 'var(--silver-bright)', fontSize: '1.45rem' }}>
                Horizon Engine {SITE.versionTag} Setup
              </h2>
              <p style={{ marginBottom: '1rem', fontSize: '0.92rem' }}>
                Official Inno Setup 6.7.3 wizard with .NET 8+ runtime check, selectable components
                (Core, Examples, Documentation), Start Menu shortcuts, optional Desktop icon, and
                safe uninstallation that preserves user projects.
              </p>
              <div style={{ fontFamily: 'var(--font-mono)', fontSize: '0.77rem', color: 'var(--silver-muted)', marginBottom: '1.1rem', wordBreak: 'break-all' }}>
                <div>File: {SITE.installerName}</div>
                <div>Size: {SITE.installerSize}</div>
                <div>SHA-256: {SITE.installerSha256}</div>
              </div>
              <div style={{ display: 'flex', flexWrap: 'wrap', gap: '0.6rem' }}>
                <a href={SITE.installerFile} download={SITE.installerName} className="btn btn-primary">
                  <Download size={16} /> Download Installer
                </a>
                <a href={SITE.releasesUrl} target="_blank" rel="noreferrer" className="btn btn-secondary">
                  GitHub Releases <ExternalLink size={14} />
                </a>
              </div>
            </div>

            <div className="card card-static">
              <span className="pill" style={{ marginBottom: '0.8rem' }}>Official Documentation · PDF</span>
              <h2 style={{ margin: '0 0 0.45rem', color: 'var(--silver-bright)', fontSize: '1.45rem' }}>
                Official Handbook {SITE.versionTag}
              </h2>
              <p style={{ marginBottom: '1rem', fontSize: '0.92rem' }}>
                35 chapters across 8 parts—updated for v0.37.1 with Welcome Screen, Asset Browser,
                Material Editor (.hmat), async GPU Profiler &amp; Benchmarks, transactional project opening,
                viewport camera, ray-based object picking, Move/Rotate/Scale gizmos, undo/redo, PBR rendering,
                spatial-grid physics, C++20, C# scripting, tutorial, and API reference.
              </p>
              <div style={{ fontFamily: 'var(--font-mono)', fontSize: '0.77rem', color: 'var(--silver-muted)', marginBottom: '1.1rem', wordBreak: 'break-all' }}>
                <div>File: {SITE.handbookName}</div>
                <div>Size: {SITE.handbookSize}</div>
                <div>SHA-256: {SITE.handbookSha256}</div>
              </div>
              <div style={{ display: 'flex', flexWrap: 'wrap', gap: '0.6rem' }}>
                <a href={SITE.handbookFile} download={SITE.handbookName} className="btn btn-secondary">
                  <BookOpen size={16} /> Download PDF Handbook
                </a>
                <a href={SITE.repoUrl} target="_blank" rel="noreferrer" className="btn btn-ghost">
                  Source Code <ExternalLink size={14} />
                </a>
              </div>
            </div>
          </div>

          <div className="callout callout-warn">
            <strong>Unsigned Development Build &amp; Hosting Note:</strong> The local installer is not yet
            Authenticode code-signed, so Windows SmartScreen may show an unknown publisher prompt. Always
            verify the SHA-256 hash or compile from source using <code className="inline-code">tools/build_installer.ps1</code>.
          </div>

          <h2 style={{ margin: '2.25rem 0 0.75rem', color: 'var(--silver-bright)' }}>System Requirements</h2>
          <div className="table-wrap">
            <table>
              <thead>
                <tr>
                  <th>Requirement</th>
                  <th>Minimum Verified</th>
                  <th>Notes</th>
                </tr>
              </thead>
              <tbody>
                <tr>
                  <td><strong>Operating System</strong></td>
                  <td>Windows 10 / 11 (64-bit x64)</td>
                  <td>Enforced by installer.</td>
                </tr>
                <tr>
                  <td><strong>Graphics GPU</strong></td>
                  <td>OpenGL 3.3 Core compatible</td>
                  <td>Supports integrated Intel graphics (use Low preset for oldest GPUs).</td>
                </tr>
                <tr>
                  <td><strong>Runtime Dependency</strong></td>
                  <td>.NET 8.0 (x64) Runtime or newer major (.NET 9/10)</td>
                  <td>
                    Required for CoreCLR C# hosting (<a href={SITE.dotnetUrl} target="_blank" rel="noreferrer">Official Microsoft download</a>). Full SDK is NOT required to run.
                  </td>
                </tr>
                <tr>
                  <td><strong>Optional Script Compiler</strong></td>
                  <td>VS Build Tools Roslyn <code className="inline-code">csc.exe</code> or .NET SDK</td>
                  <td>Only needed when compiling new C# scripts or building C++ source.</td>
                </tr>
              </tbody>
            </table>
          </div>

          <h2 style={{ margin: '2.25rem 0 0.75rem', color: 'var(--silver-bright)' }}>Quick Install &amp; Build Commands</h2>
          <CodeBlock
            lang="powershell"
            label="Verify .NET runtime & build from source"
            code={`dotnet --list-runtimes\n\n# Or build Horizon Engine v${SITE.version} from source (x64 Native Tools prompt)\ncmake -S . -B build/release -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release\ncmake --build build/release\nctest --test-dir build/release --output-on-failure`}
          />

          <div className="card card-static" style={{ marginTop: '2rem' }}>
            <div style={{ display: 'flex', alignItems: 'center', gap: '0.5rem', marginBottom: '0.5rem' }}>
              <ShieldCheck size={18} style={{ color: 'var(--brass-bright)' }} />
              <h3 style={{ margin: 0 }}>Release Notes — {SITE.versionTag} (Complete Viewport Interaction System)</h3>
            </div>
            <ul style={{ margin: '0.4rem 0 0', paddingLeft: '1.25rem', color: 'var(--silver)', fontSize: '0.92rem' }}>
              <li>Pivot-based camera controls: RMB orbit (clamped ±89°), MMB pan, wheel zoom, <code className="inline-code">F</code> focus, and <code className="inline-code">Home</code> reset—hover never rotates the camera.</li>
              <li>Exact Gauss-Jordan unprojection + double-sided Möller–Trumbore ray-vs-triangle picking with meshless light proxies and <code className="inline-code">Ctrl+Click</code> multi-selection.</li>
              <li>Interactive 3D Move (4-fin cones), Rotate (48-segment rings), and Scale (3D end-cubes + brass uniform center handle) gizmos with Local/Global toggle and configurable <code className="inline-code">SnapCfg</code>.</li>
              <li>Strict <code className="inline-code">ViewportInteractionMode</code> priority state machine, <code className="inline-code">Escape</code> cancel restore, and single-entry multi-object undo/redo transactions.</li>
              <li>Verified with 14/14 Release &amp; Debug CTest suites (including <code className="inline-code">ViewportInteractionTest</code>), Inno Setup installer upgrade QA, and 57-page PDF Handbook.</li>
            </ul>
          </div>

          <h2 style={{ margin: '2.5rem 0 0.75rem', color: 'var(--silver-bright)', display: 'flex', alignItems: 'center', gap: '0.5rem' }}>
            <Archive size={20} style={{ color: 'var(--brass-bright)' }} /> Previous Releases Archive
          </h2>
          <p style={{ margin: '0 0 1.1rem', color: 'var(--silver-muted)', fontSize: '0.93rem' }}>
            Historical release artifacts preserved intact. Only genuine available binaries are linked—unavailable
            historical packages are labeled explicitly rather than redirected.
          </p>
          <div className="grid grid-2">
            {PREVIOUS_RELEASES.map((rel) => (
              <article key={rel.version} className="card card-static">
                <span className="pill" style={{ marginBottom: '0.65rem' }}>{rel.tag} · Archived</span>
                <h3 style={{ margin: '0 0 0.35rem', color: 'var(--silver-bright)' }}>
                  Horizon Engine {rel.tag}
                </h3>
                <p style={{ margin: '0 0 0.55rem', fontSize: '0.88rem', color: 'var(--brass-bright)' }}>
                  {rel.title}
                </p>
                <p style={{ margin: '0 0 0.9rem', fontSize: '0.88rem' }}>{rel.notes}</p>
                {(rel.installer || rel.handbook) ? (
                  <div style={{ display: 'flex', flexDirection: 'column', gap: '0.55rem' }}>
                    {rel.installer ? (
                      <div style={{ fontFamily: 'var(--font-mono)', fontSize: '0.73rem', color: 'var(--silver-muted)', wordBreak: 'break-all' }}>
                        <div>Installer: {rel.installer.name} · {rel.installer.size}</div>
                        <div>SHA-256: {rel.installer.sha256}</div>
                      </div>
                    ) : (
                      <div style={{ fontSize: '0.8rem', color: 'var(--silver-muted)' }}>Installer binary: Unavailable</div>
                    )}
                    {rel.handbook ? (
                      <div style={{ fontFamily: 'var(--font-mono)', fontSize: '0.73rem', color: 'var(--silver-muted)', wordBreak: 'break-all' }}>
                        <div>Handbook: {rel.handbook.name} · {rel.handbook.size}</div>
                        <div>SHA-256: {rel.handbook.sha256}</div>
                      </div>
                    ) : (
                      <div style={{ fontSize: '0.8rem', color: 'var(--silver-muted)' }}>PDF handbook: Unavailable</div>
                    )}
                    <div style={{ display: 'flex', flexWrap: 'wrap', gap: '0.5rem', marginTop: '0.35rem' }}>
                      {rel.installer && (
                        <a href={rel.installer.href} download={rel.installer.name} className="btn btn-secondary btn-sm">
                          <Download size={14} /> Installer ({rel.tag})
                        </a>
                      )}
                      {rel.handbook && (
                        <a href={rel.handbook.href} download={rel.handbook.name} className="btn btn-ghost btn-sm">
                          <BookOpen size={14} /> Handbook ({rel.tag})
                        </a>
                      )}
                    </div>
                  </div>
                ) : (
                  <div style={{ fontSize: '0.84rem', color: 'var(--silver-muted)', fontStyle: 'italic' }}>
                    {rel.archiveNote}
                  </div>
                )}
              </article>
            ))}
          </div>

          <h2 style={{ margin: '2.5rem 0 0.85rem', color: 'var(--silver-bright)' }}>Frequently Asked Questions</h2>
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
                      size={18}
                      style={{
                        flexShrink: 0,
                        transform: isOpen ? 'rotate(180deg)' : 'rotate(0deg)',
                        transition: 'transform 0.18s ease',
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
