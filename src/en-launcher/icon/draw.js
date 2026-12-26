// EldenNet's sign: an E and an N of burning light that share their middle stroke (O275). Our own drawing, stroke by
// stroke; nothing in it is taken from the game. The same numbers give the same picture at every size, and the icon's
// sizes are this picture scaled down, none of them drawn more simply: the owner's word.
// make.py runs it in a browser: draw(canvas) fills a square canvas.
"use strict";

// The strokes, from -1 to 1 both ways: where each begins and ends, its width, and how far along it is widest.
const STROKES = [
  { from: [0, -1], to: [0, 1], wide: 1.1, peak: 0.45 }, // both letters' own
  { from: [0, -0.8], to: [0.94, 0.8], wide: 1.0, peak: 0.4 },
  { from: [0.94, -1], to: [0.94, 1], wide: 1.1, peak: 0.55 },
  { from: [-0.98, -0.62], to: [0, -0.86], wide: 1.0, peak: 0.75 },
  { from: [-0.9, 0.14], to: [0, -0.07], wide: 0.95, peak: 0.75 },
  { from: [-0.98, 0.92], to: [0, 0.7], wide: 1.0, peak: 0.75 },
];
// Where two strokes meet it burns brighter.
const LIGHTS = [[0, -0.82, 0.9], [0.94, 0.78, 0.9]];

// The same row of numbers each time.
function numbers(seed) {
  let s = seed;
  return () => {
    s = (s + 0x6d2b79f5) | 0;
    let t = Math.imul(s ^ (s >>> 15), 1 | s);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

function draw(canvas) {
  const size = canvas.width;
  const c = canvas.getContext("2d");
  const next = numbers(41);
  const spread = () => Math.sqrt(-2 * Math.log(1 - next())) * Math.cos(2 * Math.PI * next());
  const at = (v) => size / 2 + v * size * 0.365;
  const point = (s, t) => [0, 1].map((i) => {
    const middle = (s.from[i] + s.to[i]) / 2;
    return (1 - t) ** 2 * s.from[i] + 2 * t * (1 - t) * middle + t * t * s.to[i];
  });
  const width = (s, t) => {
    const x = t < s.peak ? t / s.peak : (1 - t) / (1 - s.peak);
    return s.wide * Math.max(0, x) ** 0.45;
  };
  const tile = () => {
    c.beginPath();
    c.roundRect(size * 0.02, size * 0.02, size * 0.96, size * 0.96, size * 0.18);
  };
  // One thread of a stroke, from a to b along it, `off` beside its middle and straying a little.
  const thread = (s, a, b, off, stray) => {
    c.beginPath();
    const steps = Math.max(4, Math.ceil((b - a) * 90));
    let beside = off;
    for (let i = 0; i <= steps; i++) {
      const t = Math.min(1, Math.max(0, a + ((b - a) * i) / steps));
      const [x, y] = point(s, t);
      const [x2, y2] = point(s, Math.min(1, t + 0.004));
      const [x1, y1] = point(s, Math.max(0, t - 0.004));
      const long = Math.hypot(x2 - x1, y2 - y1) || 1;
      beside += spread() * stray;
      const e = beside * width(s, t);
      const px = at(x - ((y2 - y1) / long) * e);
      const py = at(y + ((x2 - x1) / long) * e);
      if (i) c.lineTo(px, py);
      else c.moveTo(px, py);
    }
    c.stroke();
  };

  c.clearRect(0, 0, size, size);
  tile();
  const ground = c.createRadialGradient(size / 2, size / 2, 0, size / 2, size / 2, size * 0.7);
  ground.addColorStop(0, "#1c1206");
  ground.addColorStop(1, "#050403");
  c.fillStyle = ground;
  c.fill();

  c.save();
  tile();
  c.clip();
  c.globalCompositeOperation = "lighter";
  c.lineCap = "round";
  // The glow round it.
  for (const [blur, ink, wide, a, b] of [
    [0.035, "rgba(255,120,20,.42)", 0.045, 0.06, 0.94],
    [0.012, "rgba(255,150,40,.55)", 0.022, 0.04, 0.96],
  ]) {
    c.filter = `blur(${size * blur}px)`;
    for (const s of STROKES) {
      c.strokeStyle = ink;
      c.lineWidth = size * wide * s.wide;
      thread(s, a, b, 0, 0);
    }
  }
  c.filter = "none";
  for (const s of STROKES) {
    // Its threads, darker towards the edge.
    for (let i = 0; i < 520; i++) {
      const a = next() * 1.04 - 0.04;
      const b = a + 0.03 + next() * 0.16;
      const off = spread() * 0.03;
      const far = Math.abs(off) / 0.03;
      c.strokeStyle = far > 1.3 ? "rgba(150,42,6,.35)" : far > 0.7 ? "rgba(232,110,18,.30)" : "rgba(255,190,80,.20)";
      c.lineWidth = size * (0.0012 + next() * 0.0022);
      thread(s, Math.max(0, a), Math.min(1, b), off, 0.0035);
    }
    // Its hot middle.
    for (let i = 0; i < 70; i++) {
      const a = next();
      const b = a + 0.05 + next() * 0.14;
      c.strokeStyle = "rgba(255,240,190,.42)";
      c.lineWidth = size * (0.0014 + next() * 0.0026);
      thread(s, a, Math.min(1, b), spread() * 0.008, 0.0028);
    }
    // The embers.
    for (let i = 0; i < 150; i++) {
      const [x, y] = point(s, next());
      const dx = spread() * 0.075;
      const dy = spread() * 0.075;
      c.fillStyle = next() < 0.4 ? "rgba(255,214,130,.8)" : "rgba(220,86,14,.75)";
      c.beginPath();
      c.arc(at(x + dx), at(y + dy), size * (0.0008 + next() * next() * 0.0042), 0, 7);
      c.fill();
    }
  }
  for (const [x, y, z] of LIGHTS) {
    const r = size * 0.075 * z;
    const light = c.createRadialGradient(at(x), at(y), 0, at(x), at(y), r);
    light.addColorStop(0, "rgba(255,250,225,.95)");
    light.addColorStop(0.18, "rgba(255,214,120,.55)");
    light.addColorStop(1, "rgba(255,120,20,0)");
    c.fillStyle = light;
    c.beginPath();
    c.arc(at(x), at(y), r, 0, 7);
    c.fill();
  }
  c.restore();
  tile();
  c.lineWidth = size * 0.014;
  c.strokeStyle = "#6d4a1c";
  c.stroke();
}
