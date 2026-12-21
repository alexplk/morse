import { pretty } from '../engine/morse';
import { actionFor, activeLayer, commitBranch, heldMods, keyById, modeAction, modeById, type State } from '../engine/interpreter';
import type { Action, KeyDef, LayoutConfig } from '../engine/types';

export function actionLabel(a: Action): string {
  switch (a.type) {
    case 'elements':
      return pretty(a.value) + (a.commit ? '⌄' : '');
    case 'commit':
      return a.repeat ? '︽' : '⌄';
    case 'layer':
      return a.layer === 'shift' ? '⇧' : a.layer;
    case 'modifier':
      return a.layer === 'shift' ? '⇧' : a.layer;
    case 'char':
      return a.value;
    case 'space':
      return '␣';
    case 'backspace':
      return '⌫';
    case 'key':
      return NAV_ARROWS[a.key];
    case 'hold':
      return a.mods.map((m) => MOD_SYMBOLS[m]).join('');
    case 'exit':
      return '✕';
    case 'none':
      return '';
  }
}

export const NAV_ARROWS = { left: '←', right: '→', up: '↑', down: '↓', backspace: '⌫' } as const;
/**
 * A key's label in a mode. Commit and double commit keep their own chevrons when they
 * are the down and up keys, and left and right are chevrons to match.
 */
export function modeKeyLabel(key: KeyDef, a: Action): string {
  if (a.type !== 'key') return actionLabel(a);
  const base = key.layers.base;
  if (base.type === 'commit' && a.key === (base.repeat ? 'up' : 'down')) return actionLabel(base);
  return a.key === 'left' ? '‹' : a.key === 'right' ? '›' : actionLabel(a);
}
export const MOD_SYMBOLS = { shift: '⇧', cmd: '⌘', alt: '⌥', ctrl: '⌃' } as const;

export function actionName(a: Action): string {
  switch (a.type) {
    case 'elements':
      return a.value.replace(/\./g, 'dot ').replace(/-/g, 'dash ').trim().replace(/ /g, '-') + (a.commit ? ' + commit' : '');
    case 'commit':
      if (a.repeat) return 'double commit';
      return a.whenEmpty ? `commit · first: ${actionName(a.whenEmpty)}` : 'commit';
    case 'layer':
      return `${a.layer} · ${a.scope}`;
    case 'modifier':
      return `${a.layer} · ${a.mode}`;
    case 'char':
      return `char ${a.value}`;
    case 'key':
      return a.key;
    case 'hold':
      return `modifiers by presses: ${a.mods.join(', ')}`;
    case 'exit':
      return 'exit mode';
    case 'none':
      return '';
    default:
      return a.type;
  }
}

export const keyLabel = (key: KeyDef, layer = 'base'): string =>
  key.label && layer === 'base' ? key.label : actionLabel(key.layers[layer] ?? key.layers.base);

export const keyLabelById = (layout: LayoutConfig, id: string): string => {
  const key = keyById(layout, id);
  return key ? keyLabel(key) : id;
};

/** "KeyJ" → "J", "Digit1" → "1". */
export const bindLabel = (code: string): string =>
  code.replace(/^Key/, '').replace(/^Digit/, '').replace(/^Numpad/, 'Num ').replace('Semicolon', ';').replace('Space', '␣');

export const keyName = (key: KeyDef): string => `R${key.row}C${key.col}`;

/** Short word for what an action does, for the small label under a key. */
export function shortName(a: Action): string {
  switch (a.type) {
    case 'elements':
      return actionName(a);
    case 'layer':
    case 'modifier':
      return a.layer;
    case 'char':
      return a.value;
    case 'key':
      return a.key;
    case 'hold':
      return a.mods.map((m, i) => `${1 << i}${MOD_SYMBOLS[m]}`).join(' ');
    case 'exit':
      return 'exit';
    case 'none':
      return '';
    default:
      return a.type;
  }
}

/** Layer a key arms when it is pressed first: a layer action, or commit's whenEmpty layer action. */
function armsLayer(a: Action): string | null {
  if (a.type === 'layer') return a.layer;
  if (a.type === 'commit' && a.whenEmpty?.type === 'layer') return a.whenEmpty.layer;
  return null;
}

export interface KeyFace {
  main: string;
  sub: string;
  /** Showing a non-base layer (drawn in the mode colour). */
  mode: boolean;
  /** This key armed the active mode (drawn pressed, in the mode colour). */
  latched: boolean;
}

/** What a key shows: what it would do if pressed now. Without state, its base face. */
export function keyFace(layout: LayoutConfig, key: KeyDef, state?: State): KeyFace {
  const alts = (): string =>
    Object.entries(key.layers)
      .filter(([name]) => name !== 'base')
      .map(([name, a]) => (name === 'shift' ? actionLabel(a) : `${name} ${actionLabel(a)}`))
      .join('  ');
  if (!state) {
    const base = key.layers.base;
    return { main: keyLabel(key), sub: base.type === 'elements' ? alts() || shortName(base) : shortName(base), mode: false, latched: false };
  }

  // In a mode every key shows what it does there.
  const mode = modeById(layout, state.mode);
  if (mode) {
    const a = modeAction(mode, key.id, heldMods(layout, state));
    const prefix = state.prefix === key.id;
    return { main: prefix ? '' : modeKeyLabel(key, a), sub: prefix ? mode.name : shortName(a), mode: true, latched: prefix };
  }

  const layer = activeLayer(layout, state);
  const action = actionFor(key, layer);
  const arms = armsLayer(key.layers.base);
  if (arms && layer === arms && (state.oneShot === arms || state.letterLayer === arms)) {
    return { main: actionLabel({ type: 'layer', layer: arms, scope: 'stroke' }), sub: `${arms} • ${shortName(action)}`, mode: true, latched: true };
  }

  // The key that arms a mode names what it does (shift / commit).
  if (arms) {
    const now = action.type === 'commit' ? commitBranch(action, state) : action;
    return { main: actionLabel(now), sub: shortName(now), mode: false, latched: false };
  }
  // Other keys: main function in the centre, small text for the shift function;
  // inside a mode, the function in that mode in the centre and no small text.
  if (layer !== 'base') {
    return { main: actionLabel(action), sub: '', mode: key.layers[layer] !== undefined, latched: false };
  }
  return { main: keyLabel(key), sub: alts(), mode: false, latched: false };
}
