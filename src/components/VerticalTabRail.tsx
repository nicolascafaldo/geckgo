import React from 'react';
import { Pin, Plus, ShieldAlert, X } from 'lucide-react';
import { BrowserTab } from '../types/browser';

interface VerticalTabRailProps {
  tabs: BrowserTab[];
  activeTabId: string;
  onSelectTab: (id: string) => void;
  onNewTab: (url?: string) => void;
  onCloseTab: (id: string) => void;
  onTogglePinTab: (id: string) => void;
}

export const VerticalTabRail: React.FC<VerticalTabRailProps> = ({
  tabs,
  activeTabId,
  onSelectTab,
  onNewTab,
  onCloseTab,
  onTogglePinTab,
}) => {
  return (
    <aside
      aria-label="Vertical tab strip"
      className="w-60 shrink-0 h-full bg-[#EEF2F7] dark:bg-[#11151E] border-r border-slate-200 dark:border-[#222938] flex flex-col select-none"
    >
      <div className="flex items-center justify-between px-3.5 py-2.5 border-b border-slate-200/80 dark:border-[#1E2534]">
        <span className="text-xs font-semibold text-slate-700 dark:text-slate-300">
          Open Tabs ({tabs.length})
        </span>
        <button
          type="button"
          onClick={() => onNewTab('geckgo://home')}
          className="inline-flex items-center gap-1 px-2 py-1 rounded-md text-xs font-medium text-slate-700 dark:text-slate-300 hover:bg-slate-200/80 dark:hover:bg-[#1C2332] transition-colors cursor-pointer"
          title="New tab"
        >
          <Plus className="w-3.5 h-3.5" />
          <span>New</span>
        </button>
      </div>

      <div className="flex-1 overflow-y-auto p-2 space-y-1">
        {tabs.map((tab) => {
          const isActive = tab.id === activeTabId;
          return (
            <div
              key={tab.id}
              role="tab"
              aria-selected={isActive}
              onClick={() => onSelectTab(tab.id)}
              className={`group flex items-center gap-2 px-2.5 py-2 rounded-lg text-xs cursor-pointer transition-colors ${
                isActive
                  ? 'bg-white dark:bg-[#1B2230] text-slate-900 dark:text-slate-100 border border-slate-200 dark:border-[#2A3347]'
                  : 'text-slate-600 dark:text-slate-400 hover:bg-slate-200/60 dark:hover:bg-[#181E2B] border border-transparent'
              }`}
            >
              {tab.pinned && <Pin className="w-3 h-3 text-[#2F6FEB] shrink-0" />}
              {!tab.lastVerdict.allowed && <ShieldAlert className="w-3.5 h-3.5 text-red-500 shrink-0" />}
              <div className="flex-1 min-w-0">
                <p className="font-medium truncate">{tab.title}</p>
                <p className="text-[11px] font-mono text-slate-400 dark:text-slate-500 truncate">{tab.url}</p>
              </div>
              <button
                type="button"
                onClick={(e) => {
                  e.stopPropagation();
                  onTogglePinTab(tab.id);
                }}
                className="opacity-0 group-hover:opacity-100 p-1 rounded hover:bg-slate-200 dark:hover:bg-slate-700 text-slate-500 transition-opacity cursor-pointer"
                title={tab.pinned ? 'Unpin tab' : 'Pin tab'}
                aria-label={tab.pinned ? 'Unpin tab' : 'Pin tab'}
              >
                <Pin className="w-3 h-3" />
              </button>
              {!tab.pinned && (
                <button
                  type="button"
                  onClick={(e) => {
                    e.stopPropagation();
                    onCloseTab(tab.id);
                  }}
                  className="p-1 rounded hover:bg-slate-200 dark:hover:bg-slate-700 text-slate-500 cursor-pointer"
                  title="Close tab"
                  aria-label={`Close ${tab.title}`}
                >
                  <X className="w-3 h-3" />
                </button>
              )}
            </div>
          );
        })}
      </div>
    </aside>
  );
};
