import React, { useState } from 'react';
import { BookOpen, Download, FileCode2, FileText } from 'lucide-react';
import { LICENSE_CONTENT, OVERVIEW_HTML_CONTENT, README_MD_CONTENT } from '../../data/projectDocs';

function downloadDocFile(filename: string, content: string, mimeType: string) {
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

interface OverviewDocsPageProps {
  onNavigate: (url: string) => void;
}

export const OverviewDocsPage: React.FC<OverviewDocsPageProps> = ({ onNavigate }) => {
  const [notice, setNotice] = useState<string | null>(null);

  const triggerDownload = (filename: string, content: string, mimeType: string) => {
    downloadDocFile(filename, content, mimeType);
    setNotice(`Downloaded ${filename}`);
    setTimeout(() => setNotice(null), 2600);
  };

  return (
    <div className="h-full flex flex-col bg-[#F5F7FA] dark:bg-[#0D1016] text-slate-900 dark:text-slate-100">
      <div className="px-6 py-3 bg-white dark:bg-[#141923] border-b border-slate-200 dark:border-[#222938] flex flex-wrap items-center justify-between gap-3 shrink-0">
        <div className="flex items-center gap-2.5 min-w-0">
          <BookOpen className="w-4 h-4 text-[#2F6FEB] shrink-0" />
          <span className="text-xs font-mono text-slate-500 dark:text-slate-400 truncate">
            geckgo://overview · geckgo-overview.html · README.md · LICENSE
          </span>
          {notice && (
            <span className="text-xs font-medium text-emerald-700 dark:text-emerald-400 whitespace-nowrap">
              {notice}
            </span>
          )}
        </div>

        <div className="flex flex-wrap items-center gap-2">
          <button
            type="button"
            onClick={() => triggerDownload('README.md', README_MD_CONTENT, 'text/markdown;charset=utf-8')}
            className="px-3 py-1.5 rounded-lg border border-slate-200 dark:border-[#2A3346] hover:bg-slate-100 dark:hover:bg-[#1C2332] text-xs font-medium text-slate-700 dark:text-slate-200 inline-flex items-center gap-1.5 transition-colors whitespace-nowrap cursor-pointer"
          >
            <FileText className="w-3.5 h-3.5" />
            <span>README.md</span>
          </button>
          <button
            type="button"
            onClick={() => triggerDownload('LICENSE', LICENSE_CONTENT, 'text/plain;charset=utf-8')}
            className="px-3 py-1.5 rounded-lg border border-slate-200 dark:border-[#2A3346] hover:bg-slate-100 dark:hover:bg-[#1C2332] text-xs font-medium text-slate-700 dark:text-slate-200 inline-flex items-center gap-1.5 transition-colors whitespace-nowrap cursor-pointer"
          >
            <FileText className="w-3.5 h-3.5" />
            <span>LICENSE</span>
          </button>
          <button
            type="button"
            onClick={() => triggerDownload('geckgo-overview.html', OVERVIEW_HTML_CONTENT, 'text/html;charset=utf-8')}
            className="px-3 py-1.5 rounded-lg bg-[#2F6FEB] hover:bg-[#255BD1] text-white text-xs font-semibold inline-flex items-center gap-1.5 transition-colors whitespace-nowrap cursor-pointer"
          >
            <Download className="w-3.5 h-3.5" />
            <span>Download .html</span>
          </button>
          <button
            type="button"
            onClick={() => onNavigate('geckgo://source')}
            className="px-3 py-1.5 rounded-lg border border-slate-200 dark:border-[#2A3346] hover:bg-slate-100 dark:hover:bg-[#1C2332] text-xs font-medium text-slate-700 dark:text-slate-200 inline-flex items-center gap-1.5 transition-colors whitespace-nowrap cursor-pointer"
          >
            <FileCode2 className="w-3.5 h-3.5" />
            <span>Source Bundle</span>
          </button>
        </div>
      </div>

      <iframe
        title="GeckGo Standalone HTML Overview"
        src="/geckgo-overview.html"
        className="w-full flex-1 border-0 bg-[#0D1016]"
      />
    </div>
  );
};
