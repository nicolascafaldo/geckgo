import React, { useState } from 'react';
import { ArrowLeft, ShieldAlert, ShieldPlus } from 'lucide-react';
import { PolicyVerdict } from '../../types/browser';

interface BlockedPageProps {
  verdict: PolicyVerdict;
  onGoHome: () => void;
  onInspectNetwork: () => void;
  onTrustLocalTarget: (target: string, label: string, port: string) => void;
}

export const BlockedPage: React.FC<BlockedPageProps> = ({
  verdict,
  onGoHome,
  onInspectNetwork,
  onTrustLocalTarget,
}) => {
  const [customLabel, setCustomLabel] = useState(verdict.hostname);
  const [pinPort, setPinPort] = useState(true);
  const effectivePort = verdict.port || (verdict.protocol === 'https:' ? '443' : '80');
  const isUntrustedLan = verdict.canAddToSafeList && verdict.scope === 'untrusted-lan';

  const handleApprove = (e: React.FormEvent) => {
    e.preventDefault();
    onTrustLocalTarget(
      verdict.hostname,
      customLabel.trim() || verdict.hostname,
      pinPort ? effectivePort : '',
    );
  };

  return (
    <div className="min-h-full bg-[#F5F7FA] dark:bg-[#0D1016] text-slate-900 dark:text-slate-100 flex items-center justify-center p-8">
      <div className="w-full max-w-2xl p-8 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] space-y-6">
        <div className="flex items-start gap-4">
          <div
            className={`p-2.5 rounded-lg shrink-0 ${
              isUntrustedLan
                ? 'bg-amber-50 dark:bg-amber-950/50 text-amber-700 dark:text-amber-400'
                : 'bg-red-50 dark:bg-red-950/50 text-red-600 dark:text-red-400'
            }`}
          >
            <ShieldAlert className="w-6 h-6" />
          </div>
          <div className="space-y-1.5 min-w-0">
            <p
              className={`text-xs font-medium ${
                isUntrustedLan ? 'text-amber-700 dark:text-amber-400' : 'text-red-600 dark:text-red-400'
              }`}
            >
              {isUntrustedLan
                ? 'Connection Aborted · Strict Safe-IP Default-Deny'
                : 'Connection Permanently Blocked · Local-Network-Only Policy'}
            </p>
            <h1 className="text-2xl font-bold tracking-tight text-slate-900 dark:text-slate-50">
              {isUntrustedLan ? 'Local Host Not on Your Safe IP List' : 'External WAN Address Blocked'}
            </h1>
            <p className="text-sm text-slate-600 dark:text-slate-400 leading-relaxed">{verdict.reason}</p>
          </div>
        </div>

        <dl className="grid grid-cols-1 sm:grid-cols-2 gap-4 py-5 border-y border-slate-200 dark:border-[#222938] text-xs">
          <div className="space-y-1">
            <dt className="text-slate-500 dark:text-slate-400">Requested Target</dt>
            <dd className="font-mono text-slate-900 dark:text-slate-100 break-all">{verdict.normalizedUrl}</dd>
          </div>
          <div className="space-y-1">
            <dt className="text-slate-500 dark:text-slate-400">Matched Policy Rule</dt>
            <dd className={`font-medium ${isUntrustedLan ? 'text-amber-700 dark:text-amber-400' : 'text-red-600 dark:text-red-400'}`}>
              {verdict.matchedRule}
            </dd>
          </div>
          <div className="space-y-1">
            <dt className="text-slate-500 dark:text-slate-400">Enforcement Layer</dt>
            <dd className="font-mono text-slate-800 dark:text-slate-200">{verdict.enforcementLayer}</dd>
          </div>
          <div className="space-y-1">
            <dt className="text-slate-500 dark:text-slate-400">Evaluated Host / Port</dt>
            <dd className="font-mono text-slate-800 dark:text-slate-200">{verdict.cidrOrSuffix}</dd>
          </div>
        </dl>

        {/* Only offer approval for verified private/local hosts — NEVER for public WAN */}
        {isUntrustedLan && (
          <form onSubmit={handleApprove} className="space-y-3 pb-4 border-b border-slate-200 dark:border-[#222938]">
            <p className="text-xs font-semibold text-slate-900 dark:text-slate-100">
              Deem this local IP safe and allow connections?
            </p>
            <div className="flex flex-col sm:flex-row gap-2.5">
              <input
                type="text"
                value={customLabel}
                onChange={(e) => setCustomLabel(e.target.value)}
                placeholder="Custom name for this Safe IP..."
                className="flex-1 h-9 px-3 rounded-lg bg-[#F5F7FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F] text-xs text-slate-900 dark:text-slate-100 focus:outline-none focus:border-[#2F6FEB]"
              />
              <button
                type="submit"
                className="h-9 px-4 rounded-lg bg-emerald-600 hover:bg-emerald-700 text-white text-xs font-semibold inline-flex items-center justify-center gap-1.5 transition-colors whitespace-nowrap shrink-0 cursor-pointer"
              >
                <ShieldPlus className="w-3.5 h-3.5" />
                <span>Approve & Connect</span>
              </button>
            </div>
            <label className="inline-flex items-center gap-2 text-xs text-slate-600 dark:text-slate-400 cursor-pointer">
              <input
                type="checkbox"
                checked={pinPort}
                onChange={(e) => setPinPort(e.target.checked)}
                className="rounded accent-emerald-600"
              />
              <span>Pin strictly to TCP port {effectivePort} only</span>
            </label>
          </form>
        )}

        <div className="flex flex-wrap items-center gap-3">
          <button
            type="button"
            onClick={onGoHome}
            className="px-4 py-2 rounded-lg bg-[#2F6FEB] hover:bg-[#255BD1] text-white text-xs font-semibold inline-flex items-center gap-2 transition-colors whitespace-nowrap shrink-0 cursor-pointer"
          >
            <ArrowLeft className="w-3.5 h-3.5" />
            <span>Return to GeckGo Start</span>
          </button>
          <button
            type="button"
            onClick={onInspectNetwork}
            className="px-4 py-2 rounded-lg border border-slate-200 dark:border-[#2A3346] hover:bg-slate-100 dark:hover:bg-[#1C2332] text-slate-700 dark:text-slate-200 text-xs font-medium transition-colors whitespace-nowrap shrink-0 cursor-pointer"
          >
            Manage Safe IP List
          </button>
        </div>
      </div>
    </div>
  );
};
