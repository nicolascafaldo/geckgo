import React, { useState } from 'react';
import { ArrowRight, Bookmark, Code2, Cpu, HardDrive, Monitor, Printer, Router, ShieldCheck, Terminal } from 'lucide-react';
import { BookmarkItem, LanPolicyConfig } from '../../types/browser';
import { GeckGoLogo } from '../GeckGoLogo';

interface HomePageProps {
  policy: LanPolicyConfig;
  bookmarks: BookmarkItem[];
  onNavigate: (url: string) => void;
}

const DISCOVERED_SERVICES = [
  {
    name: 'Gateway Router Admin',
    url: 'http://192.168.1.1',
    subnet: '192.168.1.1 · Port 80',
    detail: 'DHCP leases, VLAN routing table, and firewall egress lock.',
    icon: Router,
  },
  {
    name: 'Btrfs Vault NAS',
    url: 'http://nas.local:8080',
    subnet: 'nas.local · Port 8080',
    detail: 'Local SMB/NFS shares, RAID10 pool health, and snapshot timeline.',
    icon: HardDrive,
  },
  {
    name: 'Fedora Lab Git Forge',
    url: 'http://10.0.4.20:3000',
    subnet: '10.0.4.20 · Port 3000',
    detail: 'Self-hosted repository for geckgo-core, Meson builds, and RPM specs.',
    icon: Code2,
  },
  {
    name: 'CUPS Local Print Server',
    url: 'http://printer.local:631',
    subnet: 'printer.local · Port 631',
    detail: 'Driverless local print queue and Fedora Workstation spooler.',
    icon: Printer,
  },
  {
    name: 'Local Dev Sandbox',
    url: 'http://127.0.0.1:5173',
    subnet: '127.0.0.1 · Port 5173',
    detail: 'Interactive HTML/JS tester and live localhost endpoint frame viewer.',
    icon: Terminal,
  },
];

export const HomePage: React.FC<HomePageProps> = ({
  policy,
  bookmarks,
  onNavigate,
}) => {
  const [quickAddress, setQuickAddress] = useState('');

  const handleSubmit = (e: React.FormEvent) => {
    e.preventDefault();
    if (quickAddress.trim()) {
      onNavigate(quickAddress);
    }
  };

  const activeSafeIps = policy.safeTargets.filter((t) => t.enabled).length;

  return (
    <div className="min-h-full bg-[#F5F7FA] dark:bg-[#0D1016] text-slate-900 dark:text-slate-100">
      <div className="max-w-5xl mx-auto px-8 py-12 space-y-12">
        {/* Hero / Quick Connect Anchor */}
        <section className="space-y-6">
          <div className="flex items-start gap-4 max-w-2xl">
            <GeckGoLogo size="lg" className="mt-0.5" />
            <div className="space-y-2.5 min-w-0">
              <p className="text-xs font-medium text-slate-500 dark:text-slate-400">
                Fedora Linux 44–45 · Kernel 7.3.1+ · Wayland Native · Hardened Safe-IP Default-Deny
              </p>
              <h1 className="text-3xl sm:text-4xl font-bold tracking-tight text-slate-900 dark:text-slate-50">
                GeckGo Local-Network Browser
              </h1>
              <p className="text-base text-slate-600 dark:text-slate-400 leading-relaxed">
                Built directly on Mozilla&apos;s Gecko engine (<code className="text-xs font-mono">libxul</code>) with
                a 100% custom Wayland shell, custom bookmarks, and strict default-deny Safe IP enforcement. Only local
                hosts and ports you explicitly approve can connect.
              </p>
            </div>
          </div>

          <form onSubmit={handleSubmit} className="flex flex-col sm:flex-row gap-3 max-w-2xl">
            <input
              type="text"
              value={quickAddress}
              onChange={(e) => setQuickAddress(e.target.value)}
              placeholder="Connect to an approved Safe IP (192.168.1.1) or test an unapproved IP (192.168.1.99)"
              className="flex-1 h-11 px-4 rounded-lg bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#262E3F] text-sm font-mono text-slate-900 dark:text-slate-100 placeholder:text-slate-400 dark:placeholder:text-slate-500 focus:outline-none focus:border-[#2F6FEB] focus:ring-2 focus:ring-[#2F6FEB]/20"
              spellCheck={false}
            />
            <button
              type="submit"
              className="h-11 px-5 rounded-lg bg-[#2F6FEB] hover:bg-[#255BD1] text-white text-sm font-semibold inline-flex items-center justify-center gap-2 transition-colors whitespace-nowrap shrink-0 cursor-pointer"
            >
              <span>Open Address</span>
              <ArrowRight className="w-4 h-4" />
            </button>
          </form>

          <div className="flex flex-wrap items-center gap-x-5 gap-y-2 text-xs text-slate-500 dark:text-slate-400">
            <span>Test hardening:</span>
            <button
              type="button"
              onClick={() => onNavigate('http://192.168.1.99')}
              className="font-mono text-amber-700 dark:text-amber-400 hover:underline cursor-pointer"
            >
              http://192.168.1.99 (Untrusted LAN)
            </button>
            <span aria-hidden="true">·</span>
            <button
              type="button"
              onClick={() => onNavigate('https://example.com')}
              className="font-mono text-red-600 dark:text-red-400 hover:underline cursor-pointer"
            >
              https://example.com (WAN)
            </button>
            <span aria-hidden="true">·</span>
            <button
              type="button"
              onClick={() => onNavigate('http://1.1.1.1')}
              className="font-mono text-red-600 dark:text-red-400 hover:underline cursor-pointer"
            >
              http://1.1.1.1 (WAN IP)
            </button>
          </div>
        </section>

        {/* Session & Hardening Summary Strip */}
        <section className="grid grid-cols-2 lg:grid-cols-4 gap-6 py-6 border-y border-slate-200 dark:border-[#1E2534]">
          <div className="space-y-1">
            <p className="text-xs text-slate-500 dark:text-slate-400">Approved Safe IPs</p>
            <p className="text-lg font-semibold font-mono tabular-nums text-slate-900 dark:text-slate-100">
              {activeSafeIps} Active
            </p>
          </div>
          <div className="space-y-1">
            <p className="text-xs text-slate-500 dark:text-slate-400">Egress Policy</p>
            <p className="text-lg font-semibold text-emerald-700 dark:text-emerald-400">
              {policy.strictSafeIpOnly ? 'Default-Deny' : 'Subnet LAN'}
            </p>
          </div>
          <div className="space-y-1">
            <p className="text-xs text-slate-500 dark:text-slate-400">Telemetry & Logs</p>
            <p className="text-lg font-semibold text-emerald-700 dark:text-emerald-400">
              Stripped
            </p>
          </div>
          <div className="space-y-1">
            <p className="text-xs text-slate-500 dark:text-slate-400">Custom Bookmarks</p>
            <p className="text-lg font-semibold font-mono tabular-nums text-slate-900 dark:text-slate-100">
              {bookmarks.length} Saved
            </p>
          </div>
        </section>

        {/* Discovered Local Network Services */}
        <section className="space-y-4">
          <div className="flex items-baseline justify-between gap-4">
            <h2 className="text-lg font-semibold text-slate-900 dark:text-slate-100">
              Approved Local Services
            </h2>
            <button
              type="button"
              onClick={() => onNavigate('geckgo://network')}
              className="text-xs font-medium text-[#2F6FEB] dark:text-[#60A5FA] hover:underline cursor-pointer"
            >
              Edit Safe IP List
            </button>
          </div>

          <div className="grid grid-cols-1 md:grid-cols-2 lg:grid-cols-3 gap-4">
            {DISCOVERED_SERVICES.map((svc) => {
              const Icon = svc.icon;
              return (
                <button
                  key={svc.url}
                  type="button"
                  onClick={() => onNavigate(svc.url)}
                  className="text-left p-5 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] hover:border-[#2F6FEB] dark:hover:border-[#3B82F6] transition-colors space-y-3 cursor-pointer"
                >
                  <div className="flex items-center justify-between gap-3">
                    <span className="text-xs font-mono text-slate-500 dark:text-slate-400 truncate">
                      {svc.subnet}
                    </span>
                    <Icon className="w-4 h-4 text-slate-500 dark:text-slate-400 shrink-0" />
                  </div>
                  <div className="space-y-1">
                    <h3 className="text-sm font-semibold text-slate-900 dark:text-slate-100">{svc.name}</h3>
                    <p className="text-xs text-slate-600 dark:text-slate-400 leading-relaxed">{svc.detail}</p>
                  </div>
                  <p className="text-xs font-mono text-[#2F6FEB] dark:text-[#60A5FA] truncate">{svc.url}</p>
                </button>
              );
            })}
          </div>
        </section>

        {/* Built-In GeckGo Workspaces */}
        <section className="space-y-4">
          <div className="flex items-baseline justify-between gap-4">
            <h2 className="text-lg font-semibold text-slate-900 dark:text-slate-100">
              GeckGo Engineering &amp; Management
            </h2>
            <button
              type="button"
              onClick={() => onNavigate('geckgo://overview')}
              className="text-xs font-medium text-[#2F6FEB] dark:text-[#60A5FA] hover:underline cursor-pointer"
            >
              Open Overview HTML, README &amp; License
            </button>
          </div>
          <div className="grid grid-cols-1 md:grid-cols-2 lg:grid-cols-4 gap-4">
            <button
              type="button"
              onClick={() => onNavigate('geckgo://network')}
              className="text-left p-5 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] hover:border-[#2F6FEB] transition-colors space-y-2 cursor-pointer"
            >
              <div className="flex items-center justify-between">
                <span className="text-xs font-mono text-slate-500 dark:text-slate-400">geckgo://network</span>
                <ShieldCheck className="w-4 h-4 text-emerald-600 dark:text-emerald-400" />
              </div>
              <h3 className="text-sm font-semibold text-slate-900 dark:text-slate-100">Safe IPs & LAN Guard</h3>
              <p className="text-xs text-slate-600 dark:text-slate-400 leading-relaxed">
                Approve exact IPs, CIDRs, and ports with default-deny protection.
              </p>
            </button>

            <button
              type="button"
              onClick={() => onNavigate('geckgo://bookmarks')}
              className="text-left p-5 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] hover:border-[#2F6FEB] transition-colors space-y-2 cursor-pointer"
            >
              <div className="flex items-center justify-between">
                <span className="text-xs font-mono text-slate-500 dark:text-slate-400">geckgo://bookmarks</span>
                <Bookmark className="w-4 h-4 text-[#2F6FEB]" />
              </div>
              <h3 className="text-sm font-semibold text-slate-900 dark:text-slate-100">Custom Bookmarks</h3>
              <p className="text-xs text-slate-600 dark:text-slate-400 leading-relaxed">
                Organize local hosts with custom names, folders, notes, and JSON backup.
              </p>
            </button>

            <button
              type="button"
              onClick={() => onNavigate('geckgo://gecko')}
              className="text-left p-5 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] hover:border-[#2F6FEB] transition-colors space-y-2 cursor-pointer"
            >
              <div className="flex items-center justify-between">
                <span className="text-xs font-mono text-slate-500 dark:text-slate-400">geckgo://gecko</span>
                <Cpu className="w-4 h-4 text-slate-500 dark:text-slate-400" />
              </div>
              <h3 className="text-sm font-semibold text-slate-900 dark:text-slate-100">Gecko & Wayland Stack</h3>
              <p className="text-xs text-slate-600 dark:text-slate-400 leading-relaxed">
                Review the boundary between Gecko core and custom Fedora layers.
              </p>
            </button>

            <button
              type="button"
              onClick={() => onNavigate('geckgo://desktop')}
              className="text-left p-5 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] hover:border-[#2F6FEB] transition-colors space-y-2 cursor-pointer"
            >
              <div className="flex items-center justify-between">
                <span className="text-xs font-mono text-slate-500 dark:text-slate-400">geckgo://desktop</span>
                <Monitor className="w-4 h-4 text-[#2F6FEB]" />
              </div>
              <h3 className="text-sm font-semibold text-slate-900 dark:text-slate-100">Desktop App & Icon</h3>
              <p className="text-xs text-slate-600 dark:text-slate-400 leading-relaxed">
                Install standalone desktop mode or download the Fedora .desktop launcher and Gecko icon.
              </p>
            </button>
          </div>
        </section>
      </div>
    </div>
  );
};
