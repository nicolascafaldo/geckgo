import React, { useEffect, useMemo, useRef, useState } from 'react';
import {
  ArrowLeft,
  ArrowRight,
  Bookmark,
  Columns2,
  Home,
  Lock,
  Monitor,
  Moon,
  Pin,
  Plus,
  RotateCw,
  Settings,
  ShieldAlert,
  ShieldCheck,
  Sun,
  X,
} from 'lucide-react';
import { usePWAInstall } from '../hooks/usePWAInstall';
import { BookmarkItem, BrowserTab, TabLayoutMode, ThemeMode } from '../types/browser';
import { GeckGoLogo } from './GeckGoLogo';

interface BrowserChromeProps {
  tabs: BrowserTab[];
  activeTab: BrowserTab;
  bookmarks: BookmarkItem[];
  tabLayout: TabLayoutMode;
  theme: ThemeMode;
  strictSafeIpOnly: boolean;
  onSelectTab: (id: string) => void;
  onNewTab: (url?: string) => void;
  onCloseTab: (id: string) => void;
  onTogglePinTab: (id: string) => void;
  onNavigate: (input: string) => void;
  onBack: () => void;
  onForward: () => void;
  onReload: () => void;
  onSaveBookmark: (bookmark: Omit<BookmarkItem, 'id'>, editId?: string) => void;
  onDeleteBookmark: (id: string) => void;
  onToggleTabLayout: () => void;
  onToggleTheme: () => void;
  addressInputRef: React.RefObject<HTMLInputElement | null>;
}

export const BrowserChrome: React.FC<BrowserChromeProps> = ({
  tabs,
  activeTab,
  bookmarks,
  tabLayout,
  theme,
  strictSafeIpOnly,
  onSelectTab,
  onNewTab,
  onCloseTab,
  onTogglePinTab,
  onNavigate,
  onBack,
  onForward,
  onReload,
  onSaveBookmark,
  onDeleteBookmark,
  onToggleTabLayout,
  onToggleTheme,
  addressInputRef,
}) => {
  const [urlDraft, setUrlDraft] = useState(activeTab.url);
  const [isFocused, setIsFocused] = useState(false);
  const { isInstallable, isInstalled, install } = usePWAInstall();

  // Inline Custom Bookmark Popover state
  const [bookmarkPopoverOpen, setBookmarkPopoverOpen] = useState(false);
  const [bmName, setBmName] = useState('');
  const [bmFolder, setBmFolder] = useState('Infrastructure');
  const [bmNote, setBmNote] = useState('');
  const [bmShowInBar, setBmShowInBar] = useState(true);
  const popoverRef = useRef<HTMLDivElement>(null);

  useEffect(() => {
    if (!isFocused) {
      setUrlDraft(activeTab.url);
    }
  }, [activeTab.id, activeTab.url, isFocused]);

  // Close bookmark popover on outside click or Escape
  useEffect(() => {
    if (!bookmarkPopoverOpen) return;
    const handleClickOutside = (e: MouseEvent) => {
      if (popoverRef.current && !popoverRef.current.contains(e.target as Node)) {
        setBookmarkPopoverOpen(false);
      }
    };
    const handleEsc = (e: KeyboardEvent) => {
      if (e.key === 'Escape') setBookmarkPopoverOpen(false);
    };
    document.addEventListener('mousedown', handleClickOutside);
    document.addEventListener('keydown', handleEsc);
    return () => {
      document.removeEventListener('mousedown', handleClickOutside);
      document.removeEventListener('keydown', handleEsc);
    };
  }, [bookmarkPopoverOpen]);

  const canGoBack = activeTab.historyIndex > 0;
  const canGoForward = activeTab.historyIndex < activeTab.history.length - 1;
  const existingBookmark = useMemo(
    () => bookmarks.find((b) => b.url === activeTab.url) ?? null,
    [bookmarks, activeTab.url],
  );
  const existingFolders = useMemo(
    () => Array.from(new Set(bookmarks.map((b) => b.folder || 'General'))).sort(),
    [bookmarks],
  );
  const barBookmarks = useMemo(() => bookmarks.filter((b) => b.showInBar), [bookmarks]);
  const verdict = activeTab.lastVerdict;

  const handleOpenBookmarkPopover = () => {
    if (!verdict.allowed && verdict.scope === 'wan-blocked') return;
    if (existingBookmark) {
      setBmName(existingBookmark.title);
      setBmFolder(existingBookmark.folder);
      setBmNote(existingBookmark.note);
      setBmShowInBar(existingBookmark.showInBar);
    } else {
      setBmName(activeTab.title);
      setBmFolder(activeTab.url.startsWith('geckgo://') ? 'GeckGo Core' : 'Infrastructure');
      setBmNote('');
      setBmShowInBar(true);
    }
    setBookmarkPopoverOpen((open) => !open);
  };

  const handleSaveBookmarkFromPopover = (e: React.FormEvent) => {
    e.preventDefault();
    const trimmedName = bmName.trim();
    if (!trimmedName) return;
    onSaveBookmark(
      {
        title: trimmedName,
        url: activeTab.url,
        folder: bmFolder.trim() || 'General',
        note: bmNote.trim(),
        showInBar: bmShowInBar,
      },
      existingBookmark?.id,
    );
    setBookmarkPopoverOpen(false);
  };

  const handleSubmitUrl = (e: React.FormEvent) => {
    e.preventDefault();
    onNavigate(urlDraft);
    addressInputRef.current?.blur();
  };

  const renderScopeIndicator = () => {
    if (!verdict.allowed) {
      return (
        <button
          type="button"
          onClick={() => onNavigate('geckgo://network')}
          className="flex items-center gap-1.5 text-xs font-medium text-red-600 dark:text-red-400 hover:underline whitespace-nowrap shrink-0 cursor-pointer"
          title="Inspect Safe IP & LAN Guard policy"
        >
          <ShieldAlert className="w-3.5 h-3.5 shrink-0" />
          <span>{verdict.scope === 'untrusted-lan' ? 'Untrusted LAN' : 'WAN Blocked'}</span>
        </button>
      );
    }
    if (verdict.scope === 'internal') {
      return (
        <button
          type="button"
          onClick={() => onNavigate('geckgo://gecko')}
          className="flex items-center gap-1.5 text-xs font-medium text-[#2F6FEB] dark:text-[#60A5FA] hover:underline whitespace-nowrap shrink-0 cursor-pointer"
          title="Built-in GeckGo internal interface"
        >
          <Lock className="w-3.5 h-3.5 shrink-0" />
          <span>GeckGo</span>
        </button>
      );
    }
    return (
      <button
        type="button"
        onClick={() => onNavigate('geckgo://network')}
        className="flex items-center gap-1.5 text-xs font-medium text-emerald-700 dark:text-emerald-400 hover:underline whitespace-nowrap shrink-0 cursor-pointer"
        title={`Verified: ${verdict.matchedRule}`}
      >
        <ShieldCheck className="w-3.5 h-3.5 shrink-0" />
        <span>{strictSafeIpOnly ? 'Safe IP' : 'LAN Verified'}</span>
      </button>
    );
  };

  return (
    <header className="w-full select-none bg-[#EAEFF5] dark:bg-[#131720] border-b border-slate-200 dark:border-[#222938] relative z-30">
      {/* Row 1: Wayland CSD Titlebar & Horizontal Tab Strip */}
      <div className="flex items-center justify-between gap-4 px-3 h-10 border-b border-slate-200/80 dark:border-[#1E2432]">
        <div className="flex items-center gap-3 min-w-0 flex-1">
          <button
            type="button"
            onClick={() => onNavigate('geckgo://home')}
            className="flex items-center gap-2 pr-2 text-sm font-bold tracking-tight text-slate-900 dark:text-slate-100 whitespace-nowrap shrink-0 cursor-pointer"
            title="GeckGo Home"
          >
            <GeckGoLogo size="sm" />
            <span>GeckGo</span>
          </button>

          {tabLayout === 'horizontal' ? (
            <div className="flex items-center gap-1 min-w-0 flex-1 overflow-x-auto no-scrollbar">
              {tabs.map((tab) => {
                const isActive = tab.id === activeTab.id;
                return (
                  <div
                    key={tab.id}
                    role="tab"
                    aria-selected={isActive}
                    onClick={() => onSelectTab(tab.id)}
                    className={`group flex items-center gap-2 h-8 px-3 rounded-t-md text-xs font-medium cursor-pointer transition-colors shrink-0 ${
                      tab.pinned ? 'max-w-[120px]' : 'max-w-[220px] min-w-[128px]'
                    } ${
                      isActive
                        ? 'bg-white dark:bg-[#1B212E] text-slate-900 dark:text-slate-100 border border-b-0 border-slate-200 dark:border-[#293244]'
                        : 'text-slate-600 dark:text-slate-400 hover:bg-slate-200/70 dark:hover:bg-[#1B212E]/60 hover:text-slate-900 dark:hover:text-slate-200'
                    }`}
                  >
                    {tab.pinned && <Pin className="w-3 h-3 text-[#2F6FEB] shrink-0" />}
                    <span className="truncate flex-1">{tab.title}</span>
                    <button
                      type="button"
                      onClick={(e) => {
                        e.stopPropagation();
                        onTogglePinTab(tab.id);
                      }}
                      className="opacity-0 group-hover:opacity-100 p-0.5 rounded hover:bg-slate-300/60 dark:hover:bg-slate-700/60 text-slate-500 dark:text-slate-400 transition-opacity cursor-pointer"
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
                        className="p-0.5 rounded hover:bg-slate-300/70 dark:hover:bg-slate-700/70 text-slate-500 dark:text-slate-400 cursor-pointer"
                        title="Close tab"
                        aria-label={`Close ${tab.title}`}
                      >
                        <X className="w-3 h-3" />
                      </button>
                    )}
                  </div>
                );
              })}

              <button
                type="button"
                onClick={() => onNewTab('geckgo://home')}
                className="flex items-center justify-center w-7 h-7 rounded-md text-slate-600 dark:text-slate-400 hover:bg-slate-200/80 dark:hover:bg-[#1E2534] hover:text-slate-900 dark:hover:text-slate-100 transition-colors shrink-0 cursor-pointer"
                title="New tab"
                aria-label="New tab"
              >
                <Plus className="w-4 h-4" />
              </button>
            </div>
          ) : (
            <div className="flex items-center gap-2 text-xs text-slate-500 dark:text-slate-400 truncate">
              <span className="truncate font-medium text-slate-800 dark:text-slate-200">{activeTab.title}</span>
              <span aria-hidden="true">·</span>
              <span className="whitespace-nowrap">Wayland CSD</span>
            </div>
          )}
        </div>

        <div className="flex items-center gap-1.5 shrink-0">
          <button
            type="button"
            onClick={() => {
              if (isInstallable && !isInstalled) {
                void install();
              } else {
                onNavigate('geckgo://desktop');
              }
            }}
            className="flex items-center gap-1.5 px-2.5 py-1 rounded-md text-xs font-medium text-slate-600 dark:text-slate-300 hover:bg-slate-200/80 dark:hover:bg-[#1E2534] transition-colors whitespace-nowrap shrink-0 cursor-pointer"
            title={isInstallable && !isInstalled ? 'Install GeckGo Desktop App' : 'Open Desktop App & Fedora Launcher'}
          >
            <Monitor className="w-3.5 h-3.5 shrink-0" />
            <span>{isInstallable && !isInstalled ? 'Install App' : 'Desktop App'}</span>
          </button>

          <button
            type="button"
            onClick={onToggleTabLayout}
            className="flex items-center gap-1.5 px-2.5 py-1 rounded-md text-xs font-medium text-slate-600 dark:text-slate-300 hover:bg-slate-200/80 dark:hover:bg-[#1E2534] transition-colors whitespace-nowrap shrink-0 cursor-pointer"
            title="Switch between horizontal tabs and vertical tab rail"
          >
            <Columns2 className="w-3.5 h-3.5 shrink-0" />
            <span>{tabLayout === 'horizontal' ? 'Vertical Tabs' : 'Top Tabs'}</span>
          </button>

          <button
            type="button"
            onClick={onToggleTheme}
            className="flex items-center justify-center w-7 h-7 rounded-md text-slate-600 dark:text-slate-300 hover:bg-slate-200/80 dark:hover:bg-[#1E2534] transition-colors cursor-pointer"
            title={theme === 'dark' ? 'Switch to Light Wayland theme' : 'Switch to Dark Wayland theme'}
            aria-label="Toggle color theme"
          >
            {theme === 'dark' ? <Sun className="w-3.5 h-3.5" /> : <Moon className="w-3.5 h-3.5" />}
          </button>

          <button
            type="button"
            onClick={() => onNavigate('geckgo://settings')}
            className="flex items-center justify-center w-7 h-7 rounded-md text-slate-600 dark:text-slate-300 hover:bg-slate-200/80 dark:hover:bg-[#1E2534] transition-colors cursor-pointer"
            title="GeckGo Settings"
            aria-label="Open GeckGo settings"
          >
            <Settings className="w-3.5 h-3.5" />
          </button>
        </div>
      </div>

      {/* Row 2: Navigation & Custom LAN-Enforced Omnibar */}
      <div className="flex items-center gap-2 px-3 py-2 bg-white dark:bg-[#171C27]">
        <div className="flex items-center gap-0.5 shrink-0">
          <button
            type="button"
            disabled={!canGoBack}
            onClick={onBack}
            className="flex items-center justify-center w-8 h-8 rounded-md text-slate-700 dark:text-slate-300 hover:bg-slate-100 dark:hover:bg-[#232A3A] disabled:opacity-35 disabled:pointer-events-none transition-colors cursor-pointer"
            title="Back (Alt+Left)"
            aria-label="Back"
          >
            <ArrowLeft className="w-4 h-4" />
          </button>
          <button
            type="button"
            disabled={!canGoForward}
            onClick={onForward}
            className="flex items-center justify-center w-8 h-8 rounded-md text-slate-700 dark:text-slate-300 hover:bg-slate-100 dark:hover:bg-[#232A3A] disabled:opacity-35 disabled:pointer-events-none transition-colors cursor-pointer"
            title="Forward (Alt+Right)"
            aria-label="Forward"
          >
            <ArrowRight className="w-4 h-4" />
          </button>
          <button
            type="button"
            onClick={onReload}
            className="flex items-center justify-center w-8 h-8 rounded-md text-slate-700 dark:text-slate-300 hover:bg-slate-100 dark:hover:bg-[#232A3A] transition-colors cursor-pointer"
            title="Reload page"
            aria-label="Reload page"
          >
            <RotateCw className={`w-3.5 h-3.5 ${activeTab.isLoading ? 'animate-spin' : ''}`} />
          </button>
          <button
            type="button"
            onClick={() => onNavigate('geckgo://home')}
            className="flex items-center justify-center w-8 h-8 rounded-md text-slate-700 dark:text-slate-300 hover:bg-slate-100 dark:hover:bg-[#232A3A] transition-colors cursor-pointer"
            title="GeckGo Start Page"
            aria-label="Home"
          >
            <Home className="w-4 h-4" />
          </button>
        </div>

        {/* Custom Omnibar + Inline Bookmark Editor Popover */}
        <div className="relative flex-1 min-w-0" ref={popoverRef}>
          <form
            onSubmit={handleSubmitUrl}
            className={`flex items-center gap-2.5 w-full h-9 px-3 rounded-lg border transition-colors ${
              isFocused
                ? 'bg-white dark:bg-[#0F131B] border-[#2F6FEB] ring-2 ring-[#2F6FEB]/20'
                : 'bg-[#F3F6FA] dark:bg-[#0F131B] border-slate-200 dark:border-[#262E3F] hover:border-slate-300 dark:hover:border-[#343F56]'
            }`}
          >
            {renderScopeIndicator()}
            <span className="text-slate-300 dark:text-slate-700" aria-hidden="true">
              /
            </span>
            <input
              ref={addressInputRef}
              type="text"
              value={urlDraft}
              onChange={(e) => setUrlDraft(e.target.value)}
              onFocus={(e) => {
                setIsFocused(true);
                e.currentTarget.select();
              }}
              onBlur={() => setIsFocused(false)}
              placeholder="Enter approved Safe IP (192.168.1.1), *.local host, or geckgo:// page..."
              aria-label="Local network address bar"
              className="flex-1 min-w-0 bg-transparent text-xs font-mono text-slate-900 dark:text-slate-100 placeholder:text-slate-400 dark:placeholder:text-slate-500 focus:outline-none"
              spellCheck={false}
            />
            <button
              type="button"
              onClick={handleOpenBookmarkPopover}
              disabled={!verdict.allowed && verdict.scope === 'wan-blocked'}
              className={`flex items-center justify-center w-6 h-6 rounded hover:bg-slate-200/70 dark:hover:bg-[#1E2534] disabled:opacity-30 transition-colors cursor-pointer ${
                existingBookmark ? 'text-[#2F6FEB]' : 'text-slate-400 dark:text-slate-500'
              }`}
              title={existingBookmark ? 'Edit custom bookmark name or remove' : 'Bookmark this page with a custom name'}
              aria-label={existingBookmark ? 'Edit bookmark' : 'Add bookmark'}
            >
              <Bookmark className="w-3.5 h-3.5" fill={existingBookmark ? 'currentColor' : 'none'} />
            </button>
          </form>

          {/* Anchored Custom Bookmark Editor Popover */}
          {bookmarkPopoverOpen && (
            <form
              onSubmit={handleSaveBookmarkFromPopover}
              className="absolute right-0 top-11 w-80 p-4 rounded-xl bg-white dark:bg-[#161C28] border border-slate-200 dark:border-[#2A3347] shadow-lg space-y-3 z-50"
            >
              <div className="flex items-center justify-between">
                <span className="text-xs font-semibold text-slate-900 dark:text-slate-100">
                  {existingBookmark ? 'Edit Custom Bookmark' : 'Save Custom Bookmark'}
                </span>
                <button
                  type="button"
                  onClick={() => setBookmarkPopoverOpen(false)}
                  className="p-1 rounded hover:bg-slate-100 dark:hover:bg-[#222A3B] text-slate-400 cursor-pointer"
                  aria-label="Close bookmark editor"
                >
                  <X className="w-3.5 h-3.5" />
                </button>
              </div>

              <div className="space-y-1">
                <label className="text-[11px] font-medium text-slate-500 dark:text-slate-400">Custom Name</label>
                <input
                  type="text"
                  autoFocus
                  value={bmName}
                  onChange={(e) => setBmName(e.target.value)}
                  placeholder="Enter custom bookmark name..."
                  className="w-full h-8 px-2.5 rounded-md bg-[#F5F7FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F] text-xs text-slate-900 dark:text-slate-100 focus:outline-none focus:border-[#2F6FEB]"
                />
              </div>

              <div className="space-y-1">
                <label className="text-[11px] font-medium text-slate-500 dark:text-slate-400">Folder</label>
                <input
                  type="text"
                  list="chrome-bookmark-folders"
                  value={bmFolder}
                  onChange={(e) => setBmFolder(e.target.value)}
                  placeholder="Infrastructure"
                  className="w-full h-8 px-2.5 rounded-md bg-[#F5F7FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F] text-xs text-slate-900 dark:text-slate-100 focus:outline-none focus:border-[#2F6FEB]"
                />
                <datalist id="chrome-bookmark-folders">
                  {existingFolders.map((f) => (
                    <option key={f} value={f} />
                  ))}
                </datalist>
              </div>

              <div className="space-y-1">
                <label className="text-[11px] font-medium text-slate-500 dark:text-slate-400">Note (Optional)</label>
                <input
                  type="text"
                  value={bmNote}
                  onChange={(e) => setBmNote(e.target.value)}
                  placeholder="Port, VLAN, or quick note..."
                  className="w-full h-8 px-2.5 rounded-md bg-[#F5F7FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F] text-xs text-slate-900 dark:text-slate-100 focus:outline-none focus:border-[#2F6FEB]"
                />
              </div>

              <label className="flex items-center gap-2 text-xs text-slate-600 dark:text-slate-300 cursor-pointer">
                <input
                  type="checkbox"
                  checked={bmShowInBar}
                  onChange={(e) => setBmShowInBar(e.target.checked)}
                  className="rounded accent-[#2F6FEB]"
                />
                <span>Show on Bookmarks Bar</span>
              </label>

              <div className="flex items-center justify-between pt-2 border-t border-slate-200 dark:border-[#222938]">
                {existingBookmark ? (
                  <button
                    type="button"
                    onClick={() => {
                      onDeleteBookmark(existingBookmark.id);
                      setBookmarkPopoverOpen(false);
                    }}
                    className="text-xs font-medium text-red-600 dark:text-red-400 hover:underline cursor-pointer"
                  >
                    Remove
                  </button>
                ) : (
                  <button
                    type="button"
                    onClick={() => {
                      setBookmarkPopoverOpen(false);
                      onNavigate('geckgo://bookmarks');
                    }}
                    className="text-xs text-slate-500 dark:text-slate-400 hover:underline cursor-pointer"
                  >
                    Manage All
                  </button>
                )}

                <button
                  type="submit"
                  className="px-3.5 py-1.5 rounded-md bg-[#2F6FEB] hover:bg-[#255BD1] text-white text-xs font-semibold transition-colors cursor-pointer"
                >
                  {existingBookmark ? 'Update' : 'Save Bookmark'}
                </button>
              </div>
            </form>
          )}
        </div>

        {/* Primary Action: Safe IP Policy */}
        <button
          type="button"
          onClick={() => onNavigate('geckgo://network')}
          className="px-3.5 py-2 rounded-lg text-xs font-semibold bg-[#2F6FEB] hover:bg-[#255BD1] text-white transition-colors whitespace-nowrap shrink-0 cursor-pointer"
        >
          Safe IPs
        </button>
      </div>

      {/* Row 3: Compact Custom LAN Bookmarks Bar */}
      <nav
        aria-label="Local network bookmarks"
        className="flex items-center justify-between gap-4 px-4 h-8 bg-[#F8FAFC] dark:bg-[#141923] border-t border-slate-200/70 dark:border-[#1E2432]"
      >
        <div className="flex items-center gap-5 overflow-x-auto no-scrollbar min-w-0">
          {barBookmarks.map((bm) => {
            const isCurrent = activeTab.url === bm.url;
            return (
              <button
                key={bm.id}
                type="button"
                onClick={() => onNavigate(bm.url)}
                className={`text-xs transition-colors whitespace-nowrap shrink-0 cursor-pointer ${
                  isCurrent
                    ? 'font-semibold text-[#2F6FEB] dark:text-[#60A5FA]'
                    : 'font-medium text-slate-600 dark:text-slate-400 hover:text-slate-900 dark:hover:text-slate-100'
                }`}
                title={`${bm.title} · ${bm.folder} (${bm.url})`}
              >
                {bm.title}
              </button>
            );
          })}
        </div>

        <button
          type="button"
          onClick={() => onNavigate('geckgo://bookmarks')}
          className="text-xs font-medium text-slate-500 dark:text-slate-400 hover:text-slate-900 dark:hover:text-slate-100 whitespace-nowrap shrink-0 cursor-pointer"
        >
          Manage Bookmarks
        </button>
      </nav>
    </header>
  );
};
