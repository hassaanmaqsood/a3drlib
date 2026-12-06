/* Shared HTML5 Canvas 2D drawing code. Works identically:
 *   - in a real browser, given ctx = canvas.getContext('2d')
 *   - in Node, given ctx = require('canvas').createCanvas(...).getContext('2d')
 * This is the ONLY place segment data becomes pixels -- the PNG files
 * in renders/png/ are produced by calling this exact function from
 * Node, not a reimplementation, so what you see in the browser and
 * what's in the PNG are guaranteed to be the same drawing code.
 */
function renderView(ctx, viewData, width, height, opts) {
  opts = opts || {};
  const margin = opts.margin !== undefined ? opts.margin : 40;
  const bg = opts.background || '#ffffff';

  ctx.save();
  ctx.fillStyle = bg;
  ctx.fillRect(0, 0, width, height);

  const bbox = viewData.bbox;
  const bw = bbox.maxx - bbox.minx, bh = bbox.maxy - bbox.miny;
  const availW = width - 2*margin, availH = height - 2*margin;
  const scale = Math.min(availW / (bw || 1), availH / (bh || 1));
  const cx = width/2, cy = height/2;
  const midx = (bbox.minx+bbox.maxx)/2, midy = (bbox.miny+bbox.maxy)/2;

  // sheet-space y grows upward; canvas y grows downward -- flip here,
  // the one place this drawing code needs to know that, same as the
  // SVG writer's FLIPY (see src/eng_export_svg.c)
  function toPx(x, y) {
    return [ cx + (x - midx) * scale, cy - (y - midy) * scale ];
  }

  let visibleCount = 0, hiddenCount = 0;
  for (const seg of viewData.segments) {
    const [ax, ay] = toPx(seg.a.x, seg.a.y);
    const [bx, by] = toPx(seg.b.x, seg.b.y);
    ctx.beginPath();
    ctx.moveTo(ax, ay);
    ctx.lineTo(bx, by);
    if (seg.visible) {
      ctx.setLineDash([]);
      ctx.lineWidth = 2.0;
      visibleCount++;
    } else {
      ctx.setLineDash([6, 5]);
      ctx.lineWidth = 1.2;
      hiddenCount++;
    }
    ctx.strokeStyle = '#111111';
    ctx.stroke();
  }
  ctx.setLineDash([]);
  ctx.restore();

  return { visibleCount, hiddenCount, total: viewData.segments.length };
}

if (typeof module !== 'undefined') module.exports = { renderView };
