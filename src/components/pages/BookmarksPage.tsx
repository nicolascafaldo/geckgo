import React, { useMemo, useRef, useState } from 'react';
import {
  ArrowDown,
  ArrowUp,
  Check,
  Download,
  ExternalLink,
  Pencil,
  Plus,
  Search,
  ShieldAlert,
  ShieldCheck,
  Trash2,
  Upload,
  X,
} from 'lucide-react';
import { evaluateLanPolicy } from '../../engine/lanGuard';
import { BookmarkItem, LanPolicyConfig } from '../../types/browser';

interface BookmarksPageProps {
  bookmarks: BookmarkItem[];
  policy: LanPolicyConfig;
  onSaveBookmark: (bookmark: Omit<BookmarkItem, 'id'>, editId?: string) => void;
  onDeleteBookmark: (id: string) => void;
  onMoveBookmark: (id: string, direction: 'up' | 'down') => void;
  onImportBookmarks: (imported: BookmarkItem[]) => void;
  onNavigate: (url: string) => void;
}

export const BookmarksPage: React.FC<BookmarksPageProps> = ({
  bookmarks,
  policy,
  onSaveBookmark,
  onDeleteBookmark,
  onMoveBookmark,
  onImportBookmarks,
  onNavigate,
}) => {
  const [selectedFolder, setSelectedFolder] = useState<string>('All');
  const [searchQuery, setSearchQuery] = useState('');

  // Add / Edit form state
  const [editingId, setEditingId] = useState<string | null>(null);
  const [customName, setCustomName] = useState('');
  const [urlInput, setUrlInput] = useState('');
  const [folderInput, setFolderInput] = useState('Infrastructure');
  const [noteInput, setNoteInput] = useState('');
  const [showInBar, setShowInBar] = useState(true);
  const [formError, setFormError] = useState<string | null>(null);
  const [importStatus, setImportStatus] = useState<string | null>(null);

  const fileInputRef = useRef<HTMLInputElement>(null);

  const folders = useMemo(() => {
    const set = new Set<string>();
    bookmarks.forEach((b) => set.add(b.folder || 'General'));
    return ['All', ...Array.from(set).sort()];
  }, [bookmarks]);

  const filteredBookmarks = useMemo(() => {
    const q = searchQuery.trim().toLowerCase();
    return bookmarks.filter((b) => {
      if (selectedFolder !== 'All' && (b.folder || 'General') !== selectedFolder) return false;
      if (!q) return true;
      return (
        b.title.toLowerCase().includes(q) ||
        b.url.toLowerCase().includes(q) ||
        b.folder.toLowerCase().includes(q) ||
        b.note.toLowerCase().includes(q)
      );
    });
  }, [bookmarks, selectedFolder, searchQuery]);

  const resetForm = () => {
    setEditingId(null);
    setCustomName('');
    setUrlInput('');
    setFolderInput('Infrastructure');
    setNoteInput('');
    setShowInBar(true);
    setFormError(null);
  };

  const handleStartEdit = (bm: BookmarkItem) => {
    setEditingId(bm.id);
    setCustomName(bm.title);
    setUrlInput(bm.url);
    setFolderInput(bm.folder);
    setNoteInput(bm.note);
    setShowInBar(bm.showInBar);
    setFormError(null);
  };

  const handleSubmit = (e: React.FormEvent) => {
    e.preventDefault();
    const title = customName.trim();
    const url = urlInput.trim();
    const folder = folderInput.trim() || 'General';
    if (!title) {
      setFormError('Enter a custom bookmark name.');
      return;
    }
    if (!url) {
      setFormError('Enter a local URL or geckgo:// address.');
      return;
    }

    const verdict = evaluateLanPolicy(url, policy);
    if (verdict.scope === 'wan-blocked' || verdict.scope === 'invalid') {
      setFormError(`Cannot bookmark public WAN or invalid target: ${verdict.matchedRule}`);
      return;
    }

    onSaveBookmark(
      {
        title,
        url: verdict.normalizedUrl,
        folder,
        note: noteInput.trim(),
        showInBar,
      },
      editingId ?? undefined,
    );
    resetForm();
  };

  const handleExportJson = () => {
    const blob = new Blob([JSON.stringify(bookmarks, null, 2)], { type: 'application/json' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = 'geckgo-bookmarks.json';
    document.body.appendChild(a);
    a.click();
    document.body.removeChild(a);
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  };

  const handleImportFile = (e: React.ChangeEvent<HTMLInputElement>) => {
    const file = e.target.files?.[0];
    if (!file) return;
    const reader = new FileReader();
    reader.onload = () => {
      try {
        const parsed = JSON.parse(String(reader.result));
        if (!Array.isArray(parsed)) throw new Error('Invalid format');
        const sanitized: BookmarkItem[] = parsed
          .filter((item) => item && typeof item.title === 'string' && typeof item.url === 'string')
          .map((item, i) => ({
            id: typeof item.id === 'string' ? item.id : `bm-imp-${Date.now()}-${i}`,
            title: item.title.trim().slice(0, 80),
            url: item.url.trim(),
            folder: typeof item.folder === 'string' && item.folder.trim() ? item.folder.trim() : 'Imported',
            note: typeof item.note === 'string' ? item.note.trim() : '',
            showInBar: typeof item.showInBar === 'boolean' ? item.showInBar : true,
          }))
          .filter((item) => {
            const v = evaluateLanPolicy(item.url, policy);
            return v.scope !== 'wan-blocked' && v.scope !== 'invalid';
          });
        onImportBookmarks(sanitized);
        setImportStatus(`Imported ${sanitized.length} local bookmarks`);
        setTimeout(() => setImportStatus(null), 3000);
      } catch {
        setImportStatus('Invalid JSON bookmark file');
        setTimeout(() => setImportStatus(null), 3000);
      }
    };
    reader.readAsText(file);
    e.target.value = '';
  };

  return (
    <div className="min-h-full bg-[#F5F7FA] dark:bg-[#0D1016] text-slate-900 dark:text-slate-100">
      <div className="max-w-5xl mx-auto px-8 py-10 space-y-8">
        <div className="flex flex-wrap items-end justify-between gap-4">
          <div className="space-y-1.5">
            <p className="text-xs font-mono text-slate-500 dark:text-slate-400">
              geckgo://bookmarks · {bookmarks.length} saved · local profile storage
            </p>
            <h1 className="text-2xl font-bold tracking-tight">Custom Bookmarks Manager</h1>
            <p className="text-sm text-slate-600 dark:text-slate-400">
              Assign custom names, folders, notes, and toolbar order to your local-network hosts. Public WAN links are
              rejected automatically.
            </p>
          </div>
          <div className="flex items-center gap-2 shrink-0">
            {importStatus && (
              <span className="text-xs text-emerald-700 dark:text-emerald-400 font-medium mr-2">{importStatus}</span>
            )}
            <input
              ref={fileInputRef}
              type="file"
              accept="application/json"
              onChange={handleImportFile}
              className="hidden"
            />
            <button
              type="button"
              onClick={() => fileInputRef.current?.click()}
              className="px-3 py-2 rounded-lg border border-slate-200 dark:border-[#2A3346] hover:bg-slate-100 dark:hover:bg-[#1C2332] text-xs font-medium inline-flex items-center gap-1.5 transition-colors whitespace-nowrap cursor-pointer"
            >
              <Upload className="w-3.5 h-3.5" />
              <span>Import JSON</span>
            </button>
            <button
              type="button"
              onClick={handleExportJson}
              className="px-3 py-2 rounded-lg border border-slate-200 dark:border-[#2A3346] hover:bg-slate-100 dark:hover:bg-[#1C2332] text-xs font-medium inline-flex items-center gap-1.5 transition-colors whitespace-nowrap cursor-pointer"
            >
              <Download className="w-3.5 h-3.5" />
              <span>Export JSON</span>
            </button>
          </div>
        </div>

        {/* Add / Edit Bookmark Panel */}
        <form
          onSubmit={handleSubmit}
          className="p-6 rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] space-y-4"
        >
          <div className="flex items-center justify-between">
            <h2 className="text-sm font-semibold">
              {editingId ? 'Edit Custom Bookmark' : 'Add New Custom Bookmark'}
            </h2>
            {editingId && (
              <button
                type="button"
                onClick={resetForm}
                className="text-xs text-slate-500 dark:text-slate-400 hover:text-slate-900 dark:hover:text-slate-100 inline-flex items-center gap-1 cursor-pointer"
              >
                <X className="w-3.5 h-3.5" />
                <span>Cancel Edit</span>
              </button>
            )}
          </div>

          <div className="grid grid-cols-1 md:grid-cols-12 gap-3">
            <div className="md:col-span-4 space-y-1">
              <label className="text-xs text-slate-500 dark:text-slate-400">Custom Name</label>
              <input
                type="text"
                value={customName}
                onChange={(e) => setCustomName(e.target.value)}
                placeholder="e.g. Rack Switch Admin"
                className="w-full h-9 px-3 rounded-lg bg-[#F5F7FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F] text-xs text-slate-900 dark:text-slate-100 focus:outline-none focus:border-[#2F6FEB]"
              />
            </div>
            <div className="md:col-span-5 space-y-1">
              <label className="text-xs text-slate-500 dark:text-slate-400">Local URL / IP</label>
              <input
                type="text"
                value={urlInput}
                onChange={(e) => setUrlInput(e.target.value)}
                placeholder="e.g. http://192.168.1.1 or http://nas.local:8080"
                className="w-full h-9 px-3 rounded-lg bg-[#F5F7FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F] text-xs font-mono text-slate-900 dark:text-slate-100 focus:outline-none focus:border-[#2F6FEB]"
                spellCheck={false}
              />
            </div>
            <div className="md:col-span-3 space-y-1">
              <label className="text-xs text-slate-500 dark:text-slate-400">Folder</label>
              <input
                type="text"
                list="geckgo-bookmark-folders"
                value={folderInput}
                onChange={(e) => setFolderInput(e.target.value)}
                placeholder="Infrastructure"
                className="w-full h-9 px-3 rounded-lg bg-[#F5F7FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F] text-xs text-slate-900 dark:text-slate-100 focus:outline-none focus:border-[#2F6FEB]"
              />
              <datalist id="geckgo-bookmark-folders">
                {folders
                  .filter((f) => f !== 'All')
                  .map((f) => (
                    <option key={f} value={f} />
                  ))}
              </datalist>
            </div>
            <div className="md:col-span-9 space-y-1">
              <label className="text-xs text-slate-500 dark:text-slate-400">Note (Optional)</label>
              <input
                type="text"
                value={noteInput}
                onChange={(e) => setNoteInput(e.target.value)}
                placeholder="Optional description, VLAN ID, or credentials location"
                className="w-full h-9 px-3 rounded-lg bg-[#F5F7FA] dark:bg-[#0D1016] border border-slate-200 dark:border-[#262E3F] text-xs text-slate-900 dark:text-slate-100 focus:outline-none focus:border-[#2F6FEB]"
              />
            </div>
            <div className="md:col-span-3 flex items-end justify-between gap-2">
              <label className="inline-flex items-center gap-2 text-xs text-slate-600 dark:text-slate-300 h-9 cursor-pointer select-none">
                <input
                  type="checkbox"
                  checked={showInBar}
                  onChange={(e) => setShowInBar(e.target.checked)}
                  className="rounded border-slate-300 dark:border-slate-600 accent-[#2F6FEB]"
                />
                <span className="whitespace-nowrap">Show in Bar</span>
              </label>
              <button
                type="submit"
                className="h-9 px-4 rounded-lg bg-[#2F6FEB] hover:bg-[#255BD1] text-white text-xs font-semibold inline-flex items-center gap-1.5 transition-colors whitespace-nowrap shrink-0 cursor-pointer"
              >
                {editingId ? <Check className="w-3.5 h-3.5" /> : <Plus className="w-3.5 h-3.5" />}
                <span>{editingId ? 'Save Changes' : 'Add Bookmark'}</span>
              </button>
            </div>
          </div>

          {formError && <p className="text-xs text-red-600 dark:text-red-400 font-medium">{formError}</p>}
        </form>

        {/* Filter & Search Bar */}
        <div className="flex flex-wrap items-center justify-between gap-3">
          <div className="flex items-center gap-1 p-1 rounded-lg bg-slate-200/70 dark:bg-[#141923] border border-slate-200 dark:border-[#222938] overflow-x-auto max-w-full">
            {folders.map((folder) => (
              <button
                key={folder}
                type="button"
                onClick={() => setSelectedFolder(folder)}
                className={`px-3 py-1 text-xs font-medium rounded-md whitespace-nowrap transition-colors cursor-pointer ${
                  selectedFolder === folder
                    ? 'bg-white dark:bg-[#222A3B] text-slate-900 dark:text-slate-100'
                    : 'text-slate-600 dark:text-slate-400 hover:text-slate-900 dark:hover:text-slate-200'
                }`}
              >
                {folder}
              </button>
            ))}
          </div>

          <div className="flex items-center gap-2 px-3 h-9 rounded-lg bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#262E3F] w-full sm:w-64">
            <Search className="w-3.5 h-3.5 text-slate-400 shrink-0" />
            <input
              type="text"
              value={searchQuery}
              onChange={(e) => setSearchQuery(e.target.value)}
              placeholder="Search name, URL, or note..."
              className="flex-1 bg-transparent text-xs text-slate-900 dark:text-slate-100 placeholder:text-slate-400 focus:outline-none"
            />
          </div>
        </div>

        {/* Bookmarks Table */}
        <div className="rounded-xl bg-white dark:bg-[#141923] border border-slate-200 dark:border-[#222938] overflow-x-auto">
          {filteredBookmarks.length === 0 ? (
            <div className="p-8 text-center text-xs text-slate-500 dark:text-slate-400">
              No bookmarks found for this filter. Add a custom local-network bookmark above.
            </div>
          ) : (
            <table className="w-full text-left border-collapse text-xs">
              <thead>
                <tr className="border-b border-slate-200 dark:border-[#222938] text-slate-500 dark:text-slate-400">
                  <th className="py-3 px-4 font-medium">Custom Name & Note</th>
                  <th className="py-3 px-4 font-medium">Address</th>
                  <th className="py-3 px-4 font-medium">Folder</th>
                  <th className="py-3 px-4 font-medium">Safe IP Status</th>
                  <th className="py-3 px-4 font-medium text-right">Actions</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-200/70 dark:divide-[#1E2534]">
                {filteredBookmarks.map((bm) => {
                  const verdict = evaluateLanPolicy(bm.url, policy);
                  const idx = bookmarks.findIndex((x) => x.id === bm.id);
                  return (
                    <tr key={bm.id} className="hover:bg-slate-50 dark:hover:bg-[#19202D]">
                      <td className="py-3 px-4">
                        <div className="space-y-0.5">
                          <button
                            type="button"
                            onClick={() => onNavigate(bm.url)}
                            className="font-semibold text-slate-900 dark:text-slate-100 hover:text-[#2F6FEB] dark:hover:text-[#60A5FA] text-left cursor-pointer"
                          >
                            {bm.title}
                          </button>
                          <p className="text-[11px] text-slate-500 dark:text-slate-400">
                            {bm.note || (bm.showInBar ? 'Shown on Bookmarks Bar' : 'Hidden from Bar')}
                            {bm.note && bm.showInBar ? ' · On Bar' : ''}
                          </p>
                        </div>
                      </td>
                      <td className="py-3 px-4 font-mono text-slate-600 dark:text-slate-300 max-w-[230px] truncate">
                        {bm.url}
                      </td>
                      <td className="py-3 px-4 text-slate-600 dark:text-slate-300 whitespace-nowrap">{bm.folder}</td>
                      <td className="py-3 px-4 whitespace-nowrap">
                        {verdict.allowed ? (
                          <span className="inline-flex items-center gap-1.5 text-emerald-700 dark:text-emerald-400 font-medium">
                            <ShieldCheck className="w-3.5 h-3.5" />
                            <span>{verdict.scope === 'internal' ? 'Internal' : 'Safe IP Verified'}</span>
                          </span>
                        ) : (
                          <span className="inline-flex items-center gap-1.5 text-amber-700 dark:text-amber-400 font-medium">
                            <ShieldAlert className="w-3.5 h-3.5" />
                            <span>Not in Safe IPs</span>
                          </span>
                        )}
                      </td>
                      <td className="py-3 px-4 text-right whitespace-nowrap">
                        <div className="inline-flex items-center gap-1">
                          <button
                            type="button"
                            disabled={idx <= 0}
                            onClick={() => onMoveBookmark(bm.id, 'up')}
                            className="p-1.5 rounded hover:bg-slate-200/70 dark:hover:bg-[#232B3C] text-slate-500 disabled:opacity-30 cursor-pointer"
                            title="Move up"
                            aria-label={`Move ${bm.title} up`}
                          >
                            <ArrowUp className="w-3.5 h-3.5" />
                          </button>
                          <button
                            type="button"
                            disabled={idx >= bookmarks.length - 1}
                            onClick={() => onMoveBookmark(bm.id, 'down')}
                            className="p-1.5 rounded hover:bg-slate-200/70 dark:hover:bg-[#232B3C] text-slate-500 disabled:opacity-30 cursor-pointer"
                            title="Move down"
                            aria-label={`Move ${bm.title} down`}
                          >
                            <ArrowDown className="w-3.5 h-3.5" />
                          </button>
                          <button
                            type="button"
                            onClick={() => onNavigate(bm.url)}
                            className="p-1.5 rounded hover:bg-slate-200/70 dark:hover:bg-[#232B3C] text-slate-500 cursor-pointer"
                            title="Open in current tab"
                            aria-label={`Open ${bm.title}`}
                          >
                            <ExternalLink className="w-3.5 h-3.5" />
                          </button>
                          <button
                            type="button"
                            onClick={() => handleStartEdit(bm)}
                            className="p-1.5 rounded hover:bg-slate-200/70 dark:hover:bg-[#232B3C] text-slate-600 dark:text-slate-300 cursor-pointer"
                            title="Rename or edit bookmark"
                            aria-label={`Edit ${bm.title}`}
                          >
                            <Pencil className="w-3.5 h-3.5" />
                          </button>
                          <button
                            type="button"
                            onClick={() => onDeleteBookmark(bm.id)}
                            className="p-1.5 rounded hover:bg-red-100 dark:hover:bg-red-950/60 text-red-600 dark:text-red-400 cursor-pointer"
                            title="Delete bookmark"
                            aria-label={`Delete ${bm.title}`}
                          >
                            <Trash2 className="w-3.5 h-3.5" />
                          </button>
                        </div>
                      </td>
                    </tr>
                  );
                })}
              </tbody>
            </table>
          )}
        </div>
      </div>
    </div>
  );
};
