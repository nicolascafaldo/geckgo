import React, { useMemo, useState } from 'react';
import { Check, Copy, Download, Monitor, ShieldCheck, Terminal } from 'lucide-react';
import { buildNativeSourceFiles } from '../../data/nativeSourceTree';
import { downloadSourceTarGz } from '../../engine/tarGzExport';
import { usePWAInstall } from '../../hooks/usePWAInstall';
import { LanPolicyConfig } from '../../types/browser';
import { GeckGoLogo } from '../GeckGoLogo';

interface DesktopAppPageProps {
  policy: LanPolicyConfig;
  onNavigate: (url: string) => void;
}

function downloadTextFile(filename: string, content: string, mimeType: string) {
  const blob = new Blob([content], { type: mimeType });
  const url = URL.createObjectURL(blob);
  const a = document.createElement('a');
  a.href = url;
  a.download = filename;
  document.body.appendChild(a);
  a.click();
  document.body.removeChild(a);
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

export const DesktopAppPage: React.FC<DesktopAppPageProps> = ({ policy, onNavigate }) => {
  const { isInstallable, isInstalled, isIOS, install } = usePWAInstall();
  const [statusMessage, setStatusMessage] = useState<string | null>(null);
  const [copiedCmd, setCopiedCmd] = useState(false);

  const sourceFiles = useMemo(() => buildNativeSourceFiles(policy), [policy]);
  const desktopFile = sourceFiles.find((f) => f.path.endsWith('.desktop'));
  const svgIconFile = sourceFiles.find((f) => f.path.endsWith('org.geckgo.Browser.svg'));

  const launchCommand =
    'tar -xzf geckgo-0.1.0-fedora44.tar.gz && cd geckgo-0.1.0 && sudo make deps && sudo make && sudo make install && gtk-launch org.geckgo.Browser';

  const handleInstallStandalone = async () => {
    const ok = await install();
    if (ok) {
      setStatusMessage('GeckGo desktop application installed.');
    }
  };

  const handleDownloadDesktopEntry = () => {
    if (!desktopFile) return;
    downloadTextFile('org.geckgo.Browser.desktop', desktopFile.content, 'application/x-desktop');
    setStatusMessage('Downloaded org.geckgo.Browser.desktop');
    setTimeout(() => setStatusMessage(null), 3000);
  };

  const handleDownloadSvgIcon = () => {
    if (!svgIconFile) return;
    downloadTextFile('org.geckgo.Browser.svg', svgIconFile.content, 'image/svg+xml');
    setStatusMessage('Downloaded org.geckgo.Browser.svg');
    setTimeout(() => setStatusMessage(null), 3000);
  };

  const handleDownloadFullBundle = async () => {
    setStatusMessage('Packaging Fedora 44–45 desktop bundle...');
    try {
      const filename = await downloadSourceTarGz(sourceFiles);
      setStatusMessage(`Downloaded ${filename}`);
      setTimeout(() => setStatusMessage(null), 3000);
    } catch {
      setStatusMessage('Export failed');
      setTimeout(() => setStatusMessage(null), 2500);
    }
  };

  const handleCopyCommand = async () => {
    try {
      await navigator.clipboard.writeText(launchCommand);
      setCopiedCmd(true);
      setTimeout(() => setCopiedCmd(false), 1800);
    } catch {
      setCopiedCmd(false);
    }
  };

  return (
    <div className="min-h-full bg-[#F5F7FA] dark:bg-[#0D1016] text-slate-900 dark:text-slate-100">
      <div className="max-w-5xl mx-auto px-8 py-10 space-y-10">
        {/* Header with Gecko Logo */}
        <section className="flex flex-wrap items-center justify-between gap-6 pb-8 border-b border-slate-200 dark:border-[#222938]">
          <div className="flex items-center gap-5 min-w-0">
            <GeckGoLogo size="xl" />
            <div className="space-y-1.5 min-w-0">
              <p className="text-xs font-mono text-slate-500 dark:text-slate-400">
                geckgo://desktop · org.geckgo.Browser · Wayland Desktop Application
              </p>
              <h1 className="text-2xl sm:text-3xl font-bold tracking-tight">
                GeckGo Desktop Launcher & Icon
              </h1>
              <p className="text-sm text-slate-600 dark:text-slate-400 max-w-xl">
                Launch GeckGo as a standalone desktop window now, or install the native Freedesktop{' '}
                <code className="text-xs">.desktop</code> launcher and scalable Gecko icon on Fedora Linux 44–45.
              </p>
            </div>
          </div>

          <div className="flex flex-col items-start sm:items-end gap-2 shrink-0">
            {isInstalled ? (
              <span className="inline-flex items-center gap-1.5 text-xs font-semibold text-emerald-700 dark:text-emerald-400">
                <ShieldCheck className="w-4 h-4" />
                <span>Running as Standalone Desktop App</span>
              </span>
            ) : isInstallable ? (
              <button
                type="button"
                onClick={handleInstallStandalone}
                className="px-4 py-2.5 rounded-lg bg-[#2F6FEB] hover:bg-[#255BD1] text-white text-xs font-semibold inline-flex items-center gap-2 transition-colors whitespace-nowrap cursor-pointer"
              >
                <Monitor className="w-4 h-4" />
                <span>Install Desktop App</span>
              </button>
            ) : (
              <button
                type="button"
                onClick={handleDownloadFullBundle}
                className="px-4 py-2.5 rounded-lg bg-[#2F6FEB] hover:bg-[#255BD1] text-white text-xs font-semibold inline-flex items-center gap-2 transition-colors whitespace-nowrap cursor-pointer"
              >
                <Download className="w-4 h-4" />
                <span>Download Fedora App Bundle</span>
              </button>
            )}
            {statusMessage && (
              <span className="text-xs text-emerald-700 dark:text-emerald-400 font-medium">{statusMessage}</span>
            )}
          </div>
        </section>

        {/* Two-Column: Standalone Desktop Web App + Native Fedora Wayland Launcher */}
        <section className="grid grid-cols-1 lg:grid-cols-2 gap-6 items-stretch">
          {/* Card 1: Standalone Desktop Window (PWA) */}
          <div className="p-6 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] flex flex-col justify-between space-y-6">
            <div className="space-y-3">
              <p className="text-xs font-mono text-slate-500 dark:text-slate-400">
                Standalone Window · manifest.webmanifest
              </p>
              <h2 className="text-lg font-semibold">Launch as a Standalone Desktop Window</h2>
              <p className="text-xs text-slate-600 dark:text-slate-400 leading-relaxed">
                GeckGo ships with a complete offline-capable Web App Manifest, 192px/512px Gecko PNG icons, maskable
                app icon, and standalone window display mode.
              </p>

              <div className="pt-2 space-y-2 text-xs text-slate-700 dark:text-slate-300">
                {isInstalled ? (
                  <p className="font-medium text-emerald-700 dark:text-emerald-400">
                    GeckGo is currently running in standalone desktop window mode.
                  </p>
                ) : isInstallable ? (
                  <p>Your browser is ready to install GeckGo directly to your desktop app launcher.</p>
                ) : isIOS ? (
                  <p>On iOS/iPadOS Safari, tap Share and choose Add to Home Screen.</p>
                ) : (
                  <p>
                    In Chromium, Brave, Edge, or GNOME Web (Epiphany), use the address-bar install icon or menu{' '}
                    <span className="font-medium text-slate-900 dark:text-slate-100">
                      Install GeckGo / Save as Web Application
                    </span>{' '}
                    to create a standalone desktop app window with the Gecko icon.
                  </p>
                )}
              </div>
            </div>

            <div className="pt-4 border-t border-slate-200 dark:border-[#222938] flex flex-wrap items-center gap-3">
              {isInstallable && !isInstalled && (
                <button
                  type="button"
                  onClick={handleInstallStandalone}
                  className="px-4 py-2 rounded-lg bg-[#2F6FEB] hover:bg-[#255BD1] text-white text-xs font-semibold inline-flex items-center gap-2 transition-colors cursor-pointer"
                >
                  <Monitor className="w-3.5 h-3.5" />
                  <span>Install Now</span>
                </button>
              )}
              <a
                href="/pwa-512x512.png"
                download="geckgo-icon-512.png"
                className="px-3.5 py-2 rounded-lg border border-slate-200 dark:border-[#2A3346] hover:bg-slate-100 dark:hover:bg-[#1C2332] text-xs font-medium text-slate-700 dark:text-slate-200 inline-flex items-center gap-1.5 transition-colors"
              >
                <Download className="w-3.5 h-3.5" />
                <span>512px PNG Icon</span>
              </a>
              <button
                type="button"
                onClick={handleDownloadSvgIcon}
                className="px-3.5 py-2 rounded-lg border border-slate-200 dark:border-[#2A3346] hover:bg-slate-100 dark:hover:bg-[#1C2332] text-xs font-medium text-slate-700 dark:text-slate-200 inline-flex items-center gap-1.5 transition-colors cursor-pointer"
              >
                <Download className="w-3.5 h-3.5" />
                <span>Scalable SVG Icon</span>
              </button>
            </div>
          </div>

          {/* Card 2: Native Fedora 44-45 Wayland Desktop Application */}
          <div className="p-6 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] flex flex-col justify-between space-y-6">
            <div className="space-y-3">
              <p className="text-xs font-mono text-slate-500 dark:text-slate-400">
                Fedora 44–45 · GNOME Shell & KDE Plasma · Wayland Native
              </p>
              <h2 className="text-lg font-semibold">Native Fedora .desktop Launcher</h2>
              <p className="text-xs text-slate-600 dark:text-slate-400 leading-relaxed">
                Registers <code className="text-xs">org.geckgo.Browser.desktop</code>, AppStream metainfo, and the
                scalable Gecko SVG icon into <code className="text-xs">/usr/share/applications</code> so GeckGo
                launches directly from your dock inside its isolated <code className="text-xs">geckgo-lan.slice</code>{' '}
                cgroup with <code className="text-xs">DISPLAY</code> unset.
              </p>

              {/* Simulated Fedora Dock Quick Actions Preview */}
              <div className="pt-2 space-y-2">
                <p className="text-[11px] font-medium text-slate-500 dark:text-slate-400">
                  Registered Desktop Dock Actions (Click to Test)
                </p>
                <div className="flex flex-wrap gap-2">
                  <button
                    type="button"
                    onClick={() => onNavigate('geckgo://home')}
                    className="px-3 py-1.5 rounded-md bg-[#F3F6FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F] hover:border-[#2F6FEB] text-xs font-medium transition-colors cursor-pointer"
                  >
                    Open New Local Tab
                  </button>
                  <button
                    type="button"
                    onClick={() => onNavigate('geckgo://network')}
                    className="px-3 py-1.5 rounded-md bg-[#F3F6FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F] hover:border-[#2F6FEB] text-xs font-medium transition-colors cursor-pointer"
                  >
                    Manage Safe IP Allowlist
                  </button>
                  <button
                    type="button"
                    onClick={() => onNavigate('geckgo://bookmarks')}
                    className="px-3 py-1.5 rounded-md bg-[#F3F6FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F] hover:border-[#2F6FEB] text-xs font-medium transition-colors cursor-pointer"
                  >
                    Open Custom Bookmarks
                  </button>
                </div>
              </div>
            </div>

            <div className="pt-4 border-t border-slate-200 dark:border-[#222938] flex flex-wrap items-center gap-3">
              <button
                type="button"
                onClick={handleDownloadDesktopEntry}
                className="px-3.5 py-2 rounded-lg bg-[#2F6FEB] hover:bg-[#255BD1] text-white text-xs font-semibold inline-flex items-center gap-1.5 transition-colors cursor-pointer"
              >
                <Download className="w-3.5 h-3.5" />
                <span>Download .desktop File</span>
              </button>
              <button
                type="button"
                onClick={() => onNavigate('geckgo://source')}
                className="px-3.5 py-2 rounded-lg border border-slate-200 dark:border-[#2A3346] hover:bg-slate-100 dark:hover:bg-[#1C2332] text-xs font-medium text-slate-700 dark:text-slate-200 transition-colors cursor-pointer"
              >
                Inspect Makefile &amp; Source
              </button>
            </div>
          </div>
        </section>

        {/* Fedora 44-45 Build & Launch Command */}
        <section className="p-6 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] space-y-4">
          <div className="flex flex-wrap items-center justify-between gap-3">
            <div className="flex items-center gap-2">
              <Terminal className="w-4 h-4 text-[#2F6FEB]" />
              <h2 className="text-sm font-semibold">Build, Install & Launch on Fedora 44–45</h2>
            </div>
            <button
              type="button"
              onClick={handleCopyCommand}
              className="px-3 py-1.5 rounded-lg border border-slate-200 dark:border-[#2A3346] hover:bg-slate-100 dark:hover:bg-[#1C2332] text-xs font-medium inline-flex items-center gap-1.5 transition-colors cursor-pointer"
            >
              {copiedCmd ? <Check className="w-3.5 h-3.5 text-emerald-600 dark:text-emerald-400" /> : <Copy className="w-3.5 h-3.5" />}
              <span>{copiedCmd ? 'Copied' : 'Copy Command'}</span>
            </button>
          </div>
          <pre className="p-4 rounded-lg bg-[#FAFBFC] dark:bg-[#0B0E14] border border-slate-200 dark:border-[#1E2534] text-xs font-mono text-slate-800 dark:text-slate-200 overflow-x-auto">
            <code>{launchCommand}</code>
          </pre>
          <p className="text-xs text-slate-600 dark:text-slate-400">
            Supported GNU Make targets:{' '}
            <code className="text-xs font-mono text-slate-800 dark:text-slate-200">sudo make deps</code> ·{' '}
            <code className="text-xs font-mono text-slate-800 dark:text-slate-200">sudo make</code> ·{' '}
            <code className="text-xs font-mono text-slate-800 dark:text-slate-200">sudo make install</code> ·{' '}
            <code className="text-xs font-mono text-slate-800 dark:text-slate-200">sudo make uninstall</code> ·{' '}
            <code className="text-xs font-mono text-slate-800 dark:text-slate-200">make clean</code> (supports{' '}
            <code className="text-xs font-mono text-slate-800 dark:text-slate-200">PREFIX=</code> and{' '}
            <code className="text-xs font-mono text-slate-800 dark:text-slate-200">DESTDIR=</code> staging).
          </p>
          {desktopFile && (
            <div className="space-y-2 pt-2">
              <p className="text-xs font-medium text-slate-600 dark:text-slate-400">
                packaging/fedora/org.geckgo.Browser.desktop
              </p>
              <pre className="p-4 rounded-lg bg-[#FAFBFC] dark:bg-[#0B0E14] border border-slate-200 dark:border-[#1E2534] text-xs font-mono text-slate-700 dark:text-slate-300 overflow-x-auto leading-relaxed">
                <code>{desktopFile.content}</code>
              </pre>
            </div>
          )}
        </section>
      </div>
    </div>
  );
};
