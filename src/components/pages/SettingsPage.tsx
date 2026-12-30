import React from 'react';
import { LanPolicyConfig, TabLayoutMode, ThemeMode } from '../../types/browser';

interface SettingsPageProps {
  policy: LanPolicyConfig;
  theme: ThemeMode;
  tabLayout: TabLayoutMode;
  onUpdatePolicy: (patch: Partial<LanPolicyConfig>) => void;
  onSetTheme: (mode: ThemeMode) => void;
  onSetTabLayout: (layout: TabLayoutMode) => void;
  onResetDefaults: () => void;
}

export const SettingsPage: React.FC<SettingsPageProps> = ({
  policy,
  theme,
  tabLayout,
  onUpdatePolicy,
  onSetTheme,
  onSetTabLayout,
  onResetDefaults,
}) => {
  return (
    <div className="min-h-full bg-[#F5F7FA] dark:bg-[#0D1016] text-slate-900 dark:text-slate-100">
      <div className="max-w-3xl mx-auto px-8 py-10 space-y-10">
        <div className="space-y-2">
          <p className="text-xs font-mono text-slate-500 dark:text-slate-400">geckgo://settings</p>
          <h1 className="text-2xl font-bold tracking-tight">GeckGo Preferences & Hardening</h1>
          <p className="text-sm text-slate-600 dark:text-slate-400">
            All preferences persist strictly in local profile storage and sync directly into your exportable Fedora
            44–45 <code className="text-xs">geckgo_hardened.js</code> and <code className="text-xs">nftables</code>{' '}
            configs.
          </p>
        </div>

        {/* Wayland Appearance & Shell */}
        <section className="space-y-4">
          <h2 className="text-base font-semibold">Wayland Chrome & Display</h2>
          <div className="rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] divide-y divide-slate-200/70 dark:divide-[#1E2534]">
            <div className="flex flex-wrap items-center justify-between gap-4 p-4">
              <div>
                <p className="text-sm font-medium">Color Scheme</p>
                <p className="text-xs text-slate-500 dark:text-slate-400">
                  Matches Fedora Workstation Adwaita dark or light surfaces.
                </p>
              </div>
              <div className="flex items-center gap-1 p-1 rounded-lg bg-slate-100 dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F]">
                {(['dark', 'light'] as const).map((mode) => (
                  <button
                    key={mode}
                    type="button"
                    onClick={() => onSetTheme(mode)}
                    className={`px-3 py-1 text-xs font-medium rounded-md capitalize transition-colors cursor-pointer ${
                      theme === mode
                        ? 'bg-white dark:bg-[#222A3B] text-slate-900 dark:text-slate-100'
                        : 'text-slate-600 dark:text-slate-400'
                    }`}
                  >
                    {mode}
                  </button>
                ))}
              </div>
            </div>

            <div className="flex flex-wrap items-center justify-between gap-4 p-4">
              <div>
                <p className="text-sm font-medium">Tab Strip Orientation</p>
                <p className="text-xs text-slate-500 dark:text-slate-400">
                  Switch between classic top CSD tabs and a collapsible vertical rail.
                </p>
              </div>
              <div className="flex items-center gap-1 p-1 rounded-lg bg-slate-100 dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F]">
                {(['horizontal', 'vertical'] as const).map((layout) => (
                  <button
                    key={layout}
                    type="button"
                    onClick={() => onSetTabLayout(layout)}
                    className={`px-3 py-1 text-xs font-medium rounded-md capitalize transition-colors cursor-pointer ${
                      tabLayout === layout
                        ? 'bg-white dark:bg-[#222A3B] text-slate-900 dark:text-slate-100'
                        : 'text-slate-600 dark:text-slate-400'
                    }`}
                  >
                    {layout}
                  </button>
                ))}
              </div>
            </div>

            <div className="flex flex-wrap items-center justify-between gap-4 p-4">
              <div>
                <p className="text-sm font-medium">Wayland Fractional Scale Target</p>
                <p className="text-xs text-slate-500 dark:text-slate-400">
                  Preferred <code className="text-xs">wp_fractional_scale_v1</code> scale factor for native builds.
                </p>
              </div>
              <div className="flex items-center gap-1 p-1 rounded-lg bg-slate-100 dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F]">
                {[1, 1.25, 1.5, 2].map((scale) => (
                  <button
                    key={scale}
                    type="button"
                    onClick={() => onUpdatePolicy({ fractionalScale: scale })}
                    className={`px-2.5 py-1 text-xs font-mono tabular-nums font-medium rounded-md transition-colors cursor-pointer ${
                      policy.fractionalScale === scale
                        ? 'bg-white dark:bg-[#222A3B] text-slate-900 dark:text-slate-100'
                        : 'text-slate-600 dark:text-slate-400'
                    }`}
                  >
                    {scale}x
                  </button>
                ))}
              </div>
            </div>
          </div>
        </section>

        {/* Gecko Engine & Kernel 7.3.1 Hardening */}
        <section className="space-y-4">
          <h2 className="text-base font-semibold">Gecko Engine & Kernel 7.3.1+ Hardening</h2>
          <div className="rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] divide-y divide-slate-200/70 dark:divide-[#1E2534]">
            <div className="flex flex-wrap items-center justify-between gap-4 p-4">
              <div className="max-w-md">
                <p className="text-sm font-medium">Strict Safe-IP Default-Deny Mode</p>
                <p className="text-xs text-slate-500 dark:text-slate-400">
                  Only allow connections to IPs, CIDRs, and ports explicitly approved in your Safe IP list.
                </p>
              </div>
              <button
                type="button"
                onClick={() => onUpdatePolicy({ strictSafeIpOnly: !policy.strictSafeIpOnly })}
                className={`px-3 py-1.5 rounded-lg text-xs font-medium border transition-colors cursor-pointer ${
                  policy.strictSafeIpOnly
                    ? 'border-emerald-600/30 bg-emerald-50 dark:bg-emerald-950/40 text-emerald-700 dark:text-emerald-400'
                    : 'border-amber-600/30 bg-amber-50 dark:bg-amber-950/40 text-amber-700 dark:text-amber-400'
                }`}
              >
                {policy.strictSafeIpOnly ? 'Enforced' : 'Subnet-Wide'}
              </button>
            </div>

            <div className="flex flex-wrap items-center justify-between gap-4 p-4">
              <div className="max-w-md">
                <p className="text-sm font-medium">Landlock LSM v6 Confinement</p>
                <p className="text-xs text-slate-500 dark:text-slate-400">
                  Enforce filesystem and TCP connect port restrictions at kernel level before Gecko initializes.
                </p>
              </div>
              <button
                type="button"
                onClick={() => onUpdatePolicy({ landlockEnforced: !policy.landlockEnforced })}
                className={`px-3 py-1.5 rounded-lg text-xs font-medium border transition-colors cursor-pointer ${
                  policy.landlockEnforced
                    ? 'border-emerald-600/30 bg-emerald-50 dark:bg-emerald-950/40 text-emerald-700 dark:text-emerald-400'
                    : 'border-slate-300 dark:border-[#2B3447] text-slate-600 dark:text-slate-400'
                }`}
              >
                {policy.landlockEnforced ? 'Enforced' : 'Advisory Only'}
              </button>
            </div>

            <div className="flex flex-wrap items-center justify-between gap-4 p-4">
              <div className="max-w-md">
                <p className="text-sm font-medium">SpiderMonkey JIT-less / Wasm Hardening</p>
                <p className="text-xs text-slate-500 dark:text-slate-400">
                  Disable Ion/Baseline JIT and WebAssembly compilation inside Gecko to shrink exploit surface on
                  untrusted local panels.
                </p>
              </div>
              <button
                type="button"
                onClick={() => onUpdatePolicy({ disableJsJit: !policy.disableJsJit })}
                className={`px-3 py-1.5 rounded-lg text-xs font-medium border transition-colors cursor-pointer ${
                  policy.disableJsJit
                    ? 'border-emerald-600/30 bg-emerald-50 dark:bg-emerald-950/40 text-emerald-700 dark:text-emerald-400'
                    : 'border-slate-300 dark:border-[#2B3447] text-slate-600 dark:text-slate-400'
                }`}
              >
                {policy.disableJsJit ? 'JIT Disabled' : 'JIT Standard'}
              </button>
            </div>

            <div className="flex flex-wrap items-center justify-between gap-4 p-4">
              <div className="max-w-md">
                <p className="text-sm font-medium">Block Cross-Origin Subresources & Referers</p>
                <p className="text-xs text-slate-500 dark:text-slate-400">
                  Prevents local admin dashboards from leaking referers or pulling third-party scripts across subnets.
                </p>
              </div>
              <button
                type="button"
                onClick={() => onUpdatePolicy({ blockCrossOriginSubresources: !policy.blockCrossOriginSubresources })}
                className={`px-3 py-1.5 rounded-lg text-xs font-medium border transition-colors cursor-pointer ${
                  policy.blockCrossOriginSubresources
                    ? 'border-emerald-600/30 bg-emerald-50 dark:bg-emerald-950/40 text-emerald-700 dark:text-emerald-400'
                    : 'border-slate-300 dark:border-[#2B3447] text-slate-600 dark:text-slate-400'
                }`}
              >
                {policy.blockCrossOriginSubresources ? 'Blocked' : 'Standard'}
              </button>
            </div>

            <div className="flex flex-wrap items-center justify-between gap-4 p-4">
              <div className="max-w-md">
                <p className="text-sm font-medium">Block Camera, Microphone, Geolocation & Sensors</p>
                <p className="text-xs text-slate-500 dark:text-slate-400">
                  Globally denies hardware permission prompts across all local pages.
                </p>
              </div>
              <button
                type="button"
                onClick={() => onUpdatePolicy({ blockHardwareSensors: !policy.blockHardwareSensors })}
                className={`px-3 py-1.5 rounded-lg text-xs font-medium border transition-colors cursor-pointer ${
                  policy.blockHardwareSensors
                    ? 'border-emerald-600/30 bg-emerald-50 dark:bg-emerald-950/40 text-emerald-700 dark:text-emerald-400'
                    : 'border-slate-300 dark:border-[#2B3447] text-slate-600 dark:text-slate-400'
                }`}
              >
                {policy.blockHardwareSensors ? 'Denied Globally' : 'Prompt'}
              </button>
            </div>

            <div className="flex flex-wrap items-center justify-between gap-4 p-4">
              <div className="max-w-md">
                <p className="text-sm font-medium">WebRTC mDNS-Only ICE Candidates</p>
                <p className="text-xs text-slate-500 dark:text-slate-400">
                  Block STUN/TURN WAN servers and restrict WebRTC peer discovery strictly to local link candidates.
                </p>
              </div>
              <button
                type="button"
                onClick={() => onUpdatePolicy({ webrtcMdnsOnly: !policy.webrtcMdnsOnly })}
                className={`px-3 py-1.5 rounded-lg text-xs font-medium border transition-colors cursor-pointer ${
                  policy.webrtcMdnsOnly
                    ? 'border-emerald-600/30 bg-emerald-50 dark:bg-emerald-950/40 text-emerald-700 dark:text-emerald-400'
                    : 'border-slate-300 dark:border-[#2B3447] text-slate-600 dark:text-slate-400'
                }`}
              >
                {policy.webrtcMdnsOnly ? 'Enabled' : 'Disabled'}
              </button>
            </div>

            <div className="flex flex-wrap items-center justify-between gap-4 p-4">
              <div className="max-w-md">
                <p className="text-sm font-medium">Local TLS Certificate Mode (NSS)</p>
                <p className="text-xs text-slate-500 dark:text-slate-400">
                  Controls how Gecko&apos;s NSS verifies self-signed router, NAS, and homelab HTTPS certificates.
                </p>
              </div>
              <div className="flex items-center gap-1 p-1 rounded-lg bg-slate-100 dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F]">
                {(
                  [
                    { id: 'strict-local-ca', label: 'System CA' },
                    { id: 'tofu', label: 'TOFU Pin' },
                    { id: 'permissive-lan', label: 'Permissive' },
                  ] as const
                ).map((opt) => (
                  <button
                    key={opt.id}
                    type="button"
                    onClick={() => onUpdatePolicy({ localCaMode: opt.id })}
                    className={`px-2.5 py-1 text-xs font-medium rounded-md whitespace-nowrap transition-colors cursor-pointer ${
                      policy.localCaMode === opt.id
                        ? 'bg-white dark:bg-[#222A3B] text-slate-900 dark:text-slate-100'
                        : 'text-slate-600 dark:text-slate-400'
                    }`}
                  >
                    {opt.label}
                  </button>
                ))}
              </div>
            </div>
          </div>
        </section>

        {/* Permanently Locked Zero-Telemetry & Zero-Logging Guarantee */}
        <section className="space-y-4">
          <h2 className="text-base font-semibold">Telemetry, Diagnostics & Logging (Permanently Stripped)</h2>
          <div className="rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] divide-y divide-slate-200/70 dark:divide-[#1E2534] text-xs">
            {[
              ['Mozilla Telemetry, Glean & FOG', 'Compiled out (mozconfig.geckgo) & locked off'],
              ['Crash Reporting & Health Reports', 'Disabled (--disable-crashreporter) & breakpad URL cleared'],
              ['Normandy, Nimbus & Remote Settings', 'Removed · zero experiment or study fetches'],
              ['sendBeacon, <a ping> & Private Attribution', 'Dropped unconditionally in Necko LanGuardObserver'],
              ['Local Audit, History, Session & Packet Logs', 'Stripped · silent nftables drop & places.history locked off'],
              ['External Fonts, Captive Portal & OCSP WAN', 'Removed · zero third-party outbound connections'],
            ].map(([name, status]) => (
              <div key={name} className="flex flex-wrap items-center justify-between gap-2 px-4 py-3">
                <span className="font-medium text-slate-900 dark:text-slate-100">{name}</span>
                <span className="text-emerald-700 dark:text-emerald-400 font-medium">{status}</span>
              </div>
            ))}
          </div>
        </section>

        <div className="pt-2 flex items-center justify-between border-t border-slate-200 dark:border-[#222938]">
          <p className="text-xs text-slate-500 dark:text-slate-400">
            Restore hardened Safe-IP and Fedora defaults.
          </p>
          <button
            type="button"
            onClick={onResetDefaults}
            className="px-4 py-2 rounded-lg border border-slate-200 dark:border-[#2A3346] hover:bg-slate-100 dark:hover:bg-[#1C2332] text-xs font-medium text-slate-700 dark:text-slate-200 transition-colors cursor-pointer"
          >
            Reset Defaults
          </button>
        </div>
      </div>
    </div>
  );
};
