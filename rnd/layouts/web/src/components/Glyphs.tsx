import type { ReactNode } from 'react';

/**
 * Key glyphs drawn as icons. Labels and descriptions stay plain strings with these
 * characters in them (fonts draw them unevenly, so <Glyphs> swaps in a picture):
 * ⌄ commit, ︽ double commit, ‹ › left and right in arrows mode. Commit is also the
 * down key there and double commit the up key, hence chevrons.
 */
const PATHS: Record<string, { d: string; name: string }> = {
  '⌄': { d: 'M5 9l7 7 7-7', name: 'commit' },
  '︽': { d: 'M5 12l7-7 7 7M5 20l7-7 7 7', name: 'double commit' },
  '‹': { d: 'M15 5l-7 7 7 7', name: 'left' },
  '›': { d: 'M9 5l7 7-7 7', name: 'right' },
};

export function Glyphs({ text }: { text: string }): ReactNode {
  return text.split(/([⌄︽‹›])/).map((part, i) => {
    const glyph = PATHS[part];
    return glyph ? (
      <svg key={i} className="glyph" viewBox="0 0 24 24" role="img" aria-label={glyph.name}>
        <path d={glyph.d} />
      </svg>
    ) : (
      part
    );
  });
}
