import React, { useMemo, useState } from 'react';
import { Check, Pencil, Plus, ShieldAlert, ShieldCheck, Trash2, X } from 'lucide-react';
import { evaluateLanPolicy, validateSafeTargetInput } from '../../engine/lanGuard';
import { LanPolicyConfig, SafeTargetEntry } from '../../types/browser';

interface NetworkPolicyPageProps {
  policy: LanPolicyConfig;
  onUpdatePolicy: (patch: Partial<LanPolicyConfig>) => void;
  onSaveSafeTarget: (entry: Omit<SafeTargetEntry, 'id'>, editId?: string) => void;
  onToggleSafeTarget: (id: string) => void;
  onDeleteSafeTarget: (id: string) => void;
  onNavigate: (url: string) => void;
}

export const NetworkPolicyPage: React.FC<NetworkPolicyPageProps> = ({
  policy,
  onUpdatePolicy,
  onSaveSafeTarget,
  onToggleSafeTarget,
  onDeleteSafeTarget,
  onNavigate,
}) => {
  const [probeInput, setProbeInput] = useState('http://192.168.1.99:8080');

  // Safe IP Allowlist form state
  const [editingId, setEditingId] = useState<string | null>(null);
  const [targetInput, setTargetInput] = useState('');
  const [labelInput, setLabelInput] = useState('');
  const [portsInput, setPortsInput] = useState('');
  const [noteInput, setNoteInput] = useState('');
  const [formError, setFormError] = useState<string | null>(null);

  const probeVerdict = useMemo(() => evaluateLanPolicy(probeInput, policy), [probeInput, policy]);

  const resetSafeForm = () => {
    setEditingId(null);
    setTargetInput('');
    setLabelInput('');
    setPortsInput('');
    setNoteInput('');
    setFormError(null);
  };

  const handleEditSafeTarget = (item: SafeTargetEntry) => {
    setEditingId(item.id);
    setTargetInput(item.target);
    setLabelInput(item.label);
    setPortsInput(item.allowedPorts);
    setNoteInput(item.note);
    setFormError(null);
  };

  const handleSubmitSafeTarget = (e: React.FormEvent) => {
    e.preventDefault();
    const validation = validateSafeTargetInput(targetInput, policy.allowCgnatVpn);
    if (!validation.valid) {
      setFormError(validation.error ?? 'Invalid local IP or hostname.');
      return;
    }

    const cleanedPorts = portsInput
      .split(',')
      .map((p) => p.trim())
      .filter((p) => /^\d{1,5}$/.test(p) && Number(p) >= 1 && Number(p) <= 65535)
      .join(',');

    if (portsInput.trim() && !cleanedPorts) {
      setFormError('Enter valid comma-separated TCP ports (1–65535), or leave blank for any local port.');
      return;
    }

    const duplicate = policy.safeTargets.find(
      (item) => item.target.toLowerCase() === validation.normalized && item.id !== editingId,
    );
    if (duplicate) {
      setFormError(`"${validation.normalized}" is already on your Safe IP list (${duplicate.label}).`);
      return;
    }

    onSaveSafeTarget(
      {
        target: validation.normalized,
        label: labelInput.trim() || validation.normalized,
        allowedPorts: cleanedPorts,
        note: noteInput.trim(),
        enabled: true,
      },
      editingId ?? undefined,
    );
    resetSafeForm();
  };

  const subnetRules: Array<{
    key: keyof LanPolicyConfig;
    label: string;
    cidr: string;
    rfc: string;
    enabled: boolean;
  }> = [
    { key: 'allowLoopback', label: 'Loopback Interface', cidr: '127.0.0.0/8 · ::1 · localhost', rfc: 'RFC 1122 / 4291', enabled: policy.allowLoopback },
    { key: 'allowRfc1918', label: 'Private IPv4 Subnets', cidr: '10.0.0.0/8 · 172.16.0.0/12 · 192.168.0.0/16', rfc: 'RFC 1918', enabled: policy.allowRfc1918 },
    { key: 'allowLinkLocal', label: 'Link-Local Unicast', cidr: '169.254.0.0/16 · fe80::/10', rfc: 'RFC 3927 / 4291', enabled: policy.allowLinkLocal },
    { key: 'allowUlaIpv6', label: 'IPv6 Unique Local (ULA)', cidr: 'fc00::/7', rfc: 'RFC 4193', enabled: policy.allowUlaIpv6 },
    { key: 'allowMdnsLocal', label: 'Multicast DNS (Avahi)', cidr: '*.local (224.0.0.251:5353)', rfc: 'RFC 6762', enabled: policy.allowMdnsLocal },
    { key: 'allowHomeArpa', label: 'Local Home Domains', cidr: '*.home.arpa · *.lan · single-label', rfc: 'RFC 8375', enabled: policy.allowHomeArpa },
    { key: 'allowCgnatVpn', label: 'Overlay Mesh / CGNAT', cidr: '100.64.0.0/10 (WireGuard / Tailscale)', rfc: 'RFC 6598', enabled: policy.allowCgnatVpn },
  ];

  const activeSafeCount = policy.safeTargets.filter((t) => t.enabled).length;

  return (
    <div className="min-h-full bg-[#F5F7FA] dark:bg-[#0D1016] text-slate-900 dark:text-slate-100">
      <div className="max-w-5xl mx-auto px-8 py-10 space-y-10">
        <div className="flex flex-wrap items-end justify-between gap-4">
          <div className="space-y-2 max-w-2xl">
            <p className="text-xs font-mono text-slate-500 dark:text-slate-400">
              geckgo://network · {activeSafeCount} active safe targets · default-deny
            </p>
            <h1 className="text-2xl font-bold tracking-tight">Hardened Safe IP Allowlist & LAN Guard</h1>
            <p className="text-sm text-slate-600 dark:text-slate-400">
              Control the exact local IP addresses, CIDRs, and TCP ports GeckGo is allowed to connect to. Public WAN
              IPs and external domains are permanently forbidden and cannot be added.
            </p>
          </div>
          <button
            type="button"
            onClick={() => onUpdatePolicy({ strictSafeIpOnly: !policy.strictSafeIpOnly })}
            className={`px-4 py-2 rounded-lg text-xs font-semibold border transition-colors whitespace-nowrap shrink-0 cursor-pointer ${
              policy.strictSafeIpOnly
                ? 'border-emerald-600/35 bg-emerald-50 dark:bg-emerald-950/40 text-emerald-700 dark:text-emerald-400'
                : 'border-amber-600/35 bg-amber-50 dark:bg-amber-950/40 text-amber-700 dark:text-amber-400'
            }`}
          >
            {policy.strictSafeIpOnly ? 'Strict Safe-IP Only: Enabled' : 'Subnet-Wide Mode (Less Strict)'}
          </button>
        </div>

        {/* User Safe IP Allowlist Manager */}
        <section className="space-y-4">
          <div className="flex flex-wrap items-baseline justify-between gap-2">
            <h2 className="text-base font-semibold">Approved Safe IPs, CIDRs & Local Hosts</h2>
            <span className="text-xs text-slate-500 dark:text-slate-400">
              Synced live to /etc/geckgo/safe_ips.conf and Kernel 7.3 nftables
            </span>
          </div>

          <form
            onSubmit={handleSubmitSafeTarget}
            className="p-5 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] space-y-4"
          >
            <div className="flex items-center justify-between">
              <p className="text-xs font-semibold text-slate-900 dark:text-slate-100">
                {editingId ? 'Edit Approved Safe IP Entry' : 'Approve a Safe Local IP, CIDR, or Host'}
              </p>
              {editingId && (
                <button
                  type="button"
                  onClick={resetSafeForm}
                  className="text-xs text-slate-500 hover:text-slate-900 dark:hover:text-slate-100 inline-flex items-center gap-1 cursor-pointer"
                >
                  <X className="w-3.5 h-3.5" />
                  <span>Cancel</span>
                </button>
              )}
            </div>

            <div className="grid grid-cols-1 md:grid-cols-12 gap-3">
              <div className="md:col-span-3 space-y-1">
                <label className="text-[11px] text-slate-500 dark:text-slate-400">Safe IP / CIDR / Local Host</label>
                <input
                  type="text"
                  value={targetInput}
                  onChange={(e) => setTargetInput(e.target.value)}
                  placeholder="192.168.1.50 or 10.0.4.0/24"
                  className="w-full h-9 px-3 rounded-lg bg-[#F5F7FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F] text-xs font-mono text-slate-900 dark:text-slate-100 focus:outline-none focus:border-[#2F6FEB]"
                  spellCheck={false}
                />
              </div>
              <div className="md:col-span-3 space-y-1">
                <label className="text-[11px] text-slate-500 dark:text-slate-400">Custom Label</label>
                <input
                  type="text"
                  value={labelInput}
                  onChange={(e) => setLabelInput(e.target.value)}
                  placeholder="e.g. Proxmox Hypervisor"
                  className="w-full h-9 px-3 rounded-lg bg-[#F5F7FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F] text-xs text-slate-900 dark:text-slate-100 focus:outline-none focus:border-[#2F6FEB]"
                />
              </div>
              <div className="md:col-span-2 space-y-1">
                <label className="text-[11px] text-slate-500 dark:text-slate-400">Allowed Ports (Opt.)</label>
                <input
                  type="text"
                  value={portsInput}
                  onChange={(e) => setPortsInput(e.target.value)}
                  placeholder="80,443,8006"
                  className="w-full h-9 px-3 rounded-lg bg-[#F5F7FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F] text-xs font-mono text-slate-900 dark:text-slate-100 focus:outline-none focus:border-[#2F6FEB]"
                  spellCheck={false}
                />
              </div>
              <div className="md:col-span-2 space-y-1">
                <label className="text-[11px] text-slate-500 dark:text-slate-400">Note (Optional)</label>
                <input
                  type="text"
                  value={noteInput}
                  onChange={(e) => setNoteInput(e.target.value)}
                  placeholder="VLAN 20 mgmt"
                  className="w-full h-9 px-3 rounded-lg bg-[#F5F7FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F] text-xs text-slate-900 dark:text-slate-100 focus:outline-none focus:border-[#2F6FEB]"
                />
              </div>
              <div className="md:col-span-2 flex items-end">
                <button
                  type="submit"
                  className="w-full h-9 px-3 rounded-lg bg-[#2F6FEB] hover:bg-[#255BD1] text-white text-xs font-semibold inline-flex items-center justify-center gap-1.5 transition-colors whitespace-nowrap cursor-pointer"
                >
                  {editingId ? <Check className="w-3.5 h-3.5" /> : <Plus className="w-3.5 h-3.5" />}
                  <span>{editingId ? 'Save' : 'Approve IP'}</span>
                </button>
              </div>
            </div>

            {formError && <p className="text-xs text-red-600 dark:text-red-400 font-medium">{formError}</p>}
          </form>

          <div className="rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] overflow-x-auto">
            {policy.safeTargets.length === 0 ? (
              <div className="p-8 text-center text-xs text-slate-500 dark:text-slate-400">
                Your Safe IP Allowlist is empty. All local network connections are currently denied until you approve
                an IP or local host above.
              </div>
            ) : (
              <table className="w-full text-left border-collapse text-xs">
                <thead>
                  <tr className="border-b border-slate-200 dark:border-[#222938] text-slate-500 dark:text-slate-400">
                    <th className="py-3 px-4 font-medium">Custom Label</th>
                    <th className="py-3 px-4 font-medium">IP / CIDR / Host</th>
                    <th className="py-3 px-4 font-medium">Pinned Ports</th>
                    <th className="py-3 px-4 font-medium">State</th>
                    <th className="py-3 px-4 font-medium text-right">Actions</th>
                  </tr>
                </thead>
                <tbody className="divide-y divide-slate-200/70 dark:divide-[#1E2534]">
                  {policy.safeTargets.map((item) => (
                    <tr key={item.id} className="hover:bg-slate-50 dark:hover:bg-[#19202D]">
                      <td className="py-3 px-4">
                        <p className="font-semibold text-slate-900 dark:text-slate-100">{item.label}</p>
                        {item.note && <p className="text-[11px] text-slate-500 dark:text-slate-400">{item.note}</p>}
                      </td>
                      <td className="py-3 px-4 font-mono tabular-nums text-slate-800 dark:text-slate-200">
                        {item.target}
                      </td>
                      <td className="py-3 px-4 font-mono tabular-nums text-slate-600 dark:text-slate-400">
                        {item.allowedPorts || 'Any local port'}
                      </td>
                      <td className="py-3 px-4 whitespace-nowrap">
                        <button
                          type="button"
                          onClick={() => onToggleSafeTarget(item.id)}
                          className={`px-2.5 py-1 rounded-md text-xs font-medium border transition-colors cursor-pointer ${
                            item.enabled
                              ? 'border-emerald-600/30 bg-emerald-50 dark:bg-emerald-950/40 text-emerald-700 dark:text-emerald-400'
                              : 'border-slate-300 dark:border-[#2B3447] text-slate-500 dark:text-slate-400'
                          }`}
                        >
                          {item.enabled ? 'Allowed' : 'Paused'}
                        </button>
                      </td>
                      <td className="py-3 px-4 text-right whitespace-nowrap">
                        <div className="inline-flex items-center gap-1">
                          <button
                            type="button"
                            onClick={() => handleEditSafeTarget(item)}
                            className="p-1.5 rounded hover:bg-slate-200/70 dark:hover:bg-[#232B3C] text-slate-600 dark:text-slate-300 cursor-pointer"
                            title="Edit Safe IP entry"
                            aria-label={`Edit ${item.label}`}
                          >
                            <Pencil className="w-3.5 h-3.5" />
                          </button>
                          <button
                            type="button"
                            onClick={() => onDeleteSafeTarget(item.id)}
                            className="p-1.5 rounded hover:bg-red-100 dark:hover:bg-red-950/60 text-red-600 dark:text-red-400 cursor-pointer"
                            title="Revoke Safe IP entry"
                            aria-label={`Remove ${item.label}`}
                          >
                            <Trash2 className="w-3.5 h-3.5" />
                          </button>
                        </div>
                      </td>
                    </tr>
                  ))}
                </tbody>
              </table>
            )}
          </div>
        </section>

        {/* Interactive Policy Evaluator */}
        <section className="p-6 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] space-y-5">
          <div className="flex flex-wrap items-baseline justify-between gap-2">
            <h2 className="text-base font-semibold">Interactive Safe IP & Hostname Probe</h2>
            <span className="text-xs text-slate-500 dark:text-slate-400">
              Evaluated synchronously by LanGuardObserver
            </span>
          </div>

          <div className="flex flex-col sm:flex-row gap-3">
            <input
              type="text"
              value={probeInput}
              onChange={(e) => setProbeInput(e.target.value)}
              placeholder="Test any URL, IPv4, IPv6, or port against your Safe IP list..."
              className="flex-1 h-10 px-3.5 rounded-lg bg-[#F5F7FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F] text-xs font-mono text-slate-900 dark:text-slate-100 focus:outline-none focus:border-[#2F6FEB]"
              spellCheck={false}
            />
            <button
              type="button"
              onClick={() => onNavigate(probeInput)}
              className="h-10 px-4 rounded-lg bg-[#2F6FEB] hover:bg-[#255BD1] text-white text-xs font-semibold transition-colors whitespace-nowrap shrink-0 cursor-pointer"
            >
              Navigate in Tab
            </button>
          </div>

          <div className="flex flex-wrap items-center gap-3 text-xs text-slate-500 dark:text-slate-400">
            <span>Test cases:</span>
            {['http://192.168.1.1', 'http://192.168.1.99', 'http://192.168.1.1:9999', 'https://8.8.8.8', 'https://fedoraproject.org'].map(
              (sample) => (
                <button
                  key={sample}
                  type="button"
                  onClick={() => setProbeInput(sample)}
                  className="font-mono text-slate-700 dark:text-slate-300 hover:text-[#2F6FEB] dark:hover:text-[#60A5FA] hover:underline cursor-pointer"
                >
                  {sample}
                </button>
              ),
            )}
          </div>

          <div className="pt-4 border-t border-slate-200 dark:border-[#222938] grid grid-cols-1 md:grid-cols-3 gap-4 text-xs">
            <div className="space-y-1">
              <p className="text-slate-500 dark:text-slate-400">Verdict</p>
              <p
                className={`font-semibold inline-flex items-center gap-1.5 ${
                  probeVerdict.allowed ? 'text-emerald-700 dark:text-emerald-400' : 'text-red-600 dark:text-red-400'
                }`}
              >
                {probeVerdict.allowed ? <ShieldCheck className="w-4 h-4" /> : <ShieldAlert className="w-4 h-4" />}
                <span>
                  {probeVerdict.allowed
                    ? 'Allowed (Approved Safe IP)'
                    : probeVerdict.scope === 'untrusted-lan'
                      ? 'Blocked (Not in Safe IPs)'
                      : 'Blocked (Permanent WAN Drop)'}
                </span>
              </p>
            </div>
            <div className="space-y-1">
              <p className="text-slate-500 dark:text-slate-400">Matched Rule</p>
              <p className="font-medium text-slate-900 dark:text-slate-100">{probeVerdict.matchedRule}</p>
            </div>
            <div className="space-y-1">
              <p className="text-slate-500 dark:text-slate-400">Enforcement Layer</p>
              <p className="font-mono text-slate-700 dark:text-slate-300">{probeVerdict.enforcementLayer}</p>
            </div>
            <div className="md:col-span-3 text-slate-600 dark:text-slate-400">{probeVerdict.reason}</div>
          </div>
        </section>

        {/* Underlying Subnet Ceilings */}
        <section className="space-y-3">
          <div className="flex flex-wrap items-baseline justify-between gap-2">
            <h2 className="text-base font-semibold">Permitted Private Subnet Ceilings</h2>
            <span className="text-xs text-slate-500 dark:text-slate-400">
              Hard ceiling applied before Safe IP evaluation
            </span>
          </div>
          <div className="rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] overflow-x-auto">
            <table className="w-full text-left border-collapse text-xs">
              <thead>
                <tr className="border-b border-slate-200 dark:border-[#222938] text-slate-500 dark:text-slate-400">
                  <th className="py-3 px-4 font-medium">Scope</th>
                  <th className="py-3 px-4 font-medium">Address Space / Suffix</th>
                  <th className="py-3 px-4 font-medium">Standard</th>
                  <th className="py-3 px-4 font-medium text-right">Policy State</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-200/70 dark:divide-[#1E2534]">
                {subnetRules.map((rule) => (
                  <tr key={rule.key} className="hover:bg-slate-50 dark:hover:bg-[#19202D]">
                    <td className="py-3 px-4 font-medium text-slate-900 dark:text-slate-100 whitespace-nowrap">
                      {rule.label}
                    </td>
                    <td className="py-3 px-4 font-mono text-slate-600 dark:text-slate-300">{rule.cidr}</td>
                    <td className="py-3 px-4 text-slate-500 dark:text-slate-400 whitespace-nowrap">{rule.rfc}</td>
                    <td className="py-3 px-4 text-right whitespace-nowrap">
                      <button
                        type="button"
                        onClick={() => onUpdatePolicy({ [rule.key]: !rule.enabled })}
                        className={`px-3 py-1 rounded-md text-xs font-medium border transition-colors cursor-pointer ${
                          rule.enabled
                            ? 'border-emerald-600/30 bg-emerald-50 dark:bg-emerald-950/40 text-emerald-700 dark:text-emerald-400'
                            : 'border-slate-300 dark:border-[#2B3447] bg-slate-100 dark:bg-[#1C2230] text-slate-600 dark:text-slate-400'
                        }`}
                      >
                        {rule.enabled ? 'Permitted' : 'Blocked'}
                      </button>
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
