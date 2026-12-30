import React, { useState } from 'react';
import { ArrowRight } from 'lucide-react';

interface GeckoArchitecturePageProps {
  onNavigate: (url: string) => void;
}

type ArchitectureLayerId = 'chrome' | 'wayland' | 'languard' | 'gecko' | 'kernel';

interface StackLayer {
  id: ArchitectureLayerId;
  order: string;
  name: string;
  ownership: '100% Custom GeckGo' | 'Mozilla Gecko Engine Only' | 'Fedora 44–45 / Kernel 7.3.1+';
  summary: string;
  components: string[];
  files: string[];
  rationale: string;
}

const STACK_LAYERS: StackLayer[] = [
  {
    id: 'chrome',
    order: '01',
    name: 'GeckGo Custom Chrome & Tab Shell',
    ownership: '100% Custom GeckGo',
    summary: 'Replaces Firefox browser/ XUL, omni.ja, Places, and Mozilla UI completely with a lean GPU-composited native chrome.',
    components: [
      'Custom Wayland CSD titlebar & tab strip (horizontal or vertical rail)',
      'LAN-aware omnibar with live RFC 1918 / mDNS scope badge',
      'Built-in geckgo:// internal views replacing about:* pages',
      'Zero Firefox Sync, Pocket, Normandy, or Add-on telemetry hooks',
    ],
    files: ['src/chrome/GeckGoChrome.cpp', 'src/main.cpp'],
    rationale: 'Keeps the browser chrome 100% custom and lightweight while isolating every tab inside its own Gecko BrowsingContext.',
  },
  {
    id: 'wayland',
    order: '02',
    name: 'Native Wayland Display & GPU Presentation',
    ownership: '100% Custom GeckGo',
    summary: 'Pure Wayland client talking directly to Mutter (GNOME) or KWin (KDE) on Fedora 44–45 with zero X11/XWayland linkage.',
    components: [
      'xdg-shell toplevel surface with app_id org.geckgo.Browser',
      'wp_fractional_scale_v1 for crisp 125% / 150% HiDPI rendering',
      'zwp_linux_dmabuf_v1 zero-copy WebRender buffer sharing',
      'wp_linux_drm_syncobj_v1 explicit GPU synchronization',
    ],
    files: ['src/wayland/WaylandShell.hpp', 'src/wayland/WaylandShell.cpp'],
    rationale: 'Unsets DISPLAY at launch and enforces native Wayland EGL/DMABUF frame pacing with tear-free explicit syncobj fences.',
  },
  {
    id: 'languard',
    order: '03',
    name: 'LAN Guard & Avahi mDNS Resolver',
    ownership: '100% Custom GeckGo',
    summary: 'Intercepts every Necko channel, WebSocket, and subresource fetch before DNS or TCP SYN can leave the host.',
    components: [
      'Custom Necko nsIObserver + nsIProtocolProxyFilter',
      'Strict RFC 1918, RFC 4193, Link-Local, Loopback CIDR verifier',
      'Avahi D-Bus *.local multicast DNS resolver (224.0.0.251:5353)',
      'Disabled DoH (TRR mode 5) and mDNS-only WebRTC ICE policy',
    ],
    files: ['src/net/LanGuardObserver.cpp', 'src/prefs/geckgo_hardened.js'],
    rationale: 'Eliminates accidental WAN leakage from embedded scripts, fonts, CDNs, or telemetry pings inside local web dashboards.',
  },
  {
    id: 'gecko',
    order: '04',
    name: 'Mozilla Gecko Core & Platform Building Blocks',
    ownership: 'Mozilla Gecko Engine Only',
    summary: 'Strictly limited to Mozilla Gecko core libraries and minimal XPCOM/XRE embedding primitives.',
    components: [
      'libxul (HTML/DOM/Layout, Stylo CSS, SpiderMonkey JS JIT)',
      'WebRender GPU compositor & Skia 2D fallback',
      'Necko HTTP/1.1/2/3 & WebSocket transport engine',
      'NSS (local TLS/CA validation), NSPR, XPCOM, mozglue',
    ],
    files: ['meson.build', 'src/main.cpp'],
    rationale: 'Leverages Gecko’s web standards compliance and memory-safe Rust subsystems (Stylo, WebRender) without inheriting Firefox’s application shell.',
  },
  {
    id: 'kernel',
    order: '05',
    name: 'Fedora 44–45 & Linux Kernel 7.3.1+ Confinement',
    ownership: 'Fedora 44–45 / Kernel 7.3.1+',
    summary: 'Defense-in-depth OS isolation ensuring even a compromised renderer process cannot touch WAN sockets or host files.',
    components: [
      'Linux Kernel 7.3.1+ Landlock LSM (ABI v6+ filesystem & TCP net rules)',
      'seccomp-bpf syscall filter denying ptrace, kexec, raw bpf',
      'nftables cgroup v2 egress policy dropping non-LAN packets',
      'io_uring async completion multiplexing & DRM syncobj support',
    ],
    files: ['src/sandbox/Kernel73Sandbox.cpp', 'packaging/fedora/nftables-geckgo.conf', 'packaging/fedora/geckgo.spec'],
    rationale: 'Pairs application-layer Necko interception with kernel-level nftables and Landlock enforcement.',
  },
];

const STRIPPED_FIREFOX_ITEMS = [
  { item: 'browser/ XUL & Omni.ja Chrome', status: 'Removed · Replaced by GeckGoChrome' },
  { item: 'Unified Telemetry, Glean & FOG', status: 'Stripped at compile time (mozconfig.geckgo) + lockPref' },
  { item: 'Breakpad CrashReporter & HealthReport', status: 'Disabled via --disable-crashreporter & MOZ_CRASHREPORTER_DISABLE=1' },
  { item: 'Normandy, Nimbus & Remote Settings', status: 'Stripped · server URLs locked to empty / data:,' },
  { item: 'navigator.sendBeacon, <a ping> & PPA', status: 'Blocked in Necko LanGuardObserver + lockPref' },
  { item: 'OCSP WAN Checks & Captive Portal Probes', status: 'Locked off · zero background WAN connections' },
  { item: 'DNS-over-HTTPS & SafeBrowsing Cloud', status: 'Removed · TRR locked to mode 5' },
  { item: 'Firefox Accounts, Sync, Push & Pocket', status: 'Removed · 100% offline local profile' },
  { item: 'External Web Fonts & Third-Party CDNs', status: 'Removed · Local Fedora Adwaita/Cantarell system fonts only' },
  { item: 'X11 / XWayland Widget Backend', status: 'Removed · Pure Wayland client build' },
];

export const GeckoArchitecturePage: React.FC<GeckoArchitecturePageProps> = ({ onNavigate }) => {
  const [selectedId, setSelectedId] = useState<ArchitectureLayerId>('wayland');
  const activeLayer = STACK_LAYERS.find((l) => l.id === selectedId) ?? STACK_LAYERS[0];

  return (
    <div className="min-h-full bg-[#F5F7FA] dark:bg-[#0D1016] text-slate-900 dark:text-slate-100">
      <div className="max-w-5xl mx-auto px-8 py-10 space-y-10">
        <div className="flex flex-wrap items-end justify-between gap-4">
          <div className="space-y-2 max-w-2xl">
            <p className="text-xs font-mono text-slate-500 dark:text-slate-400">geckgo://gecko</p>
            <h1 className="text-2xl font-bold tracking-tight">Gecko Core & Fedora Wayland Architecture</h1>
            <p className="text-sm text-slate-600 dark:text-slate-400">
              GeckGo links strictly against Mozilla&apos;s Gecko engine (<code className="text-xs">libxul</code>) and
              minimal platform primitives. Every layer above and around the engine is written from scratch for Fedora
              44–45 on Linux Kernel 7.3.1+.
            </p>
          </div>
          <button
            type="button"
            onClick={() => onNavigate('geckgo://source')}
            className="px-4 py-2 rounded-lg bg-[#2F6FEB] hover:bg-[#255BD1] text-white text-xs font-semibold inline-flex items-center gap-2 transition-colors whitespace-nowrap shrink-0 cursor-pointer"
          >
            <span>Inspect Native Source</span>
            <ArrowRight className="w-3.5 h-3.5" />
          </button>
        </div>

        {/* Interactive 2-Column Stack Explorer */}
        <section className="grid grid-cols-1 lg:grid-cols-12 gap-6 items-start">
          {/* Layer Selector Column */}
          <div className="lg:col-span-5 space-y-2">
            {STACK_LAYERS.map((layer) => {
              const isSelected = layer.id === selectedId;
              return (
                <button
                  key={layer.id}
                  type="button"
                  onClick={() => setSelectedId(layer.id)}
                  className={`w-full text-left p-4 rounded-xl border transition-colors cursor-pointer ${
                    isSelected
                      ? 'bg-white dark:bg-[#182030] border-[#2F6FEB] dark:border-[#3B82F6]'
                      : 'bg-white dark:bg-[#141923] border-slate-200 dark:border-[#222938] hover:border-slate-300 dark:hover:border-[#313B4E]'
                  }`}
                >
                  <div className="flex items-center justify-between gap-2 text-xs mb-1">
                    <span className="font-mono text-slate-500 dark:text-slate-400 tabular-nums">
                      Layer {layer.order}
                    </span>
                    <span
                      className={`font-medium ${
                        layer.ownership === '100% Custom GeckGo'
                          ? 'text-[#2F6FEB] dark:text-[#60A5FA]'
                          : layer.ownership === 'Mozilla Gecko Engine Only'
                            ? 'text-amber-700 dark:text-amber-400'
                            : 'text-emerald-700 dark:text-emerald-400'
                      }`}
                    >
                      {layer.ownership}
                    </span>
                  </div>
                  <p className="text-sm font-semibold text-slate-900 dark:text-slate-100">{layer.name}</p>
                </button>
              );
            })}
          </div>

          {/* Layer Detail Pane */}
          <div className="lg:col-span-7 p-6 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] space-y-6">
            <div className="space-y-2">
              <p className="text-xs font-medium text-slate-500 dark:text-slate-400">
                Layer {activeLayer.order} · {activeLayer.ownership}
              </p>
              <h2 className="text-xl font-bold text-slate-900 dark:text-slate-50">{activeLayer.name}</h2>
              <p className="text-sm text-slate-600 dark:text-slate-400 leading-relaxed">{activeLayer.summary}</p>
            </div>

            <div className="space-y-2.5 pt-4 border-t border-slate-200 dark:border-[#222938]">
              <h3 className="text-xs font-semibold text-slate-900 dark:text-slate-200">
                Subsystems & Protocols
              </h3>
              <ul className="space-y-2 text-xs text-slate-700 dark:text-slate-300">
                {activeLayer.components.map((item) => (
                  <li key={item} className="flex items-start gap-2.5">
                    <span className="text-slate-400 dark:text-slate-500 font-mono select-none">–</span>
                    <span>{item}</span>
                  </li>
                ))}
              </ul>
            </div>

            <div className="space-y-2 pt-4 border-t border-slate-200 dark:border-[#222938]">
              <h3 className="text-xs font-semibold text-slate-900 dark:text-slate-200">Engineering Rationale</h3>
              <p className="text-xs text-slate-600 dark:text-slate-400 leading-relaxed">{activeLayer.rationale}</p>
            </div>

            <div className="pt-4 border-t border-slate-200 dark:border-[#222938] flex flex-wrap items-center justify-between gap-3">
              <div className="flex flex-wrap items-center gap-2 text-xs text-slate-500 dark:text-slate-400">
                <span>Source files:</span>
                {activeLayer.files.map((file, idx) => (
                  <React.Fragment key={file}>
                    <button
                      type="button"
                      onClick={() => onNavigate('geckgo://source')}
                      className="font-mono text-[#2F6FEB] dark:text-[#60A5FA] hover:underline cursor-pointer"
                    >
                      {file}
                    </button>
                    {idx < activeLayer.files.length - 1 && <span aria-hidden="true">·</span>}
                  </React.Fragment>
                ))}
              </div>
            </div>
          </div>
        </section>

        {/* Stripped Firefox Components Matrix */}
        <section className="space-y-3">
          <h2 className="text-base font-semibold">Excluded Firefox Application Components</h2>
          <div className="rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] overflow-x-auto">
            <table className="w-full text-left border-collapse text-xs">
              <thead>
                <tr className="border-b border-slate-200 dark:border-[#222938] text-slate-500 dark:text-slate-400">
                  <th className="py-3 px-4 font-medium">Firefox Component</th>
                  <th className="py-3 px-4 font-medium text-right">GeckGo Disposition</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-200/70 dark:divide-[#1E2534]">
                {STRIPPED_FIREFOX_ITEMS.map((row) => (
                  <tr key={row.item}>
                    <td className="py-3 px-4 font-medium text-slate-900 dark:text-slate-100">{row.item}</td>
                    <td className="py-3 px-4 text-right text-slate-600 dark:text-slate-400">{row.status}</td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        </section>
      </div>
    </div>
  );
};
