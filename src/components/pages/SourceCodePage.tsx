import React, { useMemo, useState } from 'react';
import { Check, Copy, Download, FileCode2, Search } from 'lucide-react';
import { buildNativeSourceFiles } from '../../data/nativeSourceTree';
import { downloadSourceTarGz } from '../../engine/tarGzExport';
import { LanPolicyConfig } from '../../types/browser';

interface SourceCodePageProps {
  policy: LanPolicyConfig;
}

export const SourceCodePage: React.FC<SourceCodePageProps> = ({ policy }) => {
  const sourceFiles = useMemo(() => buildNativeSourceFiles(policy), [policy]);
  const [selectedPath, setSelectedPath] = useState('packaging/fedora/safe_ips.conf');
  const [query, setQuery] = useState('');
  const [copied, setCopied] = useState(false);
  const [downloadState, setDownloadState] = useState<string | null>(null);

  const filteredFiles = useMemo(() => {
    const q = query.trim().toLowerCase();
    if (!q) return sourceFiles;
    return sourceFiles.filter(
      (f) =>
        f.path.toLowerCase().includes(q) ||
        f.layer.toLowerCase().includes(q) ||
        f.summary.toLowerCase().includes(q),
    );
  }, [query, sourceFiles]);

  const activeFile = sourceFiles.find((f) => f.path === selectedPath) ?? sourceFiles[0];

  const handleCopy = async () => {
    try {
      await navigator.clipboard.writeText(activeFile.content);
      setCopied(true);
      setTimeout(() => setCopied(false), 1800);
    } catch {
      setCopied(false);
    }
  };

  const handleDownloadBundle = async () => {
    setDownloadState('Packaging...');
    try {
      const filename = await downloadSourceTarGz(sourceFiles);
      setDownloadState(`Downloaded ${filename}`);
      setTimeout(() => setDownloadState(null), 3000);
    } catch {
      setDownloadState('Export failed');
      setTimeout(() => setDownloadState(null), 2500);
    }
  };

  const lineCount = activeFile.content.split('\n').length;

  return (
    <div className="min-h-full bg-[#F5F7FA] dark:bg-[#0D1016] text-slate-900 dark:text-slate-100 flex flex-col">
      <div className="max-w-6xl w-full mx-auto px-8 py-8 space-y-6 flex-1 flex flex-col">
        <div className="flex flex-wrap items-end justify-between gap-4">
          <div className="space-y-1.5">
            <p className="text-xs font-mono text-slate-500 dark:text-slate-400">
              geckgo://source · {sourceFiles.length} native files · live-synced with your Safe IP list
            </p>
            <h1 className="text-2xl font-bold tracking-tight">Native Fedora 44–45 Source Bundle</h1>
          </div>
          <div className="flex items-center gap-3">
            {downloadState && (
              <span className="text-xs text-emerald-700 dark:text-emerald-400 font-medium">{downloadState}</span>
            )}
            <button
              type="button"
              onClick={handleDownloadBundle}
              className="px-4 py-2 rounded-lg bg-[#2F6FEB] hover:bg-[#255BD1] text-white text-xs font-semibold inline-flex items-center gap-2 transition-colors whitespace-nowrap shrink-0 cursor-pointer"
            >
              <Download className="w-3.5 h-3.5" />
              <span>Download .tar.gz Bundle</span>
            </button>
          </div>
        </div>

        <div className="grid grid-cols-1 lg:grid-cols-12 gap-5 flex-1 min-h-[520px]">
          <aside className="lg:col-span-4 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] flex flex-col overflow-hidden">
            <div className="p-3 border-b border-slate-200 dark:border-[#222938]">
              <div className="flex items-center gap-2 px-2.5 h-8 rounded-lg bg-[#F5F7FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F]">
                <Search className="w-3.5 h-3.5 text-slate-400 shrink-0" />
                <input
                  type="text"
                  value={query}
                  onChange={(e) => setQuery(e.target.value)}
                  placeholder="Filter source files..."
                  className="flex-1 bg-transparent text-xs text-slate-900 dark:text-slate-100 placeholder:text-slate-400 focus:outline-none"
                />
              </div>
            </div>

            <div className="divide-y divide-slate-200/60 dark:divide-[#1E2534] overflow-y-auto flex-1">
              {filteredFiles.map((file) => {
                const isSelected = file.path === activeFile.path;
                return (
                  <button
                    key={file.path}
                    type="button"
                    onClick={() => setSelectedPath(file.path)}
                    className={`w-full text-left px-4 py-3 transition-colors cursor-pointer ${
                      isSelected
                        ? 'bg-[#2F6FEB]/10 dark:bg-[#2F6FEB]/15 text-[#2F6FEB] dark:text-[#60A5FA]'
                        : 'hover:bg-slate-50 dark:hover:bg-[#19202D] text-slate-800 dark:text-slate-200'
                    }`}
                  >
                    <div className="flex items-center gap-2">
                      <FileCode2 className="w-3.5 h-3.5 shrink-0 opacity-75" />
                      <span className="text-xs font-mono font-medium truncate">{file.path}</span>
                    </div>
                    <p className="text-xs text-slate-500 dark:text-slate-400 mt-1 truncate">{file.layer}</p>
                  </button>
                );
              })}
              {filteredFiles.length === 0 && (
                <div className="p-6 text-center text-xs text-slate-500 dark:text-slate-400">
                  No files match &ldquo;{query}&rdquo;.
                </div>
              )}
            </div>
          </aside>

          <div className="lg:col-span-8 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] flex flex-col overflow-hidden">
            <div className="flex flex-wrap items-center justify-between gap-3 px-4 py-3 border-b border-slate-200 dark:border-[#222938]">
              <div className="min-w-0">
                <p className="text-xs font-mono font-semibold text-slate-900 dark:text-slate-100 truncate">
                  {activeFile.path}
                </p>
                <p className="text-xs text-slate-500 dark:text-slate-400 mt-0.5">
                  {activeFile.layer} · {lineCount} lines
                </p>
              </div>
              <button
                type="button"
                onClick={handleCopy}
                className="px-3 py-1.5 rounded-lg border border-slate-200 dark:border-[#2A3346] hover:bg-slate-100 dark:hover:bg-[#1C2332] text-xs font-medium text-slate-700 dark:text-slate-200 inline-flex items-center gap-1.5 transition-colors whitespace-nowrap shrink-0 cursor-pointer"
              >
                {copied ? <Check className="w-3.5 h-3.5 text-emerald-600 dark:text-emerald-400" /> : <Copy className="w-3.5 h-3.5" />}
                <span>{copied ? 'Copied' : 'Copy File'}</span>
              </button>
            </div>

            <div className="px-4 py-2.5 bg-[#F8FAFC] dark:bg-[#10151F] border-b border-slate-200/70 dark:border-[#1E2534] text-xs text-slate-600 dark:text-slate-400">
              {activeFile.summary}
            </div>

            <div className="flex-1 overflow-auto bg-[#FAFBFC] dark:bg-[#0B0E14] p-4">
              <pre className="text-xs font-mono leading-relaxed text-slate-800 dark:text-slate-200 whitespace-pre">
                <code>{activeFile.content}</code>
              </pre>
            </div>
          </div>
        </div>
      </div>
    </div>
  );
};
