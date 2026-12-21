import { useRef } from 'react';
import type { State } from '../engine/interpreter';
import type { LayoutConfig } from '../engine/types';
import { Glyphs } from './Glyphs';
import { actionName, bindLabel, keyFace, keyName } from './labels';

interface Props {
  layout: LayoutConfig;
  pressed?: ReadonlySet<string>;
  /** Live interpreter state: keys then show what they would do if pressed now. */
  state?: State;
  /** Presses per key, for heatmaps. */
  heat?: Record<string, number>;
  onDown?: (id: string) => void;
  onUp?: (id: string) => void;
  size?: 'normal' | 'small';
}

/** Morse dots as bullets on keys: the middle dot is too small at key sizes. */
const bold = (text: string) => text.replace(/·/g, '•');
/** Pure dot/dash labels get wide letter spacing so the elements don't blur together. */
const morseClass = (text: string) => (/^[·•–-]+$/.test(text) ? ' morse' : '');

export function KeyGrid({ layout, pressed, state, heat, onDown, onUp, size = 'normal' }: Props) {
  // Pointer presses that latched a key (alt-click) must not release it on pointer-up.
  const latched = useRef(new Set<number>());
  const maxHeat = heat ? Math.max(1, ...Object.values(heat)) : 1;
  const totalHeat = heat ? Object.values(heat).reduce((a, b) => a + b, 0) : 0;

  return (
    <div
      className={`keygrid keygrid-${size}`}
      style={{ gridTemplateColumns: `repeat(${layout.cols}, 1fr)`, gridTemplateRows: `repeat(${layout.rows}, auto)` }}
    >
      {layout.keys.map((key) => {
        const isDown = pressed?.has(key.id) ?? false;
        const face = keyFace(layout, key, state);
        const h = heat ? (heat[key.id] ?? 0) : 0;
        const classes = ['key', `finger-${key.finger}`];
        if (isDown) classes.push('down');
        if (face.mode) classes.push('layered');
        if (face.latched) classes.push('latched');
        if (heat) classes.push('heat');
        return (
          <button
            key={key.id}
            type="button"
            tabIndex={-1}
            className={classes.join(' ')}
            style={{
              gridRow: key.row,
              gridColumn: key.col,
              ...(heat ? { ['--heat' as string]: (h / maxHeat).toFixed(3) } : {}),
            }}
            title={`${keyName(key)} · ${key.finger} finger · ${actionName(key.layers.base)}`}
            onPointerDown={(e) => {
              if (!onDown) return;
              e.preventDefault();
              if (e.altKey) {
                latched.current.add(e.pointerId);
                if (isDown) onUp?.(key.id);
                else onDown(key.id);
                return;
              }
              (e.currentTarget as HTMLElement).setPointerCapture(e.pointerId);
              onDown(key.id);
            }}
            onPointerUp={(e) => {
              if (latched.current.delete(e.pointerId)) return;
              if (isDown) onUp?.(key.id);
            }}
          >
            <span className="key-id">{keyName(key)}</span>
            {key.bind && <span className="key-bind">{bindLabel(key.bind)}</span>}
            <span className={`key-main${morseClass(face.main)}`}><Glyphs text={bold(face.main)} /></span>
            <span className={`key-sub${heat ? '' : morseClass(face.sub)}`}>
              {heat ? `${h} · ${totalHeat ? Math.round((100 * h) / totalHeat) : 0}%` : <Glyphs text={bold(face.sub)} />}
            </span>
          </button>
        );
      })}
    </div>
  );
}
