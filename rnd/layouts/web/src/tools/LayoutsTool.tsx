import { useEffect, useMemo, useState } from 'react';
import type { LayoutConfig } from '../engine/types';
import { useLayouts, validateLayout, type LayoutEntry } from '../layouts/store';
import { usePersisted } from '../persist';
import { MOBILE, useMedia } from '../route';
import { Playground } from './Playground';

/** Layouts grouped by family, in store order. */
function useFamilies(entries: LayoutEntry[]) {
  return useMemo(() => {
    const m = new Map<string, LayoutEntry[]>();
    for (const e of entries) m.set(e.layout.family, [...(m.get(e.layout.family) ?? []), e]);
    return [...m.entries()];
  }, [entries]);
}

/** The layouts list for the sidebar; `selectedId` null when another tool is open. */
export function LayoutList({
  entries,
  selectedId,
  onSelect,
}: {
  entries: LayoutEntry[];
  selectedId: string | null;
  onSelect: (id: string) => void;
}) {
  const families = useFamilies(entries);
  return (
    <div className="layout-list">
      <h2>Layouts</h2>
      {families.map(([family, list]) => (
        <div key={family} className="nav-group">
          <div className="nav-group-title">{family}</div>
          {list.map((e) => (
            <button
              key={e.layout.id}
              className={`nav-item${e.layout.id === selectedId ? ' active' : ''}`}
              onClick={() => onSelect(e.layout.id)}
            >
              <span>{e.layout.name}</span>
              <span className="nav-meta">
                {e.layout.rows}×{e.layout.cols} {e.layout.resolve}
                {e.modified && ' · edited'}
                {!e.builtin && ' · custom'}
              </span>
            </button>
          ))}
        </div>
      ))}
    </div>
  );
}

export function LayoutsTool({
  store,
  selectedId,
  onSelect: setSelectedId,
}: {
  store: ReturnType<typeof useLayouts>;
  selectedId: string;
  onSelect: (id: string) => void;
}) {
  const { entries } = store;
  const [showConfig, setShowConfig] = usePersisted('layouts.showConfig', false);
  const mobile = useMedia(MOBILE);
  const entry = entries.find((e) => e.layout.id === selectedId) ?? entries[0];

  const families = useFamilies(entries);

  return (
    <main className="main">
      <header className="main-head">
        <select
          className="layout-select"
          value={entry.layout.id}
          onChange={(e) => setSelectedId(e.target.value)}
          aria-label="Layout"
        >
          {families.map(([family, list]) => (
            <optgroup key={family} label={family}>
              {list.map((e) => (
                <option key={e.layout.id} value={e.layout.id}>
                  {e.layout.name}
                </option>
              ))}
            </optgroup>
          ))}
        </select>
        <div className="layout-title">
          <h1>{entry.layout.name}</h1>
          <span className="muted mono">{entry.layout.id}</span>
        </div>
        <button className={`config-toggle${showConfig ? ' active' : ''}`} onClick={() => setShowConfig(!showConfig)}>
          {showConfig ? 'Hide config' : 'Edit config'}
        </button>
      </header>
      {showConfig && !mobile && <ConfigEditor entry={entry} store={store} onSelect={setSelectedId} />}
      <Playground key={JSON.stringify(entry.layout)} layout={entry.layout} />
    </main>
  );
}

function ConfigEditor({
  entry,
  store,
  onSelect,
}: {
  entry: LayoutEntry;
  store: ReturnType<typeof useLayouts>;
  onSelect: (id: string) => void;
}) {
  const json = useMemo(() => JSON.stringify(entry.layout, null, 2), [entry.layout]);
  const [text, setText] = useState(json);
  const [error, setError] = useState<string | null>(null);
  useEffect(() => {
    setText(json);
    setError(null);
  }, [json]);

  const parse = (): LayoutConfig | null => {
    try {
      const value = JSON.parse(text);
      const problem = validateLayout(value);
      setError(problem);
      return problem ? null : (value as LayoutConfig);
    } catch (e) {
      setError((e as Error).message);
      return null;
    }
  };

  const apply = () => {
    const l = parse();
    if (!l) return;
    if (l.id !== entry.layout.id) return setError('id changed: use "Save as variant" to create a new layout');
    store.save(l);
  };

  const saveAs = () => {
    const l = parse();
    if (!l) return;
    const id = prompt('Id for the new variant', `${l.id}-v2`);
    if (!id) return;
    if (store.entries.some((e) => e.layout.id === id)) return setError(`a layout with id ${id} exists`);
    store.save({ ...l, id, name: id === l.id ? l.name : `${l.name} (${id})` });
    onSelect(id);
  };

  return (
    <div className="card config">
      <div className="card-head">
        <h3>Config</h3>
        <div className="buttons">
          <button onClick={apply} disabled={text === json}>
            Apply
          </button>
          <button onClick={saveAs}>Save as variant…</button>
          {entry.builtin && entry.modified && <button onClick={() => store.remove(entry.layout.id)}>Reset to built-in</button>}
          {!entry.builtin && (
            <button
              className="danger"
              onClick={() => {
                if (confirm(`Delete ${entry.layout.name}?`)) store.remove(entry.layout.id);
              }}
            >
              Delete
            </button>
          )}
        </div>
      </div>
      <textarea className="mono" spellCheck={false} value={text} onChange={(e) => setText(e.target.value)} />
      {error && <p className="error">{error}</p>}
      <p className="muted small">
        Saved in this browser only. Built-ins live in <span className="mono">src/layouts/builtin.ts</span>; copy a variant
        there to keep it.
      </p>
    </div>
  );
}
