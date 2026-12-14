import type { Action, Finger, KeyDef, LayoutConfig, ModeDef } from '../engine/types';

const el = (value: string, commit = false): Action => (commit ? { type: 'elements', value, commit } : { type: 'elements', value });
const COMMIT: Action = { type: 'commit' };
const NONE: Action = { type: 'none' };
/**
 * Commit only after a single · or – (E, T); anywhere else it shifts the next stroke
 * (held: every stroke while down). Pressed again while shifted it is a space.
 */
const SHIFT_NEXT: Action = { type: 'layer', layer: 'shift', scope: 'stroke' };
const COMMIT_SHIFT: Action = { type: 'commit', whenEmpty: SHIFT_NEXT, maxElements: 1, whenLonger: SHIFT_NEXT };
const SPACE: Action = { type: 'space' };
/**
 * Double commit: repeats the last stroke and commits; on an empty letter it is a
 * backspace, and pressed together with commit it is a return.
 */
const DOUBLE_LAST: Action = {
  type: 'commit',
  onRelease: true,
  repeat: 'last',
  whenEmpty: { type: 'backspace' },
  together: { type: 'char', value: '\n' },
};
// Modes for the double-last layouts (·– ⏎⏎ –· on top, · ⏎ – below). Each is plain
// data: change the keys here, or add a mode and list it in a layout's `modes`.

/** Hold ⏎⏎, tap · or – 1 to 5 times, release: filled up to 5 with the opposite (⏎⏎ · · = 2). */
const NUMBERS: ModeDef = {
  id: 'numbers',
  name: 'Numbers',
  description: 'Hold ⏎⏎, tap · or – 1 to 5 times, release: the rest is filled with the opposite. ⏎⏎ · · = · · – – – = 2, ⏎⏎ – – – = 8.',
  enter: { prefix: 'r1c2' },
  until: 'release',
  keys: { r2c1: el('.'), r2c3: el('-') },
  onRelease: { type: 'commit', pad: 5 },
};

/**
 * Hold ⏎ and press ·: arrow keys until ·– (exit). –· counts presses into modifiers,
 * in binary: held on the 1st press shift, 2nd option, 3rd shift option, 4th command
 * ... 7th all three. While a modifier is held ·– is backspace, so it takes them too.
 */
const ARROWS: ModeDef = {
  id: 'arrows',
  name: 'Arrows',
  description:
    'Hold ⏎ and press ·. ↑ on ⏎⏎, ← ↓ → on the bottom row, ·– exits. –· counts presses into modifiers, holding the last: ' +
    '1 shift, 2 option, 3 shift option, 4 command … 7 all three. With a modifier held, ·– is backspace (4 presses + ·–: delete to line start).',
  enter: { prefix: 'r2c2', key: 'r2c1' },
  until: 'exit',
  keys: {
    r1c1: { type: 'exit' },
    r1c2: { type: 'key', key: 'up' },
    r1c3: { type: 'hold', mods: ['shift', 'alt', 'cmd'] },
    r2c1: { type: 'key', key: 'left' },
    r2c2: { type: 'key', key: 'down' },
    r2c3: { type: 'key', key: 'right' },
  },
  whenModified: { r1c1: { type: 'key', key: 'backspace' } },
};

/** Pause that finishes an incomplete letter. */
const TIMEOUT = { timeoutMs: 500, timeoutAction: 'commit' } as const;

/** Right hand on U I O / J K L: one finger per column. */
const COL_FINGER: Record<number, Finger> = { 1: 'index', 2: 'middle', 3: 'ring' };
const BIND: Record<string, string> = {
  r1c1: 'KeyU', r1c2: 'KeyI', r1c3: 'KeyO',
  r2c1: 'KeyJ', r2c2: 'KeyK', r2c3: 'KeyL',
};

function key(row: number, col: number, base: Action, layers: Record<string, Action> = {}): KeyDef {
  const id = `r${row}c${col}`;
  return { id, row, col, finger: COL_FINGER[col], hand: 'R', bind: BIND[id], layers: { base, ...layers } };
}

export const dotDashShift1: LayoutConfig = {
  id: 'dot-dash-shift-1',
  name: 'dot-dash-shift 1',
  family: 'dot-dash-shift',
  description:
    'Two strokes per letter, auto-commit on the second. Commit ends a single · or – (· ⏎ = E, – ⏎ = T). ' +
    'Anywhere else it shifts the next stroke: · → ··, – → ––, ·– → ··, –· → –– (⏎ · · = S, ·– ⏎ · = L); ⏎ ⏎ is a space. ' +
    'A 500 ms pause cancels an incomplete letter and sends nothing: there are no single presses.',
  rows: 2,
  cols: 3,
  resolve: 'press',
  strokesPerLetter: 2,
  commitOnEmpty: 'space',
  timeoutMs: 500,
  timeoutAction: 'cancel',
  keys: [
    key(1, 1, el('.'), { shift: el('..') }),
    key(1, 2, COMMIT_SHIFT, { shift: SPACE }),
    key(1, 3, el('-'), { shift: el('--') }),
    key(2, 1, el('.-'), { shift: el('..') }),
    key(2, 2, NONE),
    key(2, 3, el('-.'), { shift: el('--') }),
  ],
};

export const dotDashShift1Swapped: LayoutConfig = {
  ...dotDashShift1,
  id: 'dot-dash-shift-1-swapped',
  name: 'dot-dash-shift 1 (rows swapped)',
  description: 'Same as dot-dash-shift 1 with the pair keys on the top row and dot, commit, dash on the bottom.',
  keys: [
    key(1, 1, el('.-'), { shift: el('..') }),
    key(1, 2, NONE),
    key(1, 3, el('-.'), { shift: el('--') }),
    key(2, 1, el('.'), { shift: el('..') }),
    key(2, 2, COMMIT_SHIFT, { shift: SPACE }),
    key(2, 3, el('-'), { shift: el('--') }),
  ],
};

export const dotDashShift2: LayoutConfig = {
  ...dotDashShift1,
  id: 'dot-dash-shift-2',
  name: 'dot-dash-shift 2',
  description:
    'Like dot-dash-shift 1, with ·· and –– on the bottom row instead of ·– and –·. ' +
    'Two strokes per letter, auto-commit on the second. Commit ends a single · or – (· ⏎ = E, – ⏎ = T); ' +
    'anywhere else it shifts the next stroke: · → ··, – → –– (⏎ · · = S, –– ⏎ · = Z); ⏎ ⏎ is a space. ' +
    'A 500 ms pause cancels an incomplete letter and sends nothing.',
  keys: [
    key(1, 1, el('.'), { shift: el('..') }),
    key(1, 2, COMMIT_SHIFT, { shift: SPACE }),
    key(1, 3, el('-'), { shift: el('--') }),
    key(2, 1, el('..')),
    key(2, 2, NONE),
    key(2, 3, el('--')),
  ],
};

export const dotDashCommit1: LayoutConfig = {
  id: 'dot-dash-commit-1',
  name: 'dot-dash-commit 1',
  family: 'dot-dash-commit',
  description:
    'Any number of strokes per letter; commit ends it (· ⏎ = E, ·– · ⏎ = R, · · · · ⏎ = H). ' +
    'Commit acts on release, so it can be rolled with the last symbol, pressed just before or just after it. ' +
    'Commit on an empty letter is a space (· ⏎ ⏎ = E and a space). A 500 ms pause cancels an incomplete letter.',
  rows: 2,
  cols: 3,
  resolve: 'press',
  strokesPerLetter: 0,
  commitOnEmpty: 'space',
  timeoutMs: 500,
  timeoutAction: 'cancel',
  keys: [
    key(1, 1, el('.')),
    key(1, 2, { type: 'commit', onRelease: true }),
    key(1, 3, el('-')),
    key(2, 1, el('.-')),
    key(2, 2, NONE),
    key(2, 3, el('-.')),
  ],
};

export const dotDashCommit2: LayoutConfig = {
  ...dotDashCommit1,
  id: 'dot-dash-commit-2',
  name: 'dot-dash-commit 2',
  description:
    'dot-dash-commit 1 with the rows swapped: ·–, spare, –· on top; ·, commit, – on the bottom. ' +
    'Any number of strokes per letter, ending on commit, which acts on release (it can roll with the last symbol). ' +
    'Commit on an empty letter is a space. A 500 ms pause cancels an incomplete letter.',
  keys: [
    key(1, 1, el('.-')),
    key(1, 2, NONE),
    key(1, 3, el('-.')),
    key(2, 1, el('.')),
    key(2, 2, { type: 'commit', onRelease: true }),
    key(2, 3, el('-')),
  ],
};

export const dotDashDoubleLast1: LayoutConfig = {
  ...dotDashCommit2,
  id: 'dot-dash-double-last-1',
  name: 'dot-dash-double-last 1',
  family: 'dot-dash-double',
  description:
    'dot-dash-commit 2 plus a double commit on the top middle key: it commits like ⏎ but repeats the last stroke first ' +
    '(· ⏎⏎ = I, – ⏎⏎ = M, ·– ⏎⏎ = ·–·–, –· ⏎⏎ = C, · · ⏎⏎ = S). Both act on release and can roll with the last symbol. ' +
    'On an empty letter ⏎ is a space and ⏎⏎ a backspace; ⏎ and ⏎⏎ pressed together are a return. ' +
    'Pressed first in a letter, ⏎⏎ and ⏎ start modes: hold ⏎⏎ for numbers, ⏎ then · for arrows. ' +
    'A 500 ms pause cancels an incomplete letter.',
  keys: [
    key(1, 1, el('.-')),
    key(1, 2, DOUBLE_LAST),
    key(1, 3, el('-.')),
    key(2, 1, el('.')),
    key(2, 2, { type: 'commit', onRelease: true }),
    key(2, 3, el('-')),
  ],
  // One stroke is the minimum here: E is · rolled with ⏎. Outer keys roll within a
  // row too (– ⏎⏎ · = D is one motion), and an extra stroke costs 1 or its other
  // deductions, not both (· · ⏎⏎ = S is 90%, ·– · ⏎⏎ = L is 80%).
  scoring: { freeKeys: 1, rollSameRow: true, extraKeyStacks: false },
  modes: [NUMBERS, ARROWS],
};

export const dotDashDoubleLast2: LayoutConfig = {
  ...dotDashDoubleLast1,
  scoring: undefined,
  modes: undefined,
  id: 'dot-dash-double-last-2',
  name: 'dot-dash-double-last 2',
  description:
    'dot-dash-double-last 1 with the top row mirrored: –·, ⏎⏎, ·– on top; ·, ⏎, – below. ' +
    'The double commit repeats the last stroke, then commits (· ⏎⏎ = I, –· ⏎⏎ = C). Both commits act on release and can roll with the last symbol. ' +
    'On an empty letter ⏎ is a space and ⏎⏎ a backspace; ⏎ and ⏎⏎ pressed together are a return. ' +
    'A 500 ms pause cancels an incomplete letter.',
  keys: [
    key(1, 1, el('-.')),
    key(1, 2, DOUBLE_LAST),
    key(1, 3, el('.-')),
    key(2, 1, el('.')),
    key(2, 2, { type: 'commit', onRelease: true }),
    key(2, 3, el('-')),
  ],
};

export const dotDashDoubleFirst1: LayoutConfig = {
  ...dotDashDoubleLast1,
  scoring: undefined,
  modes: undefined,
  id: 'dot-dash-double-first-1',
  name: 'dot-dash-double-first 1',
  description:
    'dot-dash-double-last 1, but the double commit repeats the first stroke, right after itself ' +
    '(· ⏎⏎ = I, · – ⏎⏎ = U, – · ⏎⏎ = G, ·– · ⏎⏎ = ·–·–· +). Both commits act on release and can roll with the last symbol. ' +
    'Commit on an empty letter is a space. A 500 ms pause cancels an incomplete letter.',
  keys: dotDashDoubleLast1.keys.map((k) =>
    k.id === 'r1c2' ? { ...k, layers: { base: { type: 'commit', onRelease: true, repeat: 'first' } } } : k,
  ),
};

export const dotDashDoubleAll: LayoutConfig = {
  ...dotDashDoubleLast1,
  scoring: undefined,
  modes: undefined,
  id: 'dot-dash-double-all',
  name: 'dot-dash-double all',
  description:
    'dot-dash-double-last 1, but the double commit repeats the whole letter, not just the last stroke ' +
    '(· ⏎⏎ = I, · · ⏎⏎ = H, – · ⏎⏎ = C, – – ⏎⏎ = ––––, ·– ⏎⏎ = ·–·–). Both commits act on release and can roll with the last symbol. ' +
    'Commit on an empty letter is a space. A 500 ms pause cancels an incomplete letter.',
  keys: dotDashDoubleLast1.keys.map((k) =>
    k.id === 'r1c2' ? { ...k, layers: { base: { type: 'commit', onRelease: true, repeat: 'all' } } } : k,
  ),
};

export const threeKeyBaseline: LayoutConfig = {
  id: 'three-key-baseline',
  name: 'Three-key baseline',
  family: 'baseline',
  description:
    'Reference point: one key per element, ended by commit or a 500 ms pause. No auto-commit, so a letter costs ' +
    'its length + 1 presses, or its length and a pause.',
  rows: 1,
  cols: 3,
  resolve: 'press',
  strokesPerLetter: 0,
  commitOnEmpty: 'space',
  ...TIMEOUT,
  keys: [key(1, 1, el('.')), key(1, 2, COMMIT), key(1, 3, el('-'))],
};

export const chordInversions1: LayoutConfig = {
  id: 'chord-inversions-1',
  name: 'chord inversions 1 (demo)',
  family: 'chord',
  description:
    'Demo of chord resolution: keys collect until all are released. Order matters: · then – is ·–, – then · is –·. ' +
    'Rolling into the commit key commits the letter in the same gesture.',
  rows: 2,
  cols: 3,
  resolve: 'chord',
  strokesPerLetter: 0,
  commitOnEmpty: 'space',
  ...TIMEOUT,
  keys: [
    key(1, 1, el('.')),
    key(1, 2, COMMIT),
    key(1, 3, el('-')),
    key(2, 1, el('..')),
    key(2, 2, { type: 'backspace' }),
    key(2, 3, el('--')),
  ],
  chords: [
    { keys: ['r1c1', 'r1c3'], ordered: true, action: el('.-') },
    { keys: ['r1c3', 'r1c1'], ordered: true, action: el('-.') },
    { keys: ['r1c1', 'r1c2'], ordered: true, action: el('.', true) },
    { keys: ['r1c3', 'r1c2'], ordered: true, action: el('-', true) },
    { keys: ['r1c1', 'r1c3', 'r1c2'], ordered: true, action: el('.-', true) },
    { keys: ['r1c3', 'r1c1', 'r1c2'], ordered: true, action: el('-.', true) },
    { keys: ['r2c1', 'r1c2'], ordered: true, action: el('..', true) },
    { keys: ['r2c3', 'r1c2'], ordered: true, action: el('--', true) },
  ],
};

export const BUILTIN_LAYOUTS: LayoutConfig[] = [dotDashShift1, dotDashShift1Swapped, dotDashShift2, dotDashCommit1, dotDashCommit2, dotDashDoubleLast1, dotDashDoubleLast2, dotDashDoubleFirst1, dotDashDoubleAll, threeKeyBaseline, chordInversions1];
