// caiyu-c3 眼型渲染器（移植版）
// 来源: https://github.com/Zohlz/xiaozhi-esp32-caiyudog
//       main/boards/caiyu-c3/caiyu_eye_face.{h,cc}   (MIT License)
//
// 逐行对照原码移植，公式一律照抄。与原实现的唯一差异：时间源改用外部传入的 nowMs
// （原版是 lv_tick_get()）。位图语义也照抄：kInk=0（点亮）、kClear=1（熄灭）。

(function (root) {
'use strict';

const kInk = 0;
const kClear = 1;

// ---------------- MonoCanvas ----------------
function Canvas(w, h) {
  this.w = w; this.h = h;
  this.stride = (w + 7) >> 3;
  this.buf = new Uint8Array(this.stride * h);
}
Canvas.prototype.fillByte = function (v) { this.buf.fill(v ? 0xFF : 0x00); };
Canvas.prototype.setBit = function (x, y, v) {
  if (x < 0 || x >= this.w || y < 0 || y >= this.h) return;
  const byte = y * this.stride + (x >> 3);
  const mask = 0x80 >> (x & 7);
  if (v) this.buf[byte] |= mask; else this.buf[byte] &= ~mask;
};
Canvas.prototype.getBit = function (x, y) {
  if (x < 0 || x >= this.w || y < 0 || y >= this.h) return 1;
  return (this.buf[y * this.stride + (x >> 3)] >> (7 - (x & 7))) & 1;
};
Canvas.prototype.hline = function (x, y, length, v) {
  if (length <= 0 || y < 0 || y >= this.h) return;
  let from = Math.max(x, 0);
  const to = Math.min(x + length, this.w);
  if (from >= to) return;
  const row = y * this.stride;
  while (from < to && (from & 7) !== 0) { this.setBit(from, y, v); ++from; }
  while (from + 8 <= to) { this.buf[row + (from >> 3)] = v ? 0xFF : 0x00; from += 8; }
  while (from < to) { this.setBit(from, y, v); ++from; }
};
Canvas.prototype.line = function (x0, y0, x1, y1, v) {
  let dx = Math.abs(x1 - x0), dy = -Math.abs(y1 - y0);
  const sx = (x0 < x1) ? 1 : -1, sy = (y0 < y1) ? 1 : -1;
  let err = dx + dy;
  for (;;) {
    this.setBit(x0, y0, v);
    if (x0 === x1 && y0 === y1) break;
    const e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
};
// 注意：y1 不含（原码 for (y = top; y < bottom; ++y)）
Canvas.prototype.fillRect = function (x0, y0, x1, y1, v) {
  const left = Math.min(x0, x1), right = Math.max(x0, x1);
  const top = Math.min(y0, y1), bottom = Math.max(y0, y1);
  for (let y = top; y < bottom; ++y) this.hline(left, y, right - left, v);
};
Canvas.prototype.fillTriangle = function (x0, y0, x1, y1, x2, y2, v) {
  if (y0 > y1) { let t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
  if (y1 > y2) { let t = x1; x1 = x2; x2 = t; t = y1; y1 = y2; y2 = t; }
  if (y0 > y1) { let t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
  if (y2 < 0 || y0 >= this.h) return;
  const yStart = Math.max(y0, 0), yEnd = Math.min(y2, this.h - 1);
  for (let y = yStart; y <= yEnd; ++y) {
    const hits = [0, 0, 0];
    let n = 0;
    const edge = (ax, ay, bx, by) => {
      if (ay === by) return;
      if (y < Math.min(ay, by) || y > Math.max(ay, by)) return;
      if (ay > by) { let t = ax; ax = bx; bx = t; t = ay; ay = by; by = t; }
      const num = (bx - ax) * (y - ay);
      const den = by - ay;
      const rounded = (num >= 0) ? (num + Math.trunc(den / 2)) : (num - Math.trunc(den / 2));
      hits[n++] = ax + Math.trunc(rounded / den);
    };
    edge(x0, y0, x1, y1); edge(x1, y1, x2, y2); edge(x2, y2, x0, y0);
    if (n < 2) continue;
    let left = hits[0], right = hits[0];
    for (let i = 1; i < n; ++i) { left = Math.min(left, hits[i]); right = Math.max(right, hits[i]); }
    this.hline(left, y, right - left + 1, v);
  }
};
Canvas.prototype.fillRectangularTriangle = function (x0, y0, x1, y1, v) {
  this.fillTriangle(x0, y0, x1, y1, x1, y0, v);
};
// 中点椭圆，四个象限——逐角照抄原码（各角 y 方向偏移的细微差别都保留）
const ellCorner = {
  TR(cv, x0, y0, rx, ry, v) {
    if (rx < 2 || ry < 2) return;
    const rx2 = rx * rx, ry2 = ry * ry, fx2 = 4 * rx2, fy2 = 4 * ry2;
    let x, y, s;
    for (x = 0, y = ry, s = 2 * ry2 + rx2 * (1 - 2 * ry); ry2 * x <= rx2 * y; x++) {
      cv.hline(x0, y0 - y, x, v);
      if (s >= 0) { s += fx2 * (1 - y); y--; }
      s += ry2 * ((4 * x) + 6);
    }
    for (x = rx, y = 0, s = 2 * rx2 + ry2 * (1 - 2 * rx); rx2 * y <= ry2 * x; y++) {
      cv.hline(x0, y0 - y, x, v);
      if (s >= 0) { s += fy2 * (1 - x); x--; }
      s += rx2 * ((4 * y) + 6);
    }
  },
  TL(cv, x0, y0, rx, ry, v) {
    if (rx < 2 || ry < 2) return;
    const rx2 = rx * rx, ry2 = ry * ry, fx2 = 4 * rx2, fy2 = 4 * ry2;
    let x, y, s;
    for (x = 0, y = ry, s = 2 * ry2 + rx2 * (1 - 2 * ry); ry2 * x <= rx2 * y; x++) {
      cv.hline(x0 - x, y0 - y, x, v);
      if (s >= 0) { s += fx2 * (1 - y); y--; }
      s += ry2 * ((4 * x) + 6);
    }
    for (x = rx, y = 0, s = 2 * rx2 + ry2 * (1 - 2 * rx); rx2 * y <= ry2 * x; y++) {
      cv.hline(x0 - x, y0 - y, x, v);
      if (s >= 0) { s += fy2 * (1 - x); x--; }
      s += rx2 * ((4 * y) + 6);
    }
  },
  BR(cv, x0, y0, rx, ry, v) {
    if (rx < 2 || ry < 2) return;
    const rx2 = rx * rx, ry2 = ry * ry, fx2 = 4 * rx2, fy2 = 4 * ry2;
    let x, y, s;
    for (x = 0, y = ry, s = 2 * ry2 + rx2 * (1 - 2 * ry); ry2 * x <= rx2 * y; x++) {
      cv.hline(x0, y0 + y - 1, x, v);
      if (s >= 0) { s += fx2 * (1 - y); y--; }
      s += ry2 * ((4 * x) + 6);
    }
    for (x = rx, y = 0, s = 2 * rx2 + ry2 * (1 - 2 * rx); rx2 * y <= ry2 * x; y++) {
      cv.hline(x0, y0 + y - 1, x, v);
      if (s >= 0) { s += fy2 * (1 - x); x--; }
      s += rx2 * ((4 * y) + 6);
    }
  },
  BL(cv, x0, y0, rx, ry, v) {
    if (rx < 2 || ry < 2) return;
    const rx2 = rx * rx, ry2 = ry * ry, fx2 = 4 * rx2, fy2 = 4 * ry2;
    let x, y, s;
    for (x = 0, y = ry, s = 2 * ry2 + rx2 * (1 - 2 * ry); ry2 * x <= rx2 * y; x++) {
      cv.hline(x0 - x, y0 + y - 1, x, v);
      if (s >= 0) { s += fx2 * (1 - y); y--; }
      s += ry2 * ((4 * x) + 6);
    }
    for (x = rx, y = 0, s = 2 * rx2 + ry2 * (1 - 2 * rx); rx2 * y <= ry2 * x; y++) {
      cv.hline(x0 - x, y0 + y, x, v);
      if (s >= 0) { s += fy2 * (1 - x); x--; }
      s += rx2 * ((4 * y) + 6);
    }
  },
};
Canvas.prototype.fillEllipseCorner = function (corner, x0, y0, rx, ry, v) {
  ellCorner[corner](this, x0, y0, rx, ry, v);
};

// ---------------- 配置 / 动画 ----------------
function mkCfg(ox, oy, h, w, st, sb, rt, rb) {
  return { offset_x: ox, offset_y: oy, height: h, width: w,
           slope_top: st, slope_bottom: sb, radius_top: rt, radius_bottom: rb };
}
const zCfg = () => mkCfg(0, 0, 0, 0, 0, 0, 0, 0);

const P = {
  normal:         mkCfg(0, 0, 40, 40, 0, 0, 8, 8),
  happy:          mkCfg(0, 0, 10, 40, 0, 0, 10, 0),
  glee:           mkCfg(0, 0, 8, 40, 0, 0, 8, 0),
  sad:            mkCfg(0, 0, 15, 40, -0.5, 0, 1, 10),
  worried:        mkCfg(0, 0, 35, 40, -0.2, 0, 6, 10),
  focused:        mkCfg(0, 0, 14, 40, 0.2, 0, 3, 1),
  annoyed:        mkCfg(0, 0, 12, 40, 0, 0, 0, 10),
  annoyedAlt:     mkCfg(0, 0, 5, 40, 0, 0, 0, 4),
  surprised:      mkCfg(-2, 0, 45, 45, 0, 0, 16, 16),
  skeptic:        mkCfg(0, 0, 40, 40, 0, 0, 10, 10),
  skepticAlt:     mkCfg(0, -6, 26, 40, 0.3, 0, 1, 10),
  frustrated:     mkCfg(3, -5, 12, 40, 0, 0, 0, 10),
  unimpressed:    mkCfg(3, 0, 12, 40, 0, 0, 1, 10),
  unimpressedAlt: mkCfg(3, -3, 22, 40, 0, 0, 1, 16),
  sleepy:         mkCfg(0, -2, 8, 38, -0.3, -0.3, 4, 4),
  suspicious:     mkCfg(0, 0, 22, 40, 0, 0, 8, 3),
  suspiciousAlt:  mkCfg(0, -3, 16, 40, 0.2, 0, 6, 3),
  wink:           mkCfg(0, 0, 12, 34, 0, 0, 12, 0),
  angry:          mkCfg(-3, 0, 20, 40, 0.3, 0, 2, 12),
  furious:        mkCfg(-2, 0, 30, 40, 0.4, 0, 2, 8),
  scared:         mkCfg(-3, 0, 40, 40, -0.1, 0, 12, 8),
  awe:            mkCfg(2, 0, 35, 45, -0.1, 0.1, 12, 12),
  laughing:       mkCfg(0, 2, 16, 38, 0, 0, 16, 0),
  sillyWide:      mkCfg(0, 0, 44, 44, 0, 0, 10, 10),
  sillySlit:      mkCfg(0, 3, 6, 28, 0, 0, 3, 3),
  crying:         mkCfg(0, 0, 10, 36, -0.35, 0, 5, 2),
  shocked:        mkCfg(0, 0, 24, 24, 0, 0, 12, 12),
  confusedAlt:    mkCfg(0, 0, 25, 40, -0.1, 0, 6, 10),
  confident:      mkCfg(0, 0, 18, 36, 0.15, 0, 3, 9),
  relaxed:        mkCfg(0, 0, 22, 40, 0, 0, 11, 11),
  delicious:      mkCfg(0, 0, 13, 38, 0, 0, 13, 0),
  deliciousAlt:   mkCfg(0, -4, 11, 34, 0, 0, 11, 0),
  heart:          mkCfg(0, 0, 38, 38, 0, 0, 0, 0),
};

// RampAnimation(interval)
function Ramp(interval) { this.interval = interval; this.start = 0; }
Ramp.prototype.restart = function (now) { this.start = now; };
Ramp.prototype.elapsed = function (now) { return now - this.start; };
Ramp.prototype.value = function (now) {
  const e = now - this.start;
  if (e < this.interval) return e / this.interval;
  return 1.0;
};

// TrapeziumAnimation(t0,t1,t2)
function Trapezium(t0, t1, t2) { this.set(t0, t1, t2); this.start = 0; }
Trapezium.prototype.set = function (t0, t1, t2) { this.t0 = t0; this.t1 = t1; this.t2 = t2; this.interval = t0 + t1 + t2; };
Trapezium.prototype.restart = function (now) { this.start = now; };
Trapezium.prototype.elapsed = function (now) { return now - this.start; };
Trapezium.prototype.value = function (now) {
  const e = now - this.start;
  if (e > this.interval) return 0;
  if (e < this.t0) return this.t0 ? e / this.t0 : 1.0;
  if (e < this.t0 + this.t1) return 1.0;
  const tail = this.t0 + this.t1;
  return this.t2 ? 1.0 - (e - tail) / this.t2 : 0.0;
};

// TrapeziumPulseAnimation
function Pulse(a, b, c, d, e) { this.setInterval(a, b, c, d, e); this.start = 0; }
Pulse.prototype.setInterval = function (t0, t1, t2, t3, t4) {
  this.t0 = t0; this.t1 = t1; this.t2 = t2; this.t3 = t3; this.t4 = t4;
  this.interval = t0 + t1 + t2 + t3 + t4;
};
Pulse.prototype.setTriangle = function (t, delay) {
  const half = Math.trunc(t / 2);
  this.setInterval(0, half, 0, half, delay);
};
Pulse.prototype.restart = function (now) { this.start = now; };
Pulse.prototype.elapsed = function (now) { return now - this.start; };
Pulse.prototype.value = function (now) {
  if (this.interval === 0) return 0;
  const e = (now - this.start) % this.interval;
  if (e < 0) return 0;
  if (e < this.t0) return 0.0;
  if (e < this.t0 + this.t1) return this.t1 ? (e - this.t0) / this.t1 : 1.0;
  if (e < this.t0 + this.t1 + this.t2) return 1.0;
  const fall = this.t0 + this.t1 + this.t2;
  if (e < fall + this.t3) return this.t3 ? 1.0 - (e - fall) / this.t3 : 0.0;
  return 0.0;
};

// 简单定时器（对应原码 Timer）
function Timer(interval) { this.interval = interval; this.start = 0; }
Timer.prototype.restart = function (now) { this.start = now; };
Timer.prototype.update = function (now) {
  if (now - this.start >= this.interval) { this.start = now; return true; }
  return false;
};

// ---------------- 形状绘制 ----------------
function drawEyeShape(cv, centerX, centerY, c) {
  const offsetX = Math.trunc(c.offset_x);
  const offsetY = Math.trunc(c.offset_y);
  const height = Math.trunc(c.height);
  const width = Math.trunc(c.width);

  const deltaYTop = Math.trunc(c.height * c.slope_top / 2.0);
  const deltaYBottom = Math.trunc(c.height * c.slope_bottom / 2.0);
  const totalHeight = height + deltaYTop - deltaYBottom;

  let radiusTop = Math.trunc(c.radius_top);
  let radiusBottom = Math.trunc(c.radius_bottom);
  if (radiusBottom > 0 && radiusTop > 0 && totalHeight - 1 < radiusBottom + radiusTop) {
    const sum = radiusBottom + radiusTop;
    radiusTop = Math.trunc(radiusTop * (totalHeight - 1) / sum);
    radiusBottom = Math.trunc(radiusBottom * (totalHeight - 1) / sum);
  }

  const tlcY = centerY + offsetY - Math.trunc(height / 2) + radiusTop - deltaYTop;
  const tlcX = centerX + offsetX - Math.trunc(width / 2) + radiusTop;
  const trcY = centerY + offsetY - Math.trunc(height / 2) + radiusTop + deltaYTop;
  const trcX = centerX + offsetX + Math.trunc(width / 2) - radiusTop;
  const blcY = centerY + offsetY + Math.trunc(height / 2) - radiusBottom - deltaYBottom;
  const blcX = centerX + offsetX - Math.trunc(width / 2) + radiusBottom;
  const brcY = centerY + offsetY + Math.trunc(height / 2) - radiusBottom + deltaYBottom;
  const brcX = centerX + offsetX + Math.trunc(width / 2) - radiusBottom;

  const minCX = Math.min(tlcX, blcX), maxCX = Math.max(trcX, brcX);
  const minCY = Math.min(tlcY, trcY), maxCY = Math.max(blcY, brcY);

  cv.fillRect(minCX, minCY, maxCX, maxCY, kInk);
  cv.fillRect(trcX, trcY, brcX + radiusBottom, brcY, kInk);
  cv.fillRect(tlcX - radiusTop, tlcY, blcX, blcY, kInk);
  cv.fillRect(tlcX, tlcY - radiusTop, trcX, trcY, kInk);
  cv.fillRect(blcX, blcY, brcX, brcY + radiusBottom, kInk);

  if (c.slope_top > 0) {
    cv.fillRectangularTriangle(tlcX, tlcY - radiusTop, trcX, trcY - radiusTop, kClear);
    cv.fillRectangularTriangle(trcX, trcY - radiusTop, tlcX, tlcY - radiusTop, kInk);
  } else if (c.slope_top < 0) {
    cv.fillRectangularTriangle(trcX, trcY - radiusTop, tlcX, tlcY - radiusTop, kClear);
    cv.fillRectangularTriangle(tlcX, tlcY - radiusTop, trcX, trcY - radiusTop, kInk);
  }
  if (c.slope_bottom > 0) {
    cv.fillRectangularTriangle(brcX + radiusBottom, brcY + radiusBottom, blcX - radiusBottom, blcY + radiusBottom, kClear);
    cv.fillRectangularTriangle(blcX - radiusBottom, blcY + radiusBottom, brcX + radiusBottom, brcY + radiusBottom, kInk);
  } else if (c.slope_bottom < 0) {
    cv.fillRectangularTriangle(blcX - radiusBottom, blcY + radiusBottom, brcX + radiusBottom, brcY + radiusBottom, kClear);
    cv.fillRectangularTriangle(brcX + radiusBottom, brcY + radiusBottom, blcX - radiusBottom, blcY + radiusBottom, kInk);
  }

  if (radiusTop > 0) {
    cv.fillEllipseCorner('TL', tlcX, tlcY, radiusTop, radiusTop, kInk);
    cv.fillEllipseCorner('TR', trcX, trcY, radiusTop, radiusTop, kInk);
  }
  if (radiusBottom > 0) {
    cv.fillEllipseCorner('BL', blcX, blcY, radiusBottom, radiusBottom, kInk);
    cv.fillEllipseCorner('BR', brcX, brcY, radiusBottom, radiusBottom, kInk);
  }
}

function fillEllipse(cv, cx, cy, rx, ry, v) {
  cv.fillEllipseCorner('TL', cx, cy, rx, ry, v);
  cv.fillEllipseCorner('TR', cx, cy, rx, ry, v);
  cv.fillEllipseCorner('BL', cx, cy, rx, ry, v);
  cv.fillEllipseCorner('BR', cx, cy, rx, ry, v);
}

function drawEyeHeart(cv, centerX, centerY, c) {
  const cx = centerX + Math.trunc(c.offset_x);
  const cy = centerY + Math.trunc(c.offset_y);
  const w = Math.trunc(c.width), h = Math.trunc(c.height);
  if (h < 6) { cv.hline(cx - Math.trunc(w / 2), cy, w, kInk); return; }
  const r = Math.trunc(w / 4);
  const lobeY = cy - Math.trunc(h / 4);
  fillEllipse(cv, cx - r, lobeY, r, r, kInk);
  fillEllipse(cv, cx + r, lobeY, r, r, kInk);
  cv.fillTriangle(cx - Math.trunc(w / 2), lobeY, cx + Math.trunc(w / 2), lobeY, cx, cy + Math.trunc(h / 2), kInk);
}

const kBreathPeriodMs = 3000, kBreathAmplitude = 2;
function breathOffset(now) {
  const phase = now % kBreathPeriodMs, half = Math.trunc(kBreathPeriodMs / 2);
  if (phase < half) return -kBreathAmplitude + Math.trunc(2 * kBreathAmplitude * phase / half);
  return kBreathAmplitude - Math.trunc(2 * kBreathAmplitude * (phase - half) / half);
}
const kSleepMarks = [[90, 18, 6], [100, 11, 7], [110, 4, 8]];
function drawZ(cv, x, y, size) {
  if (size < 3) return;
  cv.hline(x, y, size, kInk);
  cv.hline(x, y + size - 1, size, kInk);
  cv.line(x + size - 1, y + 1, x, y + size - 2, kInk);
}
function drawSleepMarks(cv, now) {
  const step = Math.trunc(kBreathPeriodMs / kSleepMarks.length);
  const visible = Math.trunc((now % kBreathPeriodMs) / step) + 1;
  for (let i = 0; i < visible && i < kSleepMarks.length; ++i) {
    drawZ(cv, kSleepMarks[i][0], kSleepMarks[i][1], kSleepMarks[i][2]);
  }
}

// ---------------- Eye 管线 ----------------
// config_ → transition(origin=config_) → transformation(input=config_)
//         → variation1 → variation2 → blink → final_config_
function Eye() {
  this.config = Object.assign({}, P.normal);
  this.mirrored = false;
  this.heart = false;
  this.cx = 0; this.cy = 0;

  this.transition = { destin: Object.assign({}, P.normal), anim: new Ramp(500) };
  this.transform = {
    origin: { move_x: 0, move_y: 0, scale_x: 1, scale_y: 1 },
    cur: { move_x: 0, move_y: 0, scale_x: 1, scale_y: 1 },
    destin: { move_x: 0, move_y: 0, scale_x: 1, scale_y: 1 },
    output: zCfg(), anim: new Ramp(200),
  };
  this.var1 = { values: zCfg(), output: zCfg(), anim: new Pulse(200, 200, 200, 200, 0) };
  this.var2 = { values: zCfg(), output: zCfg(), anim: new Pulse(0, 200, 200, 200, 200) };
  this.blink = { output: zCfg(), anim: new Trapezium(40, 100, 40) };
  this.final = zCfg();
}

Eye.prototype.clearVariation = function () {
  this.var1.values = zCfg();
  this.var2.values = zCfg();
};

Eye.prototype.transitionTo = function (preset, now) {
  const d = this.transition.destin;
  d.offset_x = this.mirrored ? -preset.offset_x : preset.offset_x;
  d.offset_y = -preset.offset_y;
  d.height = preset.height;
  d.width = preset.width;
  d.slope_top = this.mirrored ? preset.slope_top : -preset.slope_top;
  d.slope_bottom = this.mirrored ? preset.slope_bottom : -preset.slope_bottom;
  d.radius_top = preset.radius_top;
  d.radius_bottom = preset.radius_bottom;
  this.transition.anim.restart(now);
};

Eye.prototype.setDestin = function (t, now) {
  this.transform.origin = Object.assign({}, this.transform.cur);
  this.transform.destin = Object.assign({}, t);
  this.transform.anim.restart(now);
};

Eye.prototype.update = function (now) {
  // transition: 就地插值 config_
  const tt = this.transition.anim.value(now);
  const o = this.config, d = this.transition.destin;
  o.offset_x = o.offset_x * (1 - tt) + d.offset_x * tt;
  o.offset_y = o.offset_y * (1 - tt) + d.offset_y * tt;
  o.height = o.height * (1 - tt) + d.height * tt;
  o.width = o.width * (1 - tt) + d.width * tt;
  o.slope_top = o.slope_top * (1 - tt) + d.slope_top * tt;
  o.slope_bottom = o.slope_bottom * (1 - tt) + d.slope_bottom * tt;
  o.radius_top = o.radius_top * (1 - tt) + d.radius_top * tt;
  o.radius_bottom = o.radius_bottom * (1 - tt) + d.radius_bottom * tt;

  // transformation
  const tf = this.transform;
  const t = tf.anim.value(now);
  tf.cur.move_x = (tf.destin.move_x - tf.origin.move_x) * t + tf.origin.move_x;
  tf.cur.move_y = (tf.destin.move_y - tf.origin.move_y) * t + tf.origin.move_y;
  tf.cur.scale_x = (tf.destin.scale_x - tf.origin.scale_x) * t + tf.origin.scale_x;
  tf.cur.scale_y = (tf.destin.scale_y - tf.origin.scale_y) * t + tf.origin.scale_y;
  const to = tf.output;
  to.offset_x = o.offset_x + tf.cur.move_x;
  to.offset_y = o.offset_y - tf.cur.move_y;
  to.width = o.width * tf.cur.scale_x;
  to.height = o.height * tf.cur.scale_y;
  to.slope_top = o.slope_top;
  to.slope_bottom = o.slope_bottom;
  to.radius_top = o.radius_top;
  to.radius_bottom = o.radius_bottom;

  // variation1 → variation2（链式）
  const v1 = this.var1, v2 = this.var2;
  const f1 = 2.0 * v1.anim.value(now) - 1.0;
  v1.output.offset_x = to.offset_x + v1.values.offset_x * f1;
  v1.output.offset_y = to.offset_y + v1.values.offset_y * f1;
  v1.output.height = to.height + v1.values.height * f1;
  v1.output.width = to.width + v1.values.width * f1;
  v1.output.slope_top = to.slope_top + v1.values.slope_top * f1;
  v1.output.slope_bottom = to.slope_bottom + v1.values.slope_bottom * f1;
  v1.output.radius_top = to.radius_top + v1.values.radius_top * f1;
  v1.output.radius_bottom = to.radius_bottom + v1.values.radius_bottom * f1;

  const f2 = 2.0 * v2.anim.value(now) - 1.0;
  v2.output.offset_x = v1.output.offset_x + v2.values.offset_x * f2;
  v2.output.offset_y = v1.output.offset_y + v2.values.offset_y * f2;
  v2.output.height = v1.output.height + v2.values.height * f2;
  v2.output.width = v1.output.width + v2.values.width * f2;
  v2.output.slope_top = v1.output.slope_top + v2.values.slope_top * f2;
  v2.output.slope_bottom = v1.output.slope_bottom + v2.values.slope_bottom * f2;
  v2.output.radius_top = v1.output.radius_top + v2.values.radius_top * f2;
  v2.output.radius_bottom = v1.output.radius_bottom + v2.values.radius_bottom * f2;

  // blink（t² 缓动；超出区间归零）
  let bt = this.blink.anim.value(now);
  if (this.blink.anim.elapsed(now) > this.blink.anim.interval) bt = 0;
  bt = bt * bt;
  const f = this.final, i = v2.output;
  f.offset_x = i.offset_x;
  f.offset_y = i.offset_y;
  f.width = (60 - i.width) * bt + i.width;
  f.height = (2 - i.height) * bt + i.height;
  f.slope_top = i.slope_top * (1 - bt);
  f.slope_bottom = i.slope_bottom * (1 - bt);
  f.radius_top = i.radius_top * (1 - bt);
  f.radius_bottom = i.radius_bottom * (1 - bt);
};

Eye.prototype.draw = function (cv, now) {
  this.update(now);
  if (this.heart) drawEyeHeart(cv, this.cx, this.cy, this.final);
  else drawEyeShape(cv, this.cx, this.cy, this.final);
};

// ---------------- EyeFace ----------------
function Face(w, h) {
  this.cv = new Canvas(w, h);
  this.centerX = Math.trunc(w / 2);
  this.centerY = Math.trunc(h / 2);
  this.eyeSize = 40;
  this.eyeGap = 8;
  this.left = new Eye(); this.left.mirrored = true;
  this.right = new Eye();
  this.expression = 'normal';
  this.randomBlink = true;
  this.randomLook = true;
  this.lookHeld = false;
  this.blinkTimer = new Timer(3500);
  this.lookTimer = new Timer(4000);
  this.heldLookX = 0; this.heldLookY = 0;
}

const rand01 = () => Math.trunc(Math.random() * 100) / 100.0;

Face.prototype.clearVariations = function (now) {
  this.left.clearVariation();
  this.right.clearVariation();
  this.left.var1.anim.restart(now);
  this.right.var1.anim.restart(now);
};

// 逐条对应原码 GoToExpression 的 switch
Face.prototype.goToExpression = function (name, now) {
  this.expression = name;
  this.left.heart = false;
  this.right.heart = false;
  const L = this.left, R = this.right;
  const v1 = (eye, field, val) => { eye.var1.values[field] = val; };
  const v2 = (eye, field, val) => { eye.var2.values[field] = val; };
  const tri = (eye, t, delay) => { eye.var1.anim.setTriangle(t, delay); };

  switch (name) {
    case 'normal':
      this.clearVariations(now);
      v1(R, 'height', 3); v2(R, 'width', 1);
      v1(L, 'height', 2); v2(L, 'width', 2);
      tri(R, 1000, 0); tri(L, 1000, 0);
      R.transitionTo(P.normal, now); L.transitionTo(P.normal, now);
      break;
    case 'relaxed':
      this.clearVariations(now);
      v1(R, 'offset_y', 2); v1(L, 'offset_y', 2);
      tri(R, 2000, 0); tri(L, 2000, 0);
      R.transitionTo(P.relaxed, now); L.transitionTo(P.relaxed, now);
      break;
    case 'angry':
      this.clearVariations(now);
      v1(R, 'offset_y', 2); v1(L, 'offset_y', 2);
      tri(R, 300, 0); tri(L, 300, 0);
      R.transitionTo(P.angry, now); L.transitionTo(P.angry, now);
      break;
    case 'funny':
      this.clearVariations(now);
      v1(R, 'offset_y', 5); v1(L, 'offset_y', 5);
      tri(R, 300, 0); tri(L, 300, 0);
      R.transitionTo(P.glee, now); L.transitionTo(P.glee, now);
      break;
    case 'silly':
      this.clearVariations(now);
      v1(R, 'offset_x', 3); v1(L, 'offset_x', 3);
      tri(R, 240, 0); tri(L, 240, 0);
      R.transitionTo(P.sillyWide, now); L.transitionTo(P.sillySlit, now);
      break;
    case 'laughing':
      this.clearVariations(now);
      v1(R, 'offset_y', 8); v1(L, 'offset_y', 8);
      tri(R, 220, 0); tri(L, 220, 0);
      R.transitionTo(P.laughing, now); L.transitionTo(P.laughing, now);
      break;
    case 'happy':
      this.clearVariations(now);
      R.transitionTo(P.happy, now); L.transitionTo(P.happy, now);
      break;
    case 'delicious':
      this.clearVariations(now);
      v1(R, 'offset_x', 3); v1(L, 'offset_x', 3);
      tri(R, 1400, 0); tri(L, 1400, 0);
      R.transitionTo(P.delicious, now); L.transitionTo(P.deliciousAlt, now);
      break;
    case 'sad':
      this.clearVariations(now);
      R.transitionTo(P.sad, now); L.transitionTo(P.sad, now);
      break;
    case 'crying':
      this.clearVariations(now);
      v1(R, 'offset_y', 2); v1(L, 'offset_y', 2);
      tri(R, 180, 0); tri(L, 180, 0);
      R.transitionTo(P.crying, now); L.transitionTo(P.crying, now);
      break;
    case 'worried':
      this.clearVariations(now);
      R.transitionTo(P.worried, now); L.transitionTo(P.worried, now);
      break;
    case 'confused':
      this.clearVariations(now);
      v1(R, 'offset_x', 2); v1(L, 'offset_x', 2);
      tri(R, 900, 0); tri(L, 900, 0);
      R.transitionTo(P.worried, now); L.transitionTo(P.confusedAlt, now);
      break;
    case 'focused':
      this.clearVariations(now);
      R.transitionTo(P.focused, now); L.transitionTo(P.focused, now);
      break;
    case 'annoyed':
      this.clearVariations(now);
      R.transitionTo(P.annoyed, now); L.transitionTo(P.annoyedAlt, now);
      break;
    case 'surprised':
      this.clearVariations(now);
      R.transitionTo(P.surprised, now); L.transitionTo(P.surprised, now);
      break;
    case 'shocked':
      this.clearVariations(now);
      v1(R, 'offset_y', 3); v1(L, 'offset_y', 3);
      tri(R, 150, 0); tri(L, 150, 0);
      R.transitionTo(P.shocked, now); L.transitionTo(P.shocked, now);
      break;
    case 'skeptic':
      this.clearVariations(now);
      R.transitionTo(P.skeptic, now); L.transitionTo(P.skepticAlt, now);
      break;
    case 'frustrated':
      this.clearVariations(now);
      R.transitionTo(P.frustrated, now); L.transitionTo(P.frustrated, now);
      break;
    case 'unimpressed':
      this.clearVariations(now);
      R.transitionTo(P.unimpressed, now); L.transitionTo(P.unimpressedAlt, now);
      break;
    case 'confident':
      this.clearVariations(now);
      v1(R, 'offset_y', 2); v1(L, 'offset_y', 2);
      tri(R, 1200, 0); tri(L, 1200, 0);
      R.transitionTo(P.confident, now); L.transitionTo(P.confident, now);
      break;
    case 'sleepy':
      this.clearVariations(now);
      this.lookAt(0, 0, now);
      R.transitionTo(P.sleepy, now); L.transitionTo(P.sleepy, now);
      break;
    case 'suspicious':
      this.clearVariations(now);
      R.transitionTo(P.suspicious, now); L.transitionTo(P.suspiciousAlt, now);
      break;
    case 'squint':
      this.clearVariations(now);
      v1(R, 'height', 3);
      tri(R, 1000, 0);
      R.transitionTo(P.normal, now); L.transitionTo(P.wink, now);
      break;
    case 'furious':
      this.clearVariations(now);
      R.transitionTo(P.furious, now); L.transitionTo(P.furious, now);
      break;
    case 'scared':
      this.clearVariations(now);
      R.transitionTo(P.scared, now); L.transitionTo(P.scared, now);
      break;
    case 'awe':
      this.clearVariations(now);
      R.transitionTo(P.awe, now); L.transitionTo(P.awe, now);
      break;
    case 'heart':
      this.clearVariations(now);
      R.heart = true; L.heart = true;
      R.transitionTo(P.heart, now); L.transitionTo(P.heart, now);
      v1(R, 'width', 8); v1(R, 'height', 8);
      v1(L, 'width', 8); v1(L, 'height', 8);
      R.var1.anim.setInterval(0, 120, 60, 260, 260);
      L.var1.anim.setInterval(0, 120, 60, 260, 260);
      break;
    case 'kiss':
      this.clearVariations(now);
      L.heart = true;
      L.transitionTo(P.heart, now);
      v1(L, 'width', 2); v1(L, 'height', 2);
      tri(L, 700, 0);
      R.transitionTo(P.glee, now);
      break;
    default:
      R.transitionTo(P.normal, now); L.transitionTo(P.normal, now);
      break;
  }
};

Face.prototype.lookAt = function (x, y, now) {
  const moveX = -25.0 * x;
  const moveY = 20.0 * y;
  const scaleYX = 1.0 - x * 0.2;
  const scaleYY = 1.0 - (y > 0 ? y : -y) * 0.4;
  this.right.setDestin({ move_x: moveX, move_y: moveY, scale_x: 1.0, scale_y: scaleYX * scaleYY }, now);
  this.left.setDestin({ move_x: moveX, move_y: moveY, scale_x: 1.0, scale_y: (1.0 + x * 0.2) * scaleYY }, now);
};

Face.prototype.setLook = function (x, y, hold, now) {
  if (!hold) {
    if (this.lookHeld) { this.lookHeld = false; this.lookTimer.restart(now); }
    return;
  }
  if (this.lookHeld && x === this.heldLookX && y === this.heldLookY) return;
  this.lookHeld = true;
  this.heldLookX = x; this.heldLookY = y;
  this.lookAt(x, y, now);
};

Face.prototype.draw = function (now) {
  const cv = this.cv;
  cv.fillByte(kClear);
  const sleeping = (this.expression === 'sleepy');
  const breath = sleeping ? breathOffset(now) : 0;
  this.left.cx = this.centerX - Math.trunc(this.eyeSize / 2) - this.eyeGap;
  this.right.cx = this.centerX + Math.trunc(this.eyeSize / 2) + this.eyeGap;
  this.left.cy = this.centerY + breath;
  this.right.cy = this.centerY + breath;
  this.left.draw(cv, now);
  this.right.draw(cv, now);
  if (sleeping) drawSleepMarks(cv, now);
};

// 原码 EyeFace::Update
Face.prototype.update = function (now) {
  const sleeping = (this.expression === 'sleepy');
  if (this.randomBlink && !sleeping && this.blinkTimer.update(now)) {
    this.left.blink.anim.restart(now);
    this.right.blink.anim.restart(now);
  }
  if (!this.lookHeld && this.randomLook && !sleeping && this.lookTimer.update(now)) {
    this.lookAt(rand01(), rand01(), now);
  }
  this.draw(now);
};

// ---------------- 对外接口 ----------------
const EXPRESSIONS = ['normal', 'relaxed', 'angry', 'funny', 'silly', 'laughing', 'happy',
  'delicious', 'sad', 'crying', 'worried', 'confused', 'focused', 'annoyed', 'surprised',
  'shocked', 'skeptic', 'frustrated', 'unimpressed', 'confident', 'sleepy', 'suspicious',
  'squint', 'furious', 'scared', 'awe', 'heart', 'kiss'];

const CaiyuEyes = {
  init(w, h) {
    this.face = new Face(w, h);
    this.now = 0;
    this.face.blinkTimer.restart(0);
    this.face.lookTimer.restart(0);
    this.face.goToExpression('normal', 0);
    return this;
  },
  update(now) { this.now = now; this.face.update(now); },
  setExpression(name) { this.now = this.now || 0; this.face.goToExpression(name, this.now); },
  setRandomLook(v) { this.face.randomLook = !!v; },
  setRandomBlink(v) { this.face.randomBlink = !!v; },
  setLook(x, y, hold) { this.face.setLook(x, y, hold, this.now || 0); },
  getBuffer() { return this.face.cv; },
  getExpression() { return this.face.expression; },
  PRESETS: P,
  EXPRESSIONS: EXPRESSIONS,
};

root.CaiyuEyes = CaiyuEyes;
if (typeof module !== 'undefined' && module.exports) module.exports = CaiyuEyes;

})(typeof window !== 'undefined' ? window : globalThis);
