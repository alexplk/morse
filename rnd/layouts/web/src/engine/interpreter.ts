// Keypad interpreter: a pure reducer from (layout, state, key event) to
// (new state, emitted text, notes). No timing, no I/O, no closures kept in
// state, so it maps 1:1 onto a C++ struct + function for the ESP32/nRF52 build.

import { decode, pretty } from './morse';
import type { Action, GestureEvent, KeyDef, KeyEvent, KeyMod, LayoutConfig, ModeDef, NavKey, WaitEvent } from './types';

/** Longest buffer before a letter is force-committed (longest Morse code is 7). */
export const MAX_CODE = 7;
/** Emitted when a committed buffer is not a Morse code. */
export const UNKNOWN = '#';
/** Emitted for "delete previous character". */
export const BACKSPACE = '\b';

/** Emitted for keys that aren't characters. The firmware maps them to HID key codes. */
export const NAV_CODES: Record<NavKey, string> = {
  left: '\x01',
  right: '\x02',
  up: '\x03',
  down: '\x04',
  backspace: '\b',
};
/** Keyboard modifier bits. A key sent with modifiers is preceded by the code 0x10 | bits. */
export const MOD_BITS: Record<KeyMod, number> = { shift: 1, cmd: 2, alt: 4, ctrl: 8 };
export const isModPrefix = (ch: string) => ch.charCodeAt(0) > 0x10 && ch.charCodeAt(0) <= 0x1f;
export const navKeyOf = (ch: string): NavKey | undefined =>
  (Object.keys(NAV_CODES) as NavKey[]).find((k) => NAV_CODES[k] === ch);

export interface State {
  /** Pending Morse elements of the current letter. */
  buffer: string;
  /** Strokes that went into the current letter. */
  strokes: number;
  /** Held key ids, kept in layout key order. */
  held: string[];
  /** Layer armed by tapping a modifier, used by the next stroke. */
  oneShot: string | null;
  /** Key whose `layer` action armed the one-shot: while it stays down, the layer holds for every stroke. */
  oneShotKey: string | null;
  /** A stroke used the one-shot while its key was held (so releasing the key ends it). */
  oneShotUsed: boolean;
  /** Layer armed for the rest of the current letter (a `layer` action with scope letter). */
  letterLayer: string | null;
  /** Layer the last stroke of the current letter was taken in. */
  lastLayer: string;
  /** Elements the last stroke of the current letter added (for a repeat-last commit). */
  lastStroke: string;
  /** Elements the first stroke of the current letter added (for a repeat-first commit). */
  firstStroke: string;
  /** Modifier key that is down with no other key pressed since (candidate for a tap). */
  modAlone: string | null;
  /** chord mode: non-modifier keys of the chord in press order. */
  chord: string[];
  /** chord mode: layer active when the chord started. */
  chordLayer: string;
  /** Two on-release commit keys went down together: armed until the first comes up, then done. */
  together: 'armed' | 'done' | null;
  /** The mode that is on (LayoutConfig.modes id). */
  mode: string | null;
  /** On-release commit key pressed first in a letter, while it is down: it can start a mode. */
  prefix: string | null;
  /** The prefix switched a mode on with the key after it, so coming up it types nothing. */
  prefixUsed: boolean;
  /** The `hold` key whose presses are being counted (held now, or tapped and waiting for the next press). */
  modKey: string | null;
  /** Presses of modKey in a row, the current one included. */
  modCount: number;
}

export const initialState = (): State => ({
  buffer: '',
  strokes: 0,
  held: [],
  oneShot: null,
  oneShotKey: null,
  oneShotUsed: false,
  letterLayer: null,
  lastLayer: 'base',
  lastStroke: '',
  firstStroke: '',
  modAlone: null,
  chord: [],
  chordLayer: 'base',
  together: null,
  mode: null,
  prefix: null,
  prefixUsed: false,
  modKey: null,
  modCount: 0,
});

export interface StepResult {
  state: State;
  /** Text emitted by this event (may contain BACKSPACE). */
  out: string;
  /** Human-readable account of what happened, for the event log. */
  notes: string[];
}

export const isWait = (e: GestureEvent): e is WaitEvent => 'wait' in e;

/** Something the timeout would act on: an incomplete letter, an armed layer or a tapped modifier. */
export const hasPending = (s: State): boolean =>
  s.buffer !== '' || s.oneShot !== null || s.letterLayer !== null || s.modKey !== null;

/** Whether the timeout can fire now: it is enabled, something is pending, and no key is held. */
export const canExpire = (layout: LayoutConfig, s: State): boolean =>
  (layout.timeoutMs ?? 0) > 0 && s.held.length === 0 && hasPending(s);

/** Nothing typed and no layer armed in the current letter (when commit's whenEmpty applies). */
export const isLetterEmpty = (s: State): boolean => s.buffer === '' && s.oneShot === null && s.letterLayer === null;

/**
 * What a commit action does in this state: `whenEmpty` on an empty letter,
 * `whenShifted` right after a shifted stroke, `whenLonger` when the buffer holds more than
 * `maxElements`, otherwise itself.
 */
export function commitBranch(action: Action & { type: 'commit' }, s: State): Action {
  if (action.whenEmpty && isLetterEmpty(s)) return action.whenEmpty;
  if (action.whenShifted && s.buffer !== '' && s.lastLayer !== 'base' && s.oneShot === null) return action.whenShifted;
  if (action.whenLonger && action.maxElements !== undefined && s.buffer.length > action.maxElements && s.oneShot === null)
    return action.whenLonger;
  return action;
}

export const isIdle = (s: State): boolean =>
  s.buffer === '' &&
  s.held.length === 0 &&
  s.oneShot === null &&
  s.letterLayer === null &&
  s.chord.length === 0 &&
  s.mode === null &&
  s.modKey === null;

export const modeById = (layout: LayoutConfig, id: string | null): ModeDef | undefined =>
  id === null ? undefined : layout.modes?.find((m) => m.id === id);

/** What the key does now: its action in the mode that is on, or in the active layer. */
export function currentAction(layout: LayoutConfig, s: State, key: KeyDef): Action {
  const mode = modeById(layout, s.mode);
  if (mode) return modeAction(mode, key.id, heldMods(layout, s));
  return actionFor(key, activeLayer(layout, s));
}

// ---------------------------------------------------------------------------

const indexCache = new WeakMap<LayoutConfig, Map<string, { key: KeyDef; order: number }>>();

function index(layout: LayoutConfig) {
  let idx = indexCache.get(layout);
  if (!idx) {
    idx = new Map(layout.keys.map((key, order) => [key.id, { key, order }]));
    indexCache.set(layout, idx);
  }
  return idx;
}

export const keyById = (layout: LayoutConfig, id: string): KeyDef | undefined => index(layout).get(id)?.key;

export const keyByBind = (layout: LayoutConfig, code: string): KeyDef | undefined =>
  layout.keys.find((k) => k.bind === code);

export function modifierOf(key: KeyDef) {
  const a = key.layers.base;
  return a.type === 'modifier' ? a : null;
}

export function actionFor(key: KeyDef, layer: string): Action {
  return key.layers[layer] ?? key.layers.base;
}

export function describeAction(a: Action): string {
  switch (a.type) {
    case 'elements':
      return `${pretty(a.value)}${a.commit ? ' + commit' : ''}`;
    case 'commit':
      return a.repeat ? `double commit (${a.repeat})` : a.pad ? `commit, padded to ${a.pad}` : 'commit';
    case 'layer':
      return `${a.layer} for the ${a.scope}`;
    case 'modifier':
      return `${a.layer} (${a.mode})`;
    case 'char':
      return a.value === '\n' ? 'return' : `"${a.value}"`;
    case 'space':
      return 'space';
    case 'backspace':
      return 'backspace';
    case 'key':
      return a.key;
    case 'hold':
      return `modifiers by presses (${a.mods.join(', ')})`;
    case 'exit':
      return 'exit mode';
    case 'none':
      return 'nothing';
  }
}

/** Layer from held modifiers (last one wins), ignoring one-shots. */
function heldLayer(layout: LayoutConfig, held: string[]): string | null {
  let layer: string | null = null;
  for (const id of held) {
    const key = keyById(layout, id);
    const mod = key && modifierOf(key);
    if (mod) layer = mod.layer;
  }
  return layer;
}

/** Layer the current layout state reports, without consuming anything. */
export function activeLayer(layout: LayoutConfig, s: State): string {
  return heldLayer(layout, s.held) ?? s.oneShot ?? s.letterLayer ?? 'base';
}

function clearOneShot(s: State) {
  s.oneShot = null;
  s.oneShotKey = null;
  s.oneShotUsed = false;
}

/** Layer for a stroke starting now; consumes an armed one-shot unless the key that armed it is held. */
function takeLayer(ctx: Ctx): string {
  const { layout, s } = ctx;
  const held = heldLayer(layout, s.held);
  if (held) return held;
  if (s.oneShot) {
    const layer = s.oneShot;
    if (s.oneShotKey && s.held.includes(s.oneShotKey)) {
      s.oneShotUsed = true;
      return layer;
    }
    clearOneShot(s);
    note(ctx, () => `one-shot ${layer} used`);
    return layer;
  }
  return s.letterLayer ?? 'base';
}

interface Ctx {
  layout: LayoutConfig;
  s: State;
  /** Key whose event is being handled, if any. */
  keyId: string | null;
  /** Layer the current stroke is taken in. */
  layer: string;
  out: string;
  notes: string[];
  trace: boolean;
}

function note(ctx: Ctx, text: () => string) {
  if (ctx.trace) ctx.notes.push(text());
}

function emit(ctx: Ctx, text: string) {
  ctx.out += text;
}

/** The letter is over (sent or abandoned): reset everything that belongs to it. */
function endLetter(s: State) {
  s.buffer = '';
  s.strokes = 0;
  s.letterLayer = null;
  s.lastLayer = 'base';
  s.lastStroke = '';
  s.firstStroke = '';
}

function commit(ctx: Ctx, reason: string) {
  const { s } = ctx;
  if (s.buffer === '') {
    endLetter(s);
    if (ctx.layout.commitOnEmpty === 'space') {
      note(ctx, () => 'empty commit → space');
      emit(ctx, ' ');
    } else {
      note(ctx, () => 'nothing to commit');
    }
    return;
  }
  const ch = decode(s.buffer);
  note(ctx, () => `${reason} ${pretty(s.buffer)} → ${ch ?? `${UNKNOWN} (not Morse)`}`);
  emit(ctx, ch ?? UNKNOWN);
  endLetter(s);
}

function flush(ctx: Ctx) {
  if (ctx.s.buffer !== '') commit(ctx, 'flush');
}

function apply(ctx: Ctx, action: Action) {
  const { s, layout } = ctx;
  switch (action.type) {
    case 'elements': {
      if (s.buffer === '') s.firstStroke = action.value;
      s.buffer += action.value;
      s.strokes += 1;
      s.lastLayer = ctx.layer;
      s.lastStroke = action.value;
      const of = layout.strokesPerLetter > 0 ? `${s.strokes}/${layout.strokesPerLetter}` : `${s.strokes}`;
      note(ctx, () => `buffer ${pretty(s.buffer)} (stroke ${of})`);
      if (action.commit) commit(ctx, 'commit');
      else if (layout.strokesPerLetter > 0 && s.strokes >= layout.strokesPerLetter) commit(ctx, 'auto-commit');
      else if (s.buffer.length >= MAX_CODE) commit(ctx, 'overflow');
      return;
    }
    case 'commit':
      {
        const branch = commitBranch(action, s);
        if (branch !== action) {
          note(ctx, () => (branch === action.whenEmpty ? 'first in letter' : 'after a shifted stroke'));
          apply(ctx, branch);
        } else {
          if (action.pad && s.buffer !== '' && s.buffer.length < action.pad) {
            const fill = s.buffer.endsWith('.') ? '-' : '.';
            s.buffer += fill.repeat(action.pad - s.buffer.length);
            note(ctx, () => `pad → ${pretty(s.buffer)}`);
          }
          if (action.repeat && s.buffer !== '') {
            const again = action.repeat === 'all' ? s.buffer : action.repeat === 'first' ? s.firstStroke : s.lastStroke;
            s.buffer = action.repeat === 'first' ? again + s.buffer : s.buffer + again;
            note(ctx, () => `repeat ${pretty(again)} → ${pretty(s.buffer)}`);
          }
          commit(ctx, action.repeat ? 'double commit' : 'commit');
        }
      }
      return;
    case 'layer':
      if (action.scope === 'stroke') {
        s.oneShot = action.layer;
        s.oneShotKey = ctx.keyId && s.held.includes(ctx.keyId) ? ctx.keyId : null;
        s.oneShotUsed = false;
      } else {
        s.letterLayer = action.layer;
      }
      note(ctx, () => `${action.layer} for the ${action.scope}`);
      return;
    case 'char':
      flush(ctx);
      endLetter(s);
      emit(ctx, action.value);
      return;
    case 'space':
      flush(ctx);
      endLetter(s);
      emit(ctx, ' ');
      return;
    case 'backspace':
      if (hasPending(s)) {
        note(ctx, () => `cancel ${pretty(s.buffer) || 'letter'}`);
        endLetter(s);
        clearOneShot(s);
      } else {
        emit(ctx, BACKSPACE);
      }
      return;
    case 'key': {
      flush(ctx);
      const bits = heldMods(layout, s);
      emit(ctx, (bits ? String.fromCharCode(0x10 | bits) : '') + NAV_CODES[action.key]);
      return;
    }
    case 'exit':
      note(ctx, () => `${modeById(layout, s.mode)?.name ?? 'mode'} off`);
      s.mode = null;
      s.modKey = null;
      s.modCount = 0;
      return;
    case 'hold':
    case 'modifier':
    case 'none':
      return;
  }
}

/** Keyboard modifiers held now: the counted `hold` key, if it is down. */
export function heldMods(layout: LayoutConfig, s: State): number {
  const a = s.modKey && s.held.includes(s.modKey) ? modeById(layout, s.mode)?.keys[s.modKey] : undefined;
  if (a?.type !== 'hold') return 0;
  return a.mods.reduce((bits, m, i) => (s.modCount & (1 << i) ? bits | MOD_BITS[m] : bits), 0);
}

/** A key's action in a mode: `whenModified` while a modifier is held, else `keys`. */
export const modeAction = (mode: ModeDef, id: string, mods: number): Action =>
  (mods ? mode.whenModified?.[id] : undefined) ?? mode.keys[id] ?? { type: 'none' };

function findChord(layout: LayoutConfig, ids: string[], layer: string) {
  const chords = layout.chords ?? [];
  const inLayer = (layerOf: string | undefined) => (layerOf ?? 'base') === layer;
  const ordered = chords.find(
    (c) => c.ordered && inLayer(c.layer) && c.keys.length === ids.length && c.keys.every((k, i) => k === ids[i]),
  );
  if (ordered) return ordered;
  const sorted = [...ids].sort().join('+');
  return chords.find((c) => !c.ordered && inLayer(c.layer) && [...c.keys].sort().join('+') === sorted);
}

function resolveChord(ctx: Ctx) {
  const { s, layout } = ctx;
  const ids = s.chord;
  const layer = s.chordLayer;
  ctx.layer = layer;
  s.chord = [];
  s.chordLayer = 'base';

  const def = findChord(layout, ids, layer) ?? (layer !== 'base' ? findChord(layout, ids, 'base') : undefined);
  let action: Action | undefined = def?.action;
  if (!action && ids.length === 1) action = actionFor(keyById(layout, ids[0])!, layer);
  const name = ids.join(' → ');
  if (!action) {
    note(ctx, () => `unmapped chord ${name}`);
    return;
  }
  note(ctx, () => `${ids.length > 1 ? 'chord' : 'tap'} ${name}${layer !== 'base' ? ` [${layer}]` : ''}: ${describeAction(action)}`);
  apply(ctx, action);
}

/** The key's on-release commit action, if it has one. */
function releaseCommit(key: KeyDef): (Action & { type: 'commit' }) | null {
  const a = key.layers.base;
  return a.type === 'commit' && a.onRelease ? a : null;
}

/** Two on-release commit keys went down together: act once, when the first comes up. Returns whether it handled the release. */
function togetherUp(ctx: Ctx, action: Action & { type: 'commit' }): boolean {
  const { s, layout } = ctx;
  if (s.together === 'armed') {
    s.together = 'done';
    const other = s.held.map((id) => releaseCommit(keyById(layout, id)!)).find((a) => a?.together);
    const both = action.together ?? other?.together;
    note(ctx, () => `together: ${both ? describeAction(both) : 'nothing'}`);
    if (both) apply(ctx, both);
    return true;
  }
  if (s.together === 'done') {
    if (!s.held.some((id) => releaseCommit(keyById(layout, id)!))) s.together = null;
    note(ctx, () => 'released (already acted together)');
    return true;
  }
  return false;
}

/** An on-release commit key pressed first in a letter, nothing else down, and modes start with it. */
const startsPrefix = (layout: LayoutConfig, s: State, key: KeyDef) =>
  isLetterEmpty(s) &&
  s.held.length === 1 &&
  s.mode === null &&
  (layout.modes ?? []).some((m) => m.enter.prefix === key.id);

/** A key went down while a mode is on. */
function modeDown(ctx: Ctx, mode: ModeDef, key: KeyDef) {
  const { s, layout } = ctx;
  // In a held mode the other commit key still pairs with the prefix (⏎ and ⏎⏎ together).
  const commitKey = releaseCommit(key);
  if (mode.until === 'release' && commitKey && s.prefix && key.id !== s.prefix) {
    const prefix = releaseCommit(keyById(layout, s.prefix)!);
    if ((commitKey.together || prefix?.together) && s.together === null) {
      s.together = 'armed';
      note(ctx, () => 'commit keys together');
    }
    return;
  }
  const action = modeAction(mode, key.id, heldMods(layout, s));
  if (action.type === 'hold') {
    s.modCount = s.modKey === key.id ? s.modCount + 1 : 1;
    s.modKey = key.id;
    s.modAlone = key.id;
    note(ctx, () => `[${mode.name}] press ${s.modCount}: modifiers ${heldMods(layout, s)}`);
    return;
  }
  note(ctx, () => `[${mode.name}] ${describeAction(action)}`);
  s.modAlone = null;
  // A key pressed with the modifier key up ends the count.
  if (s.modKey && !s.held.includes(s.modKey)) {
    s.modKey = null;
    s.modCount = 0;
  }
  ctx.layer = 'base';
  apply(ctx, action);
}

/** A key came up while a mode is on (not the prefix). */
function modeUp(ctx: Ctx, mode: ModeDef, key: KeyDef) {
  const { s } = ctx;
  const commitKey = releaseCommit(key);
  if (mode.until === 'release' && commitKey && togetherUp(ctx, commitKey)) return;
  if (mode.keys[key.id]?.type !== 'hold' || s.modKey !== key.id) return;
  if (s.modAlone === key.id) {
    note(ctx, () => `tapped ${s.modCount}: press again to count on`);
  } else {
    // It held modifiers for other keys: the count starts over.
    s.modKey = null;
    s.modCount = 0;
  }
  s.modAlone = null;
}

/** The prefix came up: end a held mode (typing what it collected), or act as its own commit. */
function releasePrefix(ctx: Ctx, key: KeyDef) {
  const { s, layout } = ctx;
  const action = releaseCommit(key)!;
  const mode = modeById(layout, s.mode);
  const used = s.prefixUsed;
  s.prefix = null;
  s.prefixUsed = false;
  if (mode?.until === 'release') {
    s.mode = null;
    s.modKey = null;
    s.modCount = 0;
    note(ctx, () => `${mode.name} off`);
  }
  if (togetherUp(ctx, action)) return;
  if (mode?.until === 'release') {
    if (s.buffer !== '') apply(ctx, mode.onRelease ?? { type: 'commit' });
    else if (!used) apply(ctx, action);
    return;
  }
  if (used) return; // switched a persistent mode on
  apply(ctx, action);
}

/** Apply one key event. `trace` = false skips building notes (used by the analyzer's search). */
export function step(layout: LayoutConfig, state: State, ev: KeyEvent, trace = true): StepResult {
  const s: State = { ...state, held: [...state.held], chord: [...state.chord] };
  const ctx: Ctx = { layout, s, keyId: ev.key, layer: 'base', out: '', notes: [], trace };
  const key = keyById(layout, ev.key);
  if (!key) return { state, out: '', notes: [`unknown key ${ev.key}`] };
  const mod = modifierOf(key);

  if (ev.down) {
    if (s.held.includes(key.id)) return { state, out: '', notes: ['already down (repeat ignored)'] };
    const idx = index(layout);
    s.held.push(key.id);
    s.held.sort((a, b) => idx.get(a)!.order - idx.get(b)!.order);

    // The key after a prefix can switch a mode on (and does nothing else).
    if (s.prefix && !s.prefixUsed && s.buffer === '' && key.id !== s.prefix) {
      const trigger = layout.modes?.find((m) => m.enter.prefix === s.prefix && m.enter.key === key.id);
      if (trigger) {
        s.mode = trigger.id;
        s.prefixUsed = true;
        note(ctx, () => `${trigger.name} on`);
        return { state: s, out: ctx.out, notes: ctx.notes };
      }
    }
    const mode = modeById(layout, s.mode);
    if (mode) {
      modeDown(ctx, mode, key);
      return { state: s, out: ctx.out, notes: ctx.notes };
    }

    if (mod) {
      s.modAlone = mod.mode === 'hold' ? null : key.id;
      note(ctx, () => `${mod.layer} held`);
      return { state: s, out: ctx.out, notes: ctx.notes };
    }
    s.modAlone = null;

    if (layout.resolve === 'chord') {
      if (s.chord.length === 0) s.chordLayer = takeLayer(ctx);
      s.chord.push(key.id);
      note(ctx, () => `chord ${s.chord.join(' → ')}`);
    } else {
      const layer = takeLayer(ctx);
      ctx.layer = layer;
      const action = actionFor(key, layer);
      if (action.type === 'commit' && action.onRelease && startsPrefix(layout, s, key)) {
        s.prefix = key.id;
        s.prefixUsed = false;
        const held = layout.modes?.find((m) => m.enter.prefix === key.id && !m.enter.key);
        if (held) s.mode = held.id;
        note(ctx, () => (held ? `${held.name} on while held` : 'commit on release, or a mode'));
      } else if (action.type === 'commit' && action.onRelease) {
        const other = s.held.find((id) => id !== key.id && releaseCommit(keyById(layout, id)!));
        if (other && (action.together || releaseCommit(keyById(layout, other)!)?.together) && s.together === null) {
          s.together = 'armed';
          note(ctx, () => 'commit keys together');
        } else {
          note(ctx, () => 'commit on release');
        }
      } else {
        note(ctx, () => `${layer !== 'base' ? `[${layer}] ` : ''}${describeAction(action)}`);
        apply(ctx, action);
      }
    }
  } else {
    if (!s.held.includes(key.id)) return { state, out: '', notes: ['was not down'] };
    s.held = s.held.filter((id) => id !== key.id);

    if (mod) {
      if (s.modAlone === key.id) {
        s.modAlone = null;
        const was = s.oneShot;
        clearOneShot(s);
        if (was !== mod.layer) s.oneShot = mod.layer;
        note(ctx, () => s.oneShot ? `one-shot ${mod.layer} armed` : `one-shot ${mod.layer} cancelled`);
      } else {
        note(ctx, () => `${mod.layer} released`);
      }
    } else if (key.id === s.oneShotKey) {
      const layer = s.oneShot;
      if (s.oneShotUsed) {
        clearOneShot(s);
        note(ctx, () => `${layer} released`);
      } else {
        s.oneShotKey = null; // tapped: stays armed for the next stroke
        note(ctx, () => `${layer} for the next stroke`);
      }
    } else if (layout.resolve === 'press' && key.id === s.prefix) {
      releasePrefix(ctx, key);
    } else if (layout.resolve === 'press' && modeById(layout, s.mode)) {
      modeUp(ctx, modeById(layout, s.mode)!, key);
    } else if (layout.resolve === 'press' && releaseCommit(key)) {
      const action = releaseCommit(key)!;
      if (!togetherUp(ctx, action)) apply(ctx, action);
    } else if (layout.resolve === 'chord') {
      const stillDown = s.held.some((id) => !modifierOf(keyById(layout, id)!));
      if (!stillDown && s.chord.length > 0) resolveChord(ctx);
      else if (stillDown) note(ctx, () => 'waiting for chord release');
    }
  }
  return { state: s, out: ctx.out, notes: ctx.notes };
}

/**
 * The layout's timeout elapsed since the last event. The caller owns the clock:
 * the device calls this when millis() - lastEvent >= timeoutMs.
 */
export function expire(layout: LayoutConfig, state: State, trace = true): StepResult {
  if (!canExpire(layout, state)) return { state, out: '', notes: [] };
  const s: State = { ...state, held: [...state.held], chord: [...state.chord] };
  const ctx: Ctx = { layout, s, keyId: null, layer: 'base', out: '', notes: [], trace };
  if (s.oneShot) {
    note(ctx, () => `one-shot ${s.oneShot} dropped`);
    clearOneShot(s);
  }
  if (s.modKey) {
    note(ctx, () => 'modifier count dropped');
    s.modKey = null;
    s.modCount = 0;
  }
  if (s.buffer !== '') {
    if (layout.timeoutAction === 'cancel') {
      note(ctx, () => `timeout: cancel ${pretty(s.buffer)}${s.letterLayer ? ` [${s.letterLayer}]` : ''}`);
      endLetter(s);
    } else {
      commit(ctx, 'timeout');
    }
  } else if (s.letterLayer) {
    note(ctx, () => `timeout: ${s.letterLayer} dropped`);
    endLetter(s);
  }
  return { state: s, out: ctx.out, notes: ctx.notes };
}

/** step() or expire(), whichever the gesture event calls for. */
export const feed = (layout: LayoutConfig, state: State, ev: GestureEvent, trace = true): StepResult =>
  isWait(ev) ? expire(layout, state, trace) : step(layout, state, ev, trace);

/** Run a whole event sequence from the initial state; handy for tests and the cheat sheet. */
export function run(layout: LayoutConfig, events: GestureEvent[]): { state: State; text: string } {
  let state = initialState();
  let text = '';
  for (const ev of events) {
    const r = feed(layout, state, ev);
    state = r.state;
    text = applyOutput(text, r.out);
  }
  return { state, text };
}

export function applyOutput(text: string, out: string): string {
  for (const ch of out) {
    if (ch !== BACKSPACE) {
      text += ch;
      continue;
    }
    // Backspace with modifiers, as on a Mac: option deletes a word, command the line.
    let mods = 0;
    if (text && isModPrefix(text[text.length - 1])) {
      mods = text.charCodeAt(text.length - 1) & 0x0f;
      text = text.slice(0, -1);
    }
    if (mods & MOD_BITS.cmd) text = text.slice(0, text.lastIndexOf('\n') + 1);
    else if (mods & MOD_BITS.alt) text = text.replace(/\S*\s*$/, '');
    else {
      // A key with modifiers goes as one.
      const cut = text.length >= 2 && isModPrefix(text[text.length - 2]) ? 2 : 1;
      text = text.slice(0, -cut);
    }
  }
  return text;
}

/** Output text split into characters and non-character keys (with their modifier bits). */
export function outputTokens(text: string): ({ ch: string } | { key: NavKey; mods: number })[] {
  const tokens: ({ ch: string } | { key: NavKey; mods: number })[] = [];
  let mods = 0;
  for (const ch of text) {
    if (isModPrefix(ch)) mods = ch.charCodeAt(0) & 0x0f;
    else {
      const key = navKeyOf(ch);
      tokens.push(key ? { key, mods } : { ch });
      mods = 0;
    }
  }
  return tokens;
}
