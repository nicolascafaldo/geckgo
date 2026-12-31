import { useCallback, useEffect, useRef, useState } from 'react';
import { BrowserChrome } from './components/BrowserChrome';
import { VerticalTabRail } from './components/VerticalTabRail';
import { BlockedPage } from './components/pages/BlockedPage';
import { BookmarksPage } from './components/pages/BookmarksPage';
import { DesktopAppPage } from './components/pages/DesktopAppPage';
import { GeckoArchitecturePage } from './components/pages/GeckoArchitecturePage';
import { HomePage } from './components/pages/HomePage';
import { LocalServiceView } from './components/pages/LocalServicesPages';
import { NetworkPolicyPage } from './components/pages/NetworkPolicyPage';
import { OverviewDocsPage } from './components/pages/OverviewDocsPage';
import { SettingsPage } from './components/pages/SettingsPage';
import { SourceCodePage } from './components/pages/SourceCodePage';
import { DEFAULT_LAN_POLICY, derivePageTitle, evaluateLanPolicy } from './engine/lanGuard';
import {
  BookmarkItem,
  BrowserTab,
  LanPolicyConfig,
  SafeTargetEntry,
  TabLayoutMode,
  ThemeMode,
} from './types/browser';

const STORAGE_KEYS = {
  policy: 'geckgo.policy.v2',
  theme: 'geckgo.theme.v1',
  layout: 'geckgo.tabLayout.v1',
  bookmarks: 'geckgo.bookmarks.v2',
};

const DEFAULT_BOOKMARKS: BookmarkItem[] = [
  {
    id: 'bm-home',
    title: 'LAN Start',
    url: 'geckgo://home',
    folder: 'GeckGo Core',
    note: 'Local service launcher',
    showInBar: true,
  },
  {
    id: 'bm-net',
    title: 'Safe IPs',
    url: 'geckgo://network',
    folder: 'GeckGo Core',
    note: 'Default-deny Safe IP allowlist',
    showInBar: true,
  },
  {
    id: 'bm-gecko',
    title: 'Gecko Stack',
    url: 'geckgo://gecko',
    folder: 'GeckGo Core',
    note: 'Engine & Fedora Wayland architecture',
    showInBar: true,
  },
  {
    id: 'bm-desktop',
    title: 'Desktop App',
    url: 'geckgo://desktop',
    folder: 'GeckGo Core',
    note: 'Standalone desktop launcher & Gecko icon',
    showInBar: true,
  },
  {
    id: 'bm-src',
    title: 'Fedora Source',
    url: 'geckgo://source',
    folder: 'GeckGo Core',
    note: 'Live-synced native C++23 & nftables bundle',
    showInBar: true,
  },
  {
    id: 'bm-overview',
    title: 'Overview & Docs',
    url: 'geckgo://overview',
    folder: 'GeckGo Core',
    note: 'HTML overview with flowcharts, trees, README & LICENSE',
    showInBar: true,
  },
  {
    id: 'bm-router',
    title: 'Core Gateway',
    url: 'http://192.168.1.1',
    folder: 'Infrastructure',
    note: 'Primary LAN OpenWrt router',
    showInBar: true,
  },
  {
    id: 'bm-nas',
    title: 'Btrfs Vault NAS',
    url: 'http://nas.local:8080',
    folder: 'Infrastructure',
    note: 'Avahi mDNS local storage',
    showInBar: true,
  },
  {
    id: 'bm-forge',
    title: 'Fedora Lab Forge',
    url: 'http://10.0.4.20:3000',
    folder: 'Dev Loopback',
    note: 'Self-hosted geckgo-core repo',
    showInBar: true,
  },
  {
    id: 'bm-dev',
    title: 'Loopback Dev',
    url: 'http://127.0.0.1:5173',
    folder: 'Dev Loopback',
    note: 'Local HTML/JS sandbox',
    showInBar: true,
  },
];

function createTab(url: string, policy: LanPolicyConfig, pinned = false): BrowserTab {
  const verdict = evaluateLanPolicy(url, policy);
  const normalized = verdict.normalizedUrl;
  return {
    id: `tab-${Date.now()}-${Math.random().toString(36).slice(2, 7)}`,
    title: derivePageTitle(normalized, verdict),
    url: normalized,
    history: [normalized],
    historyIndex: 0,
    pinned,
    isLoading: false,
    lastVerdict: verdict,
  };
}

function loadStoredPolicy(): LanPolicyConfig {
  try {
    const raw = window.localStorage.getItem(STORAGE_KEYS.policy);
    if (!raw) return DEFAULT_LAN_POLICY;
    const parsed = JSON.parse(raw) as Partial<LanPolicyConfig>;
    return {
      ...DEFAULT_LAN_POLICY,
      ...parsed,
      safeTargets: Array.isArray(parsed.safeTargets) ? parsed.safeTargets : DEFAULT_LAN_POLICY.safeTargets,
    };
  } catch {
    return DEFAULT_LAN_POLICY;
  }
}

function loadStoredBookmarks(): BookmarkItem[] {
  try {
    const raw = window.localStorage.getItem(STORAGE_KEYS.bookmarks);
    if (!raw) return DEFAULT_BOOKMARKS;
    const parsed = JSON.parse(raw) as unknown[];
    if (!Array.isArray(parsed)) return DEFAULT_BOOKMARKS;
    return parsed.map((item, idx) => {
      const rec = item as Partial<BookmarkItem>;
      return {
        id: typeof rec.id === 'string' ? rec.id : `bm-${idx}`,
        title: typeof rec.title === 'string' ? rec.title : 'Untitled Bookmark',
        url: typeof rec.url === 'string' ? rec.url : 'geckgo://home',
        folder: typeof rec.folder === 'string' ? rec.folder : 'General',
        note: typeof rec.note === 'string' ? rec.note : '',
        showInBar: typeof rec.showInBar === 'boolean' ? rec.showInBar : true,
      };
    });
  } catch {
    return DEFAULT_BOOKMARKS;
  }
}

function loadStoredJson<T>(key: string, fallback: T): T {
  try {
    const raw = window.localStorage.getItem(key);
    if (!raw) return fallback;
    return JSON.parse(raw) as T;
  } catch {
    return fallback;
  }
}

export default function App() {
  const [policy, setPolicy] = useState<LanPolicyConfig>(() => loadStoredPolicy());
  const [theme, setTheme] = useState<ThemeMode>(() => loadStoredJson<ThemeMode>(STORAGE_KEYS.theme, 'dark'));
  const [tabLayout, setTabLayout] = useState<TabLayoutMode>(() =>
    loadStoredJson<TabLayoutMode>(STORAGE_KEYS.layout, 'horizontal'),
  );
  const [bookmarks, setBookmarks] = useState<BookmarkItem[]>(() => loadStoredBookmarks());

  const [tabs, setTabs] = useState<BrowserTab[]>(() => {
    const initialPolicy = loadStoredPolicy();
    return [
      createTab('geckgo://home', initialPolicy, true),
      createTab('geckgo://network', initialPolicy),
      createTab('geckgo://bookmarks', initialPolicy),
    ];
  });
  const [activeTabId, setActiveTabId] = useState<string>(() => tabs[0].id);

  const addressInputRef = useRef<HTMLInputElement | null>(null);

  useEffect(() => {
    const root = document.documentElement;
    if (theme === 'dark') {
      root.classList.add('dark');
    } else {
      root.classList.remove('dark');
    }
    try {
      window.localStorage.setItem(STORAGE_KEYS.theme, JSON.stringify(theme));
    } catch {
      // Ignore storage quota errors
    }
  }, [theme]);

  useEffect(() => {
    try {
      window.localStorage.setItem(STORAGE_KEYS.policy, JSON.stringify(policy));
    } catch {
      // Ignore storage quota errors
    }
  }, [policy]);

  useEffect(() => {
    try {
      window.localStorage.setItem(STORAGE_KEYS.layout, JSON.stringify(tabLayout));
    } catch {
      // Ignore storage quota errors
    }
  }, [tabLayout]);

  useEffect(() => {
    try {
      window.localStorage.setItem(STORAGE_KEYS.bookmarks, JSON.stringify(bookmarks));
    } catch {
      // Ignore storage quota errors
    }
  }, [bookmarks]);

  const activeTab = tabs.find((t) => t.id === activeTabId) ?? tabs[0];

  const reevaluateTabsWithPolicy = useCallback((nextPolicy: LanPolicyConfig) => {
    setTabs((existingTabs) =>
      existingTabs.map((tab) => {
        const verdict = evaluateLanPolicy(tab.url, nextPolicy);
        return {
          ...tab,
          title: derivePageTitle(tab.url, verdict),
          lastVerdict: verdict,
        };
      }),
    );
  }, []);

  const navigateActiveTab = useCallback(
    (rawInput: string, pushHistory = true) => {
      const verdict = evaluateLanPolicy(rawInput, policy);
      const normalized = verdict.normalizedUrl;

      setTabs((prev) =>
        prev.map((tab) => {
          if (tab.id !== activeTab.id) return tab;
          const nextHistory = pushHistory
            ? [...tab.history.slice(0, tab.historyIndex + 1), normalized]
            : tab.history;
          const nextIndex = pushHistory ? nextHistory.length - 1 : tab.historyIndex;
          return {
            ...tab,
            url: normalized,
            title: derivePageTitle(normalized, verdict),
            history: nextHistory,
            historyIndex: nextIndex,
            lastVerdict: verdict,
            isLoading: true,
          };
        }),
      );

      setTimeout(() => {
        setTabs((prev) =>
          prev.map((tab) => (tab.id === activeTab.id ? { ...tab, isLoading: false } : tab)),
        );
      }, 140);
    },
    [activeTab.id, policy],
  );

  const handleNewTab = useCallback(
    (url = 'geckgo://home') => {
      const tab = createTab(url, policy);
      setTabs((prev) => [...prev, tab]);
      setActiveTabId(tab.id);
    },
    [policy],
  );

  const handleCloseTab = useCallback(
    (id: string) => {
      setTabs((prev) => {
        if (prev.length === 1) {
          const fresh = createTab('geckgo://home', policy, false);
          setActiveTabId(fresh.id);
          return [fresh];
        }
        const idx = prev.findIndex((t) => t.id === id);
        const remaining = prev.filter((t) => t.id !== id);
        if (id === activeTabId) {
          const nextActive = remaining[Math.max(0, idx - 1)] ?? remaining[0];
          setActiveTabId(nextActive.id);
        }
        return remaining;
      });
    },
    [activeTabId, policy],
  );

  const handleTogglePinTab = useCallback((id: string) => {
    setTabs((prev) => {
      const updated = prev.map((t) => (t.id === id ? { ...t, pinned: !t.pinned } : t));
      return [...updated.filter((t) => t.pinned), ...updated.filter((t) => !t.pinned)];
    });
  }, []);

  const handleBack = useCallback(() => {
    if (activeTab.historyIndex <= 0) return;
    const targetUrl = activeTab.history[activeTab.historyIndex - 1];
    const verdict = evaluateLanPolicy(targetUrl, policy);
    setTabs((prev) =>
      prev.map((tab) =>
        tab.id === activeTab.id
          ? {
              ...tab,
              url: targetUrl,
              title: derivePageTitle(targetUrl, verdict),
              historyIndex: tab.historyIndex - 1,
              lastVerdict: verdict,
            }
          : tab,
      ),
    );
  }, [activeTab, policy]);

  const handleForward = useCallback(() => {
    if (activeTab.historyIndex >= activeTab.history.length - 1) return;
    const targetUrl = activeTab.history[activeTab.historyIndex + 1];
    const verdict = evaluateLanPolicy(targetUrl, policy);
    setTabs((prev) =>
      prev.map((tab) =>
        tab.id === activeTab.id
          ? {
              ...tab,
              url: targetUrl,
              title: derivePageTitle(targetUrl, verdict),
              historyIndex: tab.historyIndex + 1,
              lastVerdict: verdict,
            }
          : tab,
      ),
    );
  }, [activeTab, policy]);

  const handleReload = useCallback(() => {
    navigateActiveTab(activeTab.url, false);
  }, [activeTab.url, navigateActiveTab]);

  // Custom Bookmarks CRUD
  const handleSaveBookmark = useCallback((data: Omit<BookmarkItem, 'id'>, editId?: string) => {
    setBookmarks((prev) => {
      if (editId) {
        return prev.map((b) => (b.id === editId ? { ...b, ...data } : b));
      }
      return [
        ...prev,
        {
          ...data,
          id: `bm-${Date.now()}-${Math.random().toString(36).slice(2, 6)}`,
        },
      ];
    });
  }, []);

  const handleDeleteBookmark = useCallback((id: string) => {
    setBookmarks((prev) => prev.filter((b) => b.id !== id));
  }, []);

  const handleMoveBookmark = useCallback((id: string, direction: 'up' | 'down') => {
    setBookmarks((prev) => {
      const idx = prev.findIndex((b) => b.id === id);
      if (idx < 0) return prev;
      const targetIdx = direction === 'up' ? idx - 1 : idx + 1;
      if (targetIdx < 0 || targetIdx >= prev.length) return prev;
      const copy = [...prev];
      const [moved] = copy.splice(idx, 1);
      copy.splice(targetIdx, 0, moved);
      return copy;
    });
  }, []);

  const handleImportBookmarks = useCallback((imported: BookmarkItem[]) => {
    setBookmarks((prev) => {
      const existingUrls = new Set(prev.map((b) => b.url));
      const fresh = imported.filter((item) => !existingUrls.has(item.url));
      return [...prev, ...fresh];
    });
  }, []);

  // Safe IP Allowlist CRUD
  const handleUpdatePolicy = useCallback(
    (patch: Partial<LanPolicyConfig>) => {
      setPolicy((prev) => {
        const next = { ...prev, ...patch };
        reevaluateTabsWithPolicy(next);
        return next;
      });
    },
    [reevaluateTabsWithPolicy],
  );

  const handleSaveSafeTarget = useCallback(
    (entry: Omit<SafeTargetEntry, 'id'>, editId?: string) => {
      setPolicy((prev) => {
        const nextTargets = editId
          ? prev.safeTargets.map((item) => (item.id === editId ? { ...item, ...entry } : item))
          : [
              {
                ...entry,
                id: `safe-${Date.now()}-${Math.random().toString(36).slice(2, 6)}`,
              },
              ...prev.safeTargets,
            ];
        const next = { ...prev, safeTargets: nextTargets };
        reevaluateTabsWithPolicy(next);
        return next;
      });
    },
    [reevaluateTabsWithPolicy],
  );

  const handleToggleSafeTarget = useCallback(
    (id: string) => {
      setPolicy((prev) => {
        const nextTargets = prev.safeTargets.map((item) =>
          item.id === id ? { ...item, enabled: !item.enabled } : item,
        );
        const next = { ...prev, safeTargets: nextTargets };
        reevaluateTabsWithPolicy(next);
        return next;
      });
    },
    [reevaluateTabsWithPolicy],
  );

  const handleDeleteSafeTarget = useCallback(
    (id: string) => {
      setPolicy((prev) => {
        const nextTargets = prev.safeTargets.filter((item) => item.id !== id);
        const next = { ...prev, safeTargets: nextTargets };
        reevaluateTabsWithPolicy(next);
        return next;
      });
    },
    [reevaluateTabsWithPolicy],
  );

  const handleTrustFromBlocked = useCallback(
    (target: string, label: string, port: string) => {
      setPolicy((prev) => {
        const normalizedTarget = target.trim().toLowerCase();
        const existing = prev.safeTargets.find((item) => item.target.toLowerCase() === normalizedTarget);
        let nextTargets: SafeTargetEntry[];

        if (existing) {
          const existingPorts = existing.allowedPorts
            .split(',')
            .map((p) => p.trim())
            .filter(Boolean);
          const mergedPorts = port ? Array.from(new Set([...existingPorts, port])).join(',') : '';
          nextTargets = prev.safeTargets.map((item) =>
            item.id === existing.id
              ? { ...item, enabled: true, label: label || item.label, allowedPorts: mergedPorts }
              : item,
          );
        } else {
          nextTargets = [
            {
              id: `safe-${Date.now()}`,
              target: normalizedTarget,
              label,
              allowedPorts: port,
              note: 'Approved from GeckGo Safe-IP interstitial',
              enabled: true,
            },
            ...prev.safeTargets,
          ];
        }

        const next = { ...prev, safeTargets: nextTargets };
        reevaluateTabsWithPolicy(next);
        return next;
      });
    },
    [reevaluateTabsWithPolicy],
  );

  const handleResetDefaults = useCallback(() => {
    setPolicy(DEFAULT_LAN_POLICY);
    reevaluateTabsWithPolicy(DEFAULT_LAN_POLICY);
    setTheme('dark');
    setTabLayout('horizontal');
  }, [reevaluateTabsWithPolicy]);

  useEffect(() => {
    const onKeyDown = (e: KeyboardEvent) => {
      if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'l') {
        e.preventDefault();
        addressInputRef.current?.focus();
        addressInputRef.current?.select();
      } else if (e.altKey && e.key === 'ArrowLeft') {
        e.preventDefault();
        handleBack();
      } else if (e.altKey && e.key === 'ArrowRight') {
        e.preventDefault();
        handleForward();
      }
    };
    window.addEventListener('keydown', onKeyDown);
    return () => window.removeEventListener('keydown', onKeyDown);
  }, [handleBack, handleForward]);

  const renderViewport = () => {
    const verdict = activeTab.lastVerdict;
    if (!verdict.allowed) {
      return (
        <BlockedPage
          verdict={verdict}
          onGoHome={() => navigateActiveTab('geckgo://home')}
          onInspectNetwork={() => navigateActiveTab('geckgo://network')}
          onTrustLocalTarget={handleTrustFromBlocked}
        />
      );
    }

    if (activeTab.url.startsWith('geckgo://')) {
      const route = activeTab.url.slice('geckgo://'.length).split(/[/?#]/)[0] || 'home';
      switch (route) {
        case 'network':
          return (
            <NetworkPolicyPage
              policy={policy}
              onUpdatePolicy={handleUpdatePolicy}
              onSaveSafeTarget={handleSaveSafeTarget}
              onToggleSafeTarget={handleToggleSafeTarget}
              onDeleteSafeTarget={handleDeleteSafeTarget}
              onNavigate={(url) => navigateActiveTab(url)}
            />
          );
        case 'bookmarks':
          return (
            <BookmarksPage
              bookmarks={bookmarks}
              policy={policy}
              onSaveBookmark={handleSaveBookmark}
              onDeleteBookmark={handleDeleteBookmark}
              onMoveBookmark={handleMoveBookmark}
              onImportBookmarks={handleImportBookmarks}
              onNavigate={(url) => navigateActiveTab(url)}
            />
          );
        case 'desktop':
          return <DesktopAppPage policy={policy} onNavigate={(url) => navigateActiveTab(url)} />;
        case 'gecko':
          return <GeckoArchitecturePage onNavigate={(url) => navigateActiveTab(url)} />;
        case 'source':
          return <SourceCodePage policy={policy} />;
        case 'overview':
          return <OverviewDocsPage onNavigate={(url) => navigateActiveTab(url)} />;
        case 'settings':
          return (
            <SettingsPage
              policy={policy}
              theme={theme}
              tabLayout={tabLayout}
              onUpdatePolicy={handleUpdatePolicy}
              onSetTheme={setTheme}
              onSetTabLayout={setTabLayout}
              onResetDefaults={handleResetDefaults}
            />
          );
        case 'home':
        default:
          return (
            <HomePage
              policy={policy}
              bookmarks={bookmarks}
              onNavigate={(url) => navigateActiveTab(url)}
            />
          );
      }
    }

    return <LocalServiceView verdict={verdict} onNavigate={(url) => navigateActiveTab(url)} />;
  };

  return (
    <div className="h-screen w-screen overflow-hidden flex flex-col bg-[#F5F7FA] dark:bg-[#0D1016] text-slate-900 dark:text-slate-100">
      <BrowserChrome
        tabs={tabs}
        activeTab={activeTab}
        bookmarks={bookmarks}
        tabLayout={tabLayout}
        theme={theme}
        strictSafeIpOnly={policy.strictSafeIpOnly}
        onSelectTab={setActiveTabId}
        onNewTab={handleNewTab}
        onCloseTab={handleCloseTab}
        onTogglePinTab={handleTogglePinTab}
        onNavigate={(input) => navigateActiveTab(input)}
        onBack={handleBack}
        onForward={handleForward}
        onReload={handleReload}
        onSaveBookmark={handleSaveBookmark}
        onDeleteBookmark={handleDeleteBookmark}
        onToggleTabLayout={() => setTabLayout((l) => (l === 'horizontal' ? 'vertical' : 'horizontal'))}
        onToggleTheme={() => setTheme((t) => (t === 'dark' ? 'light' : 'dark'))}
        addressInputRef={addressInputRef}
      />

      <div className="flex-1 min-h-0 flex overflow-hidden">
        {tabLayout === 'vertical' && (
          <VerticalTabRail
            tabs={tabs}
            activeTabId={activeTab.id}
            onSelectTab={setActiveTabId}
            onNewTab={handleNewTab}
            onCloseTab={handleCloseTab}
            onTogglePinTab={handleTogglePinTab}
          />
        )}
        <main className="flex-1 min-w-0 h-full overflow-y-auto">{renderViewport()}</main>
      </div>
    </div>
  );
}
