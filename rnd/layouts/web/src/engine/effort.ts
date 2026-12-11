// Physical effort of a key press, given what was pressed before and what is held.
// Units are arbitrary ("effort points"); only comparisons between layouts matter.

import { keyById } from './interpreter';
import type { Finger, KeyDef, LayoutConfig } from './types';

export interface EffortModel {
  /** Base cost of a press by finger. */
  finger: Record<Finger, number>;
  /** Extra cost per row (index 0 = row 1). */
  row: number[];
  /** Pressing the same key again. */
  sameKey: number;
  /** Same finger, different key (the expensive one). */
  sameFinger: number;
  /** Added to sameFinger per row/column of travel. */
  sameFingerTravel: number;
  /**
   * Same-finger skipgram: the key two presses back used the same finger (with a
   * different finger in between). Fraction of the same-finger cost charged.
   */
  sameFingerSkip: number;
  /** Different finger: cost per row of difference from the previous press. */
  rowChange: number;
  /** Per other key held down during the press (holding a modifier, chording). */
  hold: number;
  /** Pausing for the layout's timeout to finish a letter (time, not effort, but it has to be priced). */
  wait: number;
}

export const DEFAULT_EFFORT: EffortModel = {
  finger: { thumb: 1.0, index: 1.0, middle: 1.0, ring: 1.3, pinky: 1.6 },
  row: [0, 0.1, 0.2, 0.3],
  sameKey: 0.4,
  sameFinger: 1.5,
  sameFingerTravel: 0.5,
  sameFingerSkip: 0.5,
  rowChange: 0.2,
  hold: 0.5,
  wait: 1.5,
};

export const fingerId = (k: KeyDef): string => `${k.hand ?? 'R'}-${k.finger}`;

export type Transition = 'first' | 'same key' | 'same finger' | 'finger switch';

export function transitionKind(prev: KeyDef | undefined, next: KeyDef): Transition {
  if (!prev) return 'first';
  if (prev.id === next.id) return 'same key';
  if (fingerId(prev) === fingerId(next)) return 'same finger';
  return 'finger switch';
}

/** The two most recent presses, newest first. */
export interface History {
  last: string | null;
  prev: string | null;
}

export const NO_HISTORY: History = { last: null, prev: null };
export const historyKey = (h: History) => `${h.last}|${h.prev}`;

const sameFingerCost = (model: EffortModel, a: KeyDef, b: KeyDef) =>
  model.sameFinger + model.sameFingerTravel * (Math.abs(a.row - b.row) + Math.abs(a.col - b.col));

/**
 * Cost of pressing `keyId` after the presses in `hist` while `held` keys are down.
 * Infinity when a held key occupies the same finger (physically impossible).
 */
export function pressCost(
  layout: LayoutConfig,
  model: EffortModel,
  keyId: string,
  hist: History,
  held: string[],
): number {
  const last = hist.last;
  const key = keyById(layout, keyId)!;
  const fid = fingerId(key);
  let others = 0;
  for (const h of held) {
    if (h === keyId) continue;
    if (fingerId(keyById(layout, h)!) === fid) return Infinity;
    others += 1;
  }
  let cost = model.finger[key.finger] + (model.row[key.row - 1] ?? 0) + model.hold * others;
  const prev = last ? keyById(layout, last) : undefined;
  switch (transitionKind(prev, key)) {
    case 'same key':
      cost += model.sameKey;
      break;
    case 'same finger':
      cost += sameFingerCost(model, prev!, key);
      break;
    case 'finger switch': {
      cost += model.rowChange * Math.abs(prev!.row - key.row);
      const prev2 = hist.prev ? keyById(layout, hist.prev) : undefined;
      if (prev2 && prev2.id !== key.id && fingerId(prev2) === fid) cost += model.sameFingerSkip * sameFingerCost(model, prev2, key);
      break;
    }
    case 'first':
      break;
  }
  return cost;
}
