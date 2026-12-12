// Complexity score of a gesture, for the cheat sheet. A gesture starts at 1 and
// each press can lose points; deductions add up. Edit RULES to change them.

import type { GestureEvent, LayoutConfig } from './types';
import { isWait, keyById } from './interpreter';

export interface Rules {
  point: number;
  freeKeys: number;
  extraKey: number;
  extraKeyStacks: boolean;
  held: number;
  sameKey: number;
  rowSameCol: number;
  rowOtherCol: number;
  rollCols: [number, number];
  rollSameRow: boolean;
  rolledCommit: boolean;
}

/** The default rules. A layout can change some of them with its `scoring` field. */
export const RULES: Rules = {
  /** Score taken off per deduction point. */
  point: 0.1,
  /** Strokes that come free: the shortest letters (E, T) take two. */
  freeKeys: 2,
  /** Each stroke after the free ones. */
  extraKey: 1,
  /**
   * true: extraKey adds to the stroke's other deductions. false: the stroke costs
   * extraKey or its other deductions, whichever is more.
   */
  extraKeyStacks: true,
  /** Pressed while another key is still held down (counts as an extra shift press). */
  held: 1,
  /** The same key pressed twice in a row. */
  sameKey: 1,
  /** To the other row in the same column (same finger moving up or down). */
  rowSameCol: 2,
  /** To the other row in a different column. */
  rowOtherCol: 1,
  // Moving along the same row to another column (a roll) costs nothing.

  // Easy rolls: these presses join the previous stroke, so they cost nothing and
  // don't count towards freeKeys / extraKey.
  /**
   * Gap rolls: the outer columns, one key from each, in different rows (R1C3 → R2C1,
   * R2C1 → R1C3, ...), are one motion that skips the middle column. They cost
   * nothing, like other easy rolls, but the cheat sheet draws them as separate keys.
   */
  rollCols: [1, 3],
  /** Gap rolls also within one row (R2C3 → R2C1). */
  rollSameRow: false,
  /**
   * A commit key that ends the gesture rolls into the last stroke (it can go
   * before or after the symbol, as long as it's one motion): R1C3 R2C1 ⏎⏎ is
   * rolled C3 → ⏎⏎ → C1.
   */
  rolledCommit: true,
};

export interface Complexity {
  /** Score after each press, in order (cumulative). */
  perPress: number[];
  /** Points taken by each press. */
  points: number[];
  /** Each press rolls into the one before it (an easy roll, same stroke). */
  rolled: boolean[];
  score: number;
}

const isCommitKey = (layout: LayoutConfig, id: string) => keyById(layout, id)?.layers.base.type === 'commit';

/** This press rolls into the previous one: an easy roll that costs nothing. */
function rollsIn(layout: LayoutConfig, rules: Rules, prev: string, id: string, last: boolean, groupSize: number): boolean {
  if (rules.rolledCommit && last && id !== prev && isCommitKey(layout, id) && !isCommitKey(layout, prev)) return true;
  // Only two symbol keys per roll.
  if (groupSize !== 1) return false;
  const a = keyById(layout, prev);
  const b = keyById(layout, id);
  if (!a || !b || (a.row === b.row && !rules.rollSameRow)) return false;
  const [c1, c2] = rules.rollCols;
  return (a.col === c1 && b.col === c2) || (a.col === c2 && b.col === c1);
}

/** The rules for a layout: RULES with the layout's own `scoring` changes. */
export const rulesFor = (layout: LayoutConfig): Rules => ({ ...RULES, ...layout.scoring });

export function complexity(layout: LayoutConfig, events: GestureEvent[], rules = rulesFor(layout)): Complexity {
  const held = new Set<string>();
  const perPress: number[] = [];
  const points: number[] = [];
  const rolled: boolean[] = [];
  const total = events.filter((ev) => !isWait(ev) && ev.down).length;
  let score = 1;
  let prev: string | null = null;
  let strokes = 0;
  let groupSize = 0;
  for (const ev of events) {
    if (isWait(ev)) {
      prev = null;
      continue;
    }
    if (!ev.down) {
      held.delete(ev.key);
      continue;
    }
    let p = 0;
    const roll = prev !== null && rollsIn(layout, rules, prev, ev.key, perPress.length === total - 1, groupSize);
    if (roll) {
      groupSize++;
    } else {
      groupSize = 1;
      if (held.size > 0) p += rules.held;
      if (prev !== null) {
        const a = keyById(layout, prev);
        const b = keyById(layout, ev.key);
        if (prev === ev.key) p += rules.sameKey;
        else if (a && b && a.row !== b.row) p += a.col === b.col ? rules.rowSameCol : rules.rowOtherCol;
      }
      if (strokes >= rules.freeKeys) p = rules.extraKeyStacks ? p + rules.extraKey : Math.max(p, rules.extraKey);
      strokes++;
    }
    rolled.push(roll);
    score = Math.max(0, score - p * rules.point);
    points.push(p);
    perPress.push(score);
    held.add(ev.key);
    prev = ev.key;
  }
  return { perPress, points, rolled, score };
}

/**
 * How fast colours turn red: redness = (1 - score) ^ RED_CURVE. 1 is linear; lower
 * values redden the first lost points faster (0.3: 90% is 50% red, 80% is 62%).
 */
export const RED_CURVE = 0.3;

/** White at 1, red at 0. */
export function scoreColor(score: number): string {
  const red = Math.pow(1 - Math.min(1, Math.max(0, score)), RED_CURVE);
  const mix = (white: number, full: number) => Math.round(white + (full - white) * red);
  return `rgb(${mix(255, 255)}, ${mix(255, 59)}, ${mix(255, 48)})`;
}
