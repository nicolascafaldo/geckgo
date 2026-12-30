import React, { useState } from 'react';
import { ExternalLink, RefreshCw, ShieldAlert, ShieldCheck } from 'lucide-react';
import { PolicyVerdict } from '../../types/browser';

interface LocalServiceViewProps {
  verdict: PolicyVerdict;
  onNavigate: (url: string) => void;
}

export const LocalServiceView: React.FC<LocalServiceViewProps> = ({ verdict, onNavigate }) => {
  const hostPort = verdict.port ? `${verdict.hostname}:${verdict.port}` : verdict.hostname;

  if (hostPort === '192.168.1.1') {
    return <RouterAdminPage onNavigate={onNavigate} />;
  }
  if (hostPort === 'nas.local:8080') {
    return <NasVaultPage onNavigate={onNavigate} />;
  }
  if (hostPort === '10.0.4.20:3000') {
    return <LabForgePage onNavigate={onNavigate} />;
  }
  if (hostPort === 'printer.local:631') {
    return <CupsPrinterPage onNavigate={onNavigate} />;
  }
  if (hostPort === '127.0.0.1:5173') {
    return <LocalDevSandboxPage onNavigate={onNavigate} />;
  }

  return <LiveLocalFramePage verdict={verdict} onNavigate={onNavigate} />;
};

const RouterAdminPage: React.FC<{ onNavigate: (url: string) => void }> = ({ onNavigate }) => {
  const [wanForwarding, setWanForwarding] = useState(false);

  const leases = [
    { host: 'fedora-ws-45.local', ip: '192.168.1.14', mac: '7c:8a:e1:4b:90:12', iface: 'eth0 · 2.5GbE', lease: '23h 14m' },
    { host: 'nas.local', ip: '192.168.1.22', mac: 'b4:2e:99:1a:3f:08', iface: 'eth1 · 10GbE', lease: 'Static' },
    { host: 'printer.local', ip: '192.168.1.40', mac: '00:1b:a9:c2:81:6e', iface: 'vlan10', lease: 'Static' },
    { host: 'lab-build-01.lan', ip: '192.168.1.58', mac: '52:54:00:8d:21:ab', iface: 'eth0 · 2.5GbE', lease: '11h 42m' },
  ];

  return (
    <div className="min-h-full bg-[#F5F7FA] dark:bg-[#0D1016] text-slate-900 dark:text-slate-100">
      <div className="max-w-5xl mx-auto px-8 py-10 space-y-8">
        <div className="flex flex-wrap items-baseline justify-between gap-4 border-b border-slate-200 dark:border-[#222938] pb-5">
          <div>
            <p className="text-xs font-mono text-slate-500 dark:text-slate-400">http://192.168.1.1 · OpenWrt LAN Gateway</p>
            <h1 className="text-2xl font-bold tracking-tight mt-1">Gateway Router Administration</h1>
          </div>
          <button
            type="button"
            onClick={() => onNavigate('https://downloads.openwrt.org')}
            className="text-xs font-medium text-red-600 dark:text-red-400 hover:underline inline-flex items-center gap-1.5 cursor-pointer"
          >
            <ShieldAlert className="w-3.5 h-3.5" />
            <span>Test external firmware URL (Blocked by GeckGo)</span>
          </button>
        </div>

        <div className="grid grid-cols-1 md:grid-cols-3 gap-5">
          <div className="p-5 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] space-y-1">
            <p className="text-xs text-slate-500 dark:text-slate-400">Primary LAN Subnet</p>
            <p className="text-lg font-mono font-semibold tabular-nums">192.168.1.0/24</p>
          </div>
          <div className="p-5 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] space-y-1">
            <p className="text-xs text-slate-500 dark:text-slate-400">IPv6 ULA Prefix</p>
            <p className="text-lg font-mono font-semibold tabular-nums">fd44:7310:1::/48</p>
          </div>
          <div className="p-5 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] flex items-center justify-between gap-3">
            <div>
              <p className="text-xs text-slate-500 dark:text-slate-400">VLAN10 WAN Egress</p>
              <p className="text-sm font-semibold mt-0.5">{wanForwarding ? 'Permitted' : 'Air-Gapped'}</p>
            </div>
            <button
              type="button"
              onClick={() => setWanForwarding((v) => !v)}
              className="px-3 py-1.5 rounded-lg border border-slate-200 dark:border-[#2A3346] text-xs font-medium hover:bg-slate-100 dark:hover:bg-[#1C2332] cursor-pointer"
            >
              Toggle
            </button>
          </div>
        </div>

        <section className="space-y-3">
          <h2 className="text-base font-semibold">Active DHCPv4 Leases</h2>
          <div className="rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] overflow-x-auto">
            <table className="w-full text-left border-collapse text-xs">
              <thead>
                <tr className="border-b border-slate-200 dark:border-[#222938] text-slate-500 dark:text-slate-400">
                  <th className="py-3 px-4 font-medium">Hostname</th>
                  <th className="py-3 px-4 font-medium">IPv4 Address</th>
                  <th className="py-3 px-4 font-medium">MAC</th>
                  <th className="py-3 px-4 font-medium">Link</th>
                  <th className="py-3 px-4 font-medium text-right">Lease</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-200/70 dark:divide-[#1E2534]">
                {leases.map((row) => (
                  <tr key={row.ip}>
                    <td className="py-3 px-4 font-mono font-medium">{row.host}</td>
                    <td className="py-3 px-4 font-mono tabular-nums">{row.ip}</td>
                    <td className="py-3 px-4 font-mono text-slate-500 dark:text-slate-400">{row.mac}</td>
                    <td className="py-3 px-4 text-slate-600 dark:text-slate-300">{row.iface}</td>
                    <td className="py-3 px-4 text-right font-mono tabular-nums text-slate-500 dark:text-slate-400">
                      {row.lease}
                    </td>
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

const NasVaultPage: React.FC<{ onNavigate: (url: string) => void }> = ({ onNavigate }) => {
  const shares = [
    { name: '/srv/btrfs/fedora-isos', protocol: 'NFSv4.2 · SMB3', used: '142.4 GB', snapshots: 18, health: 'Healthy' },
    { name: '/srv/btrfs/gecko-sdk-builds', protocol: 'NFSv4.2', used: '89.1 GB', snapshots: 34, health: 'Healthy' },
    { name: '/srv/btrfs/media-archive', protocol: 'SMB3 · DLNA', used: '4.82 TB', snapshots: 12, health: 'Healthy' },
    { name: '/srv/btrfs/workstation-backups', protocol: 'Borg / SSH', used: '910.6 GB', snapshots: 60, health: 'Healthy' },
  ];

  return (
    <div className="min-h-full bg-[#F5F7FA] dark:bg-[#0D1016] text-slate-900 dark:text-slate-100">
      <div className="max-w-5xl mx-auto px-8 py-10 space-y-8">
        <div className="flex flex-wrap items-baseline justify-between gap-4 border-b border-slate-200 dark:border-[#222938] pb-5">
          <div>
            <p className="text-xs font-mono text-slate-500 dark:text-slate-400">http://nas.local:8080 · Avahi mDNS Resolved</p>
            <h1 className="text-2xl font-bold tracking-tight mt-1">Btrfs Vault Storage Appliance</h1>
          </div>
          <button
            type="button"
            onClick={() => onNavigate('http://10.0.4.20:3000')}
            className="text-xs font-medium text-[#2F6FEB] dark:text-[#60A5FA] hover:underline cursor-pointer"
          >
            Open Fedora Lab Forge (10.0.4.20:3000)
          </button>
        </div>

        <div className="rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] overflow-x-auto">
          <table className="w-full text-left border-collapse text-xs">
            <thead>
              <tr className="border-b border-slate-200 dark:border-[#222938] text-slate-500 dark:text-slate-400">
                <th className="py-3 px-4 font-medium">Subvolume Mount</th>
                <th className="py-3 px-4 font-medium">Export Protocol</th>
                <th className="py-3 px-4 font-medium text-right">Used</th>
                <th className="py-3 px-4 font-medium text-right">Snapshots</th>
                <th className="py-3 px-4 font-medium text-right">Scrub State</th>
              </tr>
            </thead>
            <tbody className="divide-y divide-slate-200/70 dark:divide-[#1E2534]">
              {shares.map((s) => (
                <tr key={s.name}>
                  <td className="py-3 px-4 font-mono font-medium">{s.name}</td>
                  <td className="py-3 px-4 text-slate-600 dark:text-slate-300">{s.protocol}</td>
                  <td className="py-3 px-4 text-right font-mono tabular-nums">{s.used}</td>
                  <td className="py-3 px-4 text-right font-mono tabular-nums">{s.snapshots}</td>
                  <td className="py-3 px-4 text-right font-medium text-emerald-700 dark:text-emerald-400">{s.health}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      </div>
    </div>
  );
};

const LabForgePage: React.FC<{ onNavigate: (url: string) => void }> = ({ onNavigate }) => {
  const commits = [
    { hash: 'a94f10c', msg: 'wayland: bind wp_linux_drm_syncobj_v1 for explicit GPU sync on kernel 7.3.1', author: 'geckgo-dev', time: '24m ago' },
    { hash: '7e21b8d', msg: 'necko: enforce post-DNS RFC 1918 / RFC 4193 IP verification in LanGuardObserver', author: 'geckgo-dev', time: '3h ago' },
    { hash: '4c809e1', msg: 'sandbox: require Landlock ABI v6+ TCP connect port scoping', author: 'geckgo-dev', time: '1d ago' },
    { hash: '1f53a02', msg: 'rpm: add Fedora 44 & 45 specfile with nftables cgroup egress unit', author: 'geckgo-dev', time: '2d ago' },
  ];

  return (
    <div className="min-h-full bg-[#F5F7FA] dark:bg-[#0D1016] text-slate-900 dark:text-slate-100">
      <div className="max-w-5xl mx-auto px-8 py-10 space-y-8">
        <div className="flex flex-wrap items-baseline justify-between gap-4 border-b border-slate-200 dark:border-[#222938] pb-5">
          <div>
            <p className="text-xs font-mono text-slate-500 dark:text-slate-400">http://10.0.4.20:3000 · Self-Hosted Git Forge</p>
            <h1 className="text-2xl font-bold tracking-tight mt-1">geckgo / geckgo-core</h1>
          </div>
          <button
            type="button"
            onClick={() => onNavigate('geckgo://source')}
            className="px-3.5 py-2 rounded-lg bg-[#2F6FEB] hover:bg-[#255BD1] text-white text-xs font-semibold cursor-pointer"
          >
            Browse Full Source Tree
          </button>
        </div>

        <div className="rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] divide-y divide-slate-200/70 dark:divide-[#1E2534]">
          {commits.map((c) => (
            <div key={c.hash} className="flex flex-wrap items-center justify-between gap-3 px-5 py-3.5 text-xs">
              <div className="space-y-0.5 min-w-0">
                <p className="font-medium text-slate-900 dark:text-slate-100">{c.msg}</p>
                <p className="text-slate-500 dark:text-slate-400">{c.author} · {c.time}</p>
              </div>
              <span className="font-mono text-[#2F6FEB] dark:text-[#60A5FA]">{c.hash}</span>
            </div>
          ))}
        </div>
      </div>
    </div>
  );
};

const CupsPrinterPage: React.FC<{ onNavigate: (url: string) => void }> = ({ onNavigate }) => {
  const [jobs, setJobs] = useState([
    { id: 402, title: 'geckgo-wayland-protocol-spec.pdf', pages: 14, state: 'Completed' },
    { id: 403, title: 'fedora45-kernel-7.3.1-notes.txt', pages: 3, state: 'Idle' },
  ]);

  return (
    <div className="min-h-full bg-[#F5F7FA] dark:bg-[#0D1016] text-slate-900 dark:text-slate-100">
      <div className="max-w-4xl mx-auto px-8 py-10 space-y-6">
        <div className="flex flex-wrap items-baseline justify-between gap-4 border-b border-slate-200 dark:border-[#222938] pb-5">
          <div>
            <p className="text-xs font-mono text-slate-500 dark:text-slate-400">http://printer.local:631 · CUPS 2.4 IPP Everywhere</p>
            <h1 className="text-2xl font-bold tracking-tight mt-1">Local Print Spooler</h1>
          </div>
          <div className="flex items-center gap-3">
            <button
              type="button"
              onClick={() =>
                setJobs((prev) => [
                  { id: prev[0] ? prev[0].id + 1 : 404, title: 'GeckGo Test Page (LAN Only)', pages: 1, state: 'Queued' },
                  ...prev,
                ])
              }
              className="px-3.5 py-2 rounded-lg bg-[#2F6FEB] hover:bg-[#255BD1] text-white text-xs font-semibold cursor-pointer"
            >
              Queue Test Page
            </button>
            <button
              type="button"
              onClick={() => onNavigate('geckgo://home')}
              className="text-xs text-slate-500 dark:text-slate-400 hover:underline cursor-pointer"
            >
              Back to Start
            </button>
          </div>
        </div>

        <div className="rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] overflow-x-auto">
          <table className="w-full text-left border-collapse text-xs">
            <thead>
              <tr className="border-b border-slate-200 dark:border-[#222938] text-slate-500 dark:text-slate-400">
                <th className="py-3 px-4 font-medium">Job ID</th>
                <th className="py-3 px-4 font-medium">Document</th>
                <th className="py-3 px-4 font-medium text-right">Pages</th>
                <th className="py-3 px-4 font-medium text-right">State</th>
              </tr>
            </thead>
            <tbody className="divide-y divide-slate-200/70 dark:divide-[#1E2534]">
              {jobs.map((job) => (
                <tr key={job.id}>
                  <td className="py-3 px-4 font-mono tabular-nums">#{job.id}</td>
                  <td className="py-3 px-4 font-medium">{job.title}</td>
                  <td className="py-3 px-4 text-right font-mono tabular-nums">{job.pages}</td>
                  <td className="py-3 px-4 text-right text-slate-600 dark:text-slate-300">{job.state}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      </div>
    </div>
  );
};

const LocalDevSandboxPage: React.FC<{ onNavigate: (url: string) => void }> = ({ onNavigate }) => {
  const [markup, setMarkup] = useState(
    `<main style="font-family: system-ui, sans-serif; padding: 24px; color: #e6ecf5; background: #0d1016;">\n  <h2 style="margin: 0 0 8px;">Local Loopback App (127.0.0.1:5173)</h2>\n  <p style="margin: 0 0 16px; color: #94a3b8;">Rendered inside GeckGo isolated loopback viewport.</p>\n  <button onclick="document.getElementById('out').textContent='Clicked at ' + new Date().toLocaleTimeString()" style="padding: 8px 14px; background: #2f6feb; color: #fff; border: none; border-radius: 6px; cursor: pointer;">Run Local Script</button>\n  <p id="out" style="margin-top: 12px; font-family: monospace; color: #34d399;"></p>\n</main>`,
  );

  return (
    <div className="min-h-full bg-[#F5F7FA] dark:bg-[#0D1016] text-slate-900 dark:text-slate-100">
      <div className="max-w-5xl mx-auto px-8 py-10 space-y-6">
        <div className="flex flex-wrap items-baseline justify-between gap-4">
          <div>
            <p className="text-xs font-mono text-slate-500 dark:text-slate-400">http://127.0.0.1:5173 · Loopback Dev Viewport</p>
            <h1 className="text-2xl font-bold tracking-tight mt-1">Localhost Development Sandbox</h1>
          </div>
          <button
            type="button"
            onClick={() => onNavigate('https://cdn.jsdelivr.net/npm/react')}
            className="text-xs font-medium text-red-600 dark:text-red-400 hover:underline cursor-pointer"
          >
            Test External CDN Fetch (Blocked)
          </button>
        </div>

        <div className="grid grid-cols-1 lg:grid-cols-2 gap-5">
          <div className="rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] flex flex-col overflow-hidden">
            <div className="px-4 py-2.5 border-b border-slate-200 dark:border-[#222938] text-xs font-medium text-slate-600 dark:text-slate-300">
              Local HTML Document
            </div>
            <textarea
              value={markup}
              onChange={(e) => setMarkup(e.target.value)}
              rows={12}
              className="flex-1 p-4 bg-[#FAFBFC] dark:bg-[#0B0E14] font-mono text-xs text-slate-800 dark:text-slate-200 focus:outline-none resize-none"
              spellCheck={false}
            />
          </div>

          <div className="rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] flex flex-col overflow-hidden">
            <div className="px-4 py-2.5 border-b border-slate-200 dark:border-[#222938] text-xs font-medium text-slate-600 dark:text-slate-300">
              Sandboxed Viewport Output
            </div>
            <iframe
              title="Localhost Dev Preview"
              sandbox="allow-scripts"
              srcDoc={markup}
              className="w-full h-72 bg-[#0D1016] border-0"
            />
          </div>
        </div>
      </div>
    </div>
  );
};

const LiveLocalFramePage: React.FC<{ verdict: PolicyVerdict; onNavigate: (url: string) => void }> = ({
  verdict,
  onNavigate,
}) => {
  const [frameKey, setFrameKey] = useState(0);

  return (
    <div className="h-full flex flex-col bg-[#F5F7FA] dark:bg-[#0D1016] text-slate-900 dark:text-slate-100">
      <div className="flex flex-wrap items-center justify-between gap-3 px-5 py-3 bg-white dark:bg-[#141923] border-b border-slate-200 dark:border-[#222938] text-xs">
        <div className="flex items-center gap-2 min-w-0">
          <ShieldCheck className="w-4 h-4 text-emerald-600 dark:text-emerald-400 shrink-0" />
          <span className="font-medium text-slate-900 dark:text-slate-100 whitespace-nowrap">
            {verdict.matchedRule}
          </span>
          <span aria-hidden="true" className="text-slate-400">
            ·
          </span>
          <span className="font-mono text-slate-600 dark:text-slate-400 truncate">{verdict.normalizedUrl}</span>
        </div>
        <div className="flex items-center gap-3 shrink-0">
          <button
            type="button"
            onClick={() => setFrameKey((k) => k + 1)}
            className="inline-flex items-center gap-1.5 text-slate-600 dark:text-slate-300 hover:text-slate-900 dark:hover:text-white cursor-pointer"
          >
            <RefreshCw className="w-3.5 h-3.5" />
            <span>Retry Frame</span>
          </button>
          <button
            type="button"
            onClick={() => onNavigate('geckgo://source')}
            className="inline-flex items-center gap-1.5 text-[#2F6FEB] dark:text-[#60A5FA] hover:underline cursor-pointer"
          >
            <ExternalLink className="w-3.5 h-3.5" />
            <span>Native Fedora Build</span>
          </button>
        </div>
      </div>

      <div className="px-5 py-2.5 bg-[#EFF4FB] dark:bg-[#121926] border-b border-slate-200 dark:border-[#1E2738] text-xs text-slate-700 dark:text-slate-300">
        GeckGo verified <code className="font-mono">{verdict.hostname}</code> as a permitted local-network host. In
        this web preview, cross-origin HTTP targets may be restricted by browser mixed-content or{' '}
        <code className="font-mono">X-Frame-Options</code>; the native Fedora 44–45 Gecko binary renders all local HTTP/HTTPS
        hosts directly via <code className="font-mono">nsIWebBrowser</code>.
      </div>

      <iframe
        key={frameKey}
        src={verdict.normalizedUrl}
        title={`Local endpoint ${verdict.normalizedUrl}`}
        className="flex-1 w-full bg-white dark:bg-[#0D1016] border-0"
      />
    </div>
  );
};
