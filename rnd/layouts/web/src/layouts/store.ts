// Built-in layouts plus user edits kept in localStorage. A saved entry with a
// built-in id overrides it; any other id is a custom variant.

import { useCallback, useMemo, useState } from 'react';
import type { LayoutConfig } from '../engine/types';
import { BUILTIN_LAYOUTS } from './builtin';

const STORAGE = 'morse-rnd.layouts.v1';

function load(): Record<string, LayoutConfig> {
  try {
    return JSON.parse(localStorage.getItem(STORAGE) ?? '{}');
  } catch {
    return {};
  }
}

export interface LayoutEntry {
  layout: LayoutConfig;
  builtin: boolean;
  modified: boolean;
}

export function useLayouts() {
  const [saved, setSaved] = useState<Record<string, LayoutConfig>>(load);

  const persist = useCallback((next: Record<string, LayoutConfig>) => {
    localStorage.setItem(STORAGE, JSON.stringify(next));
    setSaved(next);
  }, []);

  const entries = useMemo<LayoutEntry[]>(() => {
    const builtinIds = new Set(BUILTIN_LAYOUTS.map((l) => l.id));
    return [
      ...BUILTIN_LAYOUTS.map((l) => ({ layout: saved[l.id] ?? l, builtin: true, modified: l.id in saved })),
      ...Object.values(saved)
        .filter((l) => !builtinIds.has(l.id))
        .map((layout) => ({ layout, builtin: false, modified: false })),
    ];
  }, [saved]);

  const save = useCallback((layout: LayoutConfig) => persist({ ...saved, [layout.id]: layout }), [saved, persist]);
  const remove = useCallback(
    (id: string) => {
      const next = { ...saved };
      delete next[id];
      persist(next);
    },
    [saved, persist],
  );

  return { entries, save, remove };
}

/** Light structural check so a bad JSON edit fails with a readable message. */
export function validateLayout(value: unknown): string | null {
  const l = value as LayoutConfig;
  if (!l || typeof l !== 'object') return 'not an object';
  for (const f of ['id', 'name', 'family', 'description'] as const) if (typeof l[f] !== 'string') return `${f} must be a string`;
  if (!['press', 'chord'].includes(l.resolve)) return 'resolve must be "press" or "chord"';
  if (l.timeoutMs !== undefined && !(typeof l.timeoutMs === 'number' && l.timeoutMs >= 0)) return 'timeoutMs must be a number ≥ 0';
  if (l.timeoutAction !== undefined && !['commit', 'cancel'].includes(l.timeoutAction))
    return 'timeoutAction must be "commit" or "cancel"';
  if (!Array.isArray(l.keys) || l.keys.length === 0) return 'keys must be a non-empty array';
  const ids = new Set<string>();
  for (const k of l.keys) {
    if (typeof k.id !== 'string') return 'every key needs an id';
    if (ids.has(k.id)) return `duplicate key id ${k.id}`;
    ids.add(k.id);
    if (!k.layers?.base) return `key ${k.id} needs layers.base`;
    if (!(k.row >= 1 && k.row <= l.rows && k.col >= 1 && k.col <= l.cols)) return `key ${k.id} is outside ${l.rows}×${l.cols}`;
  }
  for (const c of l.chords ?? []) {
    for (const id of c.keys) if (!ids.has(id)) return `chord refers to unknown key ${id}`;
  }
  return null;
}
