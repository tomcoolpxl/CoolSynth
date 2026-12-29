# Sketches

A sketch is the first of three steps for a new part of the screen: a sketch, then a mock-up in the real page, then the build.
It shows what goes where and how large, in labelled blocks at true size, before anything is drawn properly.
The designer and the owner compare sketches; the one approved becomes a mock-up.

A sketch is one small HTML file of blocks.
The real page shows it in the window's frame: 1280 by 987, the real title bar at the top, the real hint line and keys at the foot, the blocks in the middle.
Both looks work: Ice by default, Fresh with `theme=fresh` in the address.

[example.html](example.html) beside this file has every kind of block once.

## Where sketches go

The designer's sketches go in his hand-over folder, `docs/design/prototyping/prototypes/<yyyy-mm-dd>-<short-name>/` (../README.md).
The lead's sketches of a real question go in a folder of their own, `docs/design/mockups/<name>-<yyyy-mm-dd>/`, one file per direction, not committed.
This folder holds only the example.

## Seeing a sketch

The page reads the file through a local server, so the page and the sketch need one.
Serve the folder that holds the checkout, for example `python -m http.server 47650` there, and open:

```
http://localhost:47650/CoolSynth/src/screen/page-play/index.html?sketch=docs/design/prototyping/sketches/example.html
```

The sketch's path is from the checkout's root.
`sketch=` with no path shows the frame alone, its free room measured.

Several sketches side by side, or one at a time with `layout=tabs`, through the compare page:

```
http://localhost:47650/CoolSynth/src/screen/page-play/compare.html?sketch=docs/design/mockups/x-2026-12-29/a.html&sketch=docs/design/mockups/x-2026-12-29/b.html
```

Each frame is labelled with its sketch's title and has a link that opens it alone.

## Writing one

The file is plain HTML: a `<title>` naming the direction, a `<style>` for its layout, and the blocks.
No scripts; the page leaves them out.

The middle of the window is a flex column, its parts a section's gap apart.
A block shares its row or column with its neighbours unless it is given a size.
Lay rows and columns out with CSS grid or flex in the file's own style.

```html
<title>A · Picture and knobs</title>
<style>
  .low { display: grid; grid-template-columns: 1fr 2fr 1fr; gap: var(--cs-gap); }
</style>
<cs-block kind="well" name="Scope" note="the stage lens, large" size></cs-block>
<div class="low">
  <cs-block kind="lane" name="Arp" h="cs-lane-height">
    <cs-block name="Arp controls"></cs-block>
    <cs-block kind="well" name="Pattern"></cs-block>
  </cs-block>
</div>
```

A block, `cs-block`, takes these attributes.

- `name` the words on it; `note` a line under them.
- `size` shows its measured size in pixels.
- `kind` is a card's plate by default; `well` a dark screen such as a scope or a picture; `plate` a flat plate round a group; `lane` a lane with its name in the strip at its left; `free` room left, dashed.
- `w` and `h` take a token's name, the custom property without its two dashes, such as `knob-large` or `cs-lane-height`.
  - Any CSS length works too, such as `calc(1.5 * var(--knob-normal))`; a size the tokens give is taken by its name, never typed in pixels.
  - A name the page has no token for shows "no token" on the block and a warning in the browser's console.

A block can hold blocks or real parts of the kit; its words then sit at its top left.

## The tokens

The kit's are in `src/screen/shared/kit/kit.css` at its top: `cs-gap`, `cs-card-height`, `cs-lane-height`, `cs-lane-strip`, `cs-chip-height`, `cs-tabrow-height` and more.
The page's are in `src/screen/page-play/style.css` at its top: the spacing `space-4` to `space-28`, `knob-normal`, `knob-large`, `scope-min`, `arp-pattern-least` and more.
Where a size has no token, say so in the block's note rather than inventing a number.

## Checking a sketch

A sketch taller than the window is cut at its foot as the real page is; the page's root then has `data-fit-over`, the pixels too many.
Look at it at 100 % browser zoom: one pixel of the sketch is one pixel of the window.
