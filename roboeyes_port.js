// ===== 自动生成，请勿手改 =====
// 来源: main/third_party/roboeyes/src/FluxGarage_RoboEyes.h (FluxGarage RoboEyes v1.1.1)
// 生成: build_preview.py
//
// 许可：本文件是 FluxGarage RoboEyes v1.1.1（(C) 2024-2025 Dennis Hoelscher，
//       GPL-3.0-or-later，www.fluxgarage.com）的机械转译，属于衍生作品，
//       随原库一并以 GPL-3.0-or-later 发布，详见 LICENSE / THIRD-PARTY.md。
//       改动说明见 FluxGarage_RoboEyes.h 顶部的「修改声明」。
//
// 整体包在 IIFE 里：原库的函数名（initEyes/update/drawEyes/setMood…）都是全局的，
// 直接暴露会和页面脚本撞名（initEyes 撞过一次 → 无限递归），只在末尾导出 RoboEyesPort。
(function (__root) {
'use strict';

// --- C++ 语义垫片 ---
function idiv(a, b) { return b === 0 ? 0 : Math.trunc(a / b); }

// 平滑插值：原库 (cur + next) / 2 向下取整，目标为偶数时从奇数出发永远停在 next - 1
// （现象：眼宽/眼高设 40，实际只画 39，整只眼连同瞳孔偏上半个像素）。差 1px 时吸附到目标。
function smooth1(cur, next) {
  const v = idiv(cur + next, 2);
  if (v !== next && Math.abs(v - next) <= 1) return next;
  return v;
}

// 1 位帧缓冲（与固件 AdafruitShim 同一套位序：每行 stride 字节，MSB 在左）
const fb = { w: 128, h: 64, stride: 16, buf: new Uint8Array(16 * 64) };
function fbInit(w, h) { fb.w = w; fb.h = h; fb.stride = (w + 7) >> 3; fb.buf = new Uint8Array(fb.stride * h); }
function fbClear() { fb.buf.fill(0); }
function fbSet(x, y, on) {
  if (x < 0 || y < 0 || x >= fb.w || y >= fb.h) return;
  const bi = x >> 3, bit = 7 - (x & 7);
  if (on) fb.buf[y * fb.stride + bi] |= (1 << bit);
  else fb.buf[y * fb.stride + bi] &= ~(1 << bit);
}
function fbGet(x, y) {
  if (x < 0 || y < 0 || x >= fb.w || y >= fb.h) return 0;
  return (fb.buf[y * fb.stride + (x >> 3)] >> (7 - (x & 7))) & 1;
}

// 固件 display 对象（AdafruitShim 的等价实现：逐像素 + 四角圆形裁剪）
const display = {
  clearDisplay() { fbClear(); },
  display() { },

  // 纯矩形填充（嘴巴的上下半圆扫描线要用；固件 AdafruitShim 里本来就有）
  fillRect(x, y, w, h, color) {
    const on = color ? 1 : 0;
    let x1 = x, y1 = y, x2 = x + w - 1, y2 = y + h - 1;
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 >= fb.w) x2 = fb.w - 1;
    if (y2 >= fb.h) y2 = fb.h - 1;
    for (let yy = y1; yy <= y2; ++yy) {
      for (let xx = x1; xx <= x2; ++xx) fbSet(xx, yy, on);
    }
  },

  fillRoundRect(x, y, w, h, r, color) {
    const on = color ? 1 : 0;
    let x1 = x, y1 = y, x2 = x + w - 1, y2 = y + h - 1;
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 >= fb.w) x2 = fb.w - 1;
    if (y2 >= fb.h) y2 = fb.h - 1;
    if (r > idiv(w, 2)) r = idiv(w, 2);
    if (r > idiv(h, 2)) r = idiv(h, 2);
    for (let yy = y1; yy <= y2; ++yy) {
      for (let xx = x1; xx <= x2; ++xx) {
        let draw = true;
        if (xx < x1 + r && yy < y1 + r) {
          const dx = (x1 + r) - xx, dy = (y1 + r) - yy;
          if (dx * dx + dy * dy > r * r) draw = false;
        } else if (xx > x2 - r && yy < y1 + r) {
          const dx = xx - (x2 - r), dy = (y1 + r) - yy;
          if (dx * dx + dy * dy > r * r) draw = false;
        } else if (xx < x1 + r && yy > y2 - r) {
          const dx = (x1 + r) - xx, dy = yy - (y2 - r);
          if (dx * dx + dy * dy > r * r) draw = false;
        } else if (xx > x2 - r && yy > y2 - r) {
          const dx = xx - (x2 - r), dy = yy - (y2 - r);
          if (dx * dx + dy * dy > r * r) draw = false;
        }
        if (draw) fbSet(xx, yy, on);
      }
    }
  },

  // 可组合眼型主体：椭圆四角 + 上下独立圆角 + 上/下边缘斜率（与固件 AdafruitShim 同一份算法）
  fillEyeBody(x, y, w, h, rtx, rty, rbx, rby, slopeTopPx, slopeBotPx, color) {
    if (w <= 0 || h <= 0) return;
    const on = color ? 1 : 0;
    if (rtx > idiv(w, 2)) rtx = idiv(w, 2);
    if (rbx > idiv(w, 2)) rbx = idiv(w, 2);
    if (rty > idiv(h, 2)) rty = idiv(h, 2);
    if (rby > idiv(h, 2)) rby = idiv(h, 2);
    if (rty + rby > h) {
      const sum = rty + rby;
      const nt = idiv(rty * h, sum);
      const nb = idiv(rby * h, sum);
      rty = nt; rby = nb;
    }
    const span = (w > 1) ? (w - 1) : 1;
    for (let v = 0; v < h; ++v) {
      const py = y + v;
      if (py < 0 || py >= fb.h) continue;
      for (let u = 0; u < w; ++u) {
        const px = x + u;
        if (px < 0 || px >= fb.w) continue;
        let vt = 0;
        let vb = h - 1;
        if (slopeTopPx > 0) vt = idiv(slopeTopPx * u, span);
        else if (slopeTopPx < 0) vt = idiv(-slopeTopPx * (span - u), span);
        if (slopeBotPx > 0) vb = h - 1 - idiv(slopeBotPx * u, span);
        else if (slopeBotPx < 0) vb = h - 1 + idiv(slopeBotPx * (span - u), span);
        if (v < vt || v > vb) continue;
        let inside = true;
        if (rty > 0 && rtx > 0 && (v - vt) < rty) {
          let duT = -1;
          if (u < rtx) duT = rtx - u;
          else if (u >= w - rtx) duT = u - (w - 1 - rtx);
          if (duT >= 0) {
            const dv = rty - (v - vt);
            if (duT * duT / (rtx * rtx) + dv * dv / (rty * rty) > 1.0) inside = false;
          }
        }
        if (inside && rby > 0 && rbx > 0 && (vb - v) < rby) {
          let duB = -1;
          if (u < rbx) duB = rbx - u;
          else if (u >= w - rbx) duB = u - (w - 1 - rbx);
          if (duB >= 0) {
            const dv = rby - (vb - v);
            if (duB * duB / (rbx * rbx) + dv * dv / (rby * rby) > 1.0) inside = false;
          }
        }
        if (inside) fbSet(px, py, on);
      }
    }
  },

  fillEllipse(cx, cy, rx, ry, color) {
    if (rx <= 0 || ry <= 0) return;
    const on = color ? 1 : 0;
    let y1 = cy - ry, y2 = cy + ry;
    if (y1 < 0) y1 = 0;
    if (y2 >= fb.h) y2 = fb.h - 1;
    for (let py = y1; py <= y2; ++py) {
      const dy = py - cy;
      const ky = 1.0 - dy * dy / (ry * ry);
      if (ky < 0) continue;
      const half = Math.trunc(rx * Math.sqrt(ky));
      let xa = cx - half, xb = cx + half;
      if (xa < 0) xa = 0;
      if (xb >= fb.w) xb = fb.w - 1;
      for (let px = xa; px <= xb; ++px) fbSet(px, py, on);
    }
  },

  drawLine(x0, y0, x1, y1, color) {
    const on = color ? 1 : 0;
    let dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    let dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    const sx = (x0 < x1) ? 1 : -1;
    const sy = (y0 < y1) ? 1 : -1;
    let err = dx - dy;
    for (;;) {
      fbSet(x0, y0, on);
      if (x0 === x1 && y0 === y1) break;
      const e2 = 2 * err;
      if (e2 > -dy) { err -= dy; x0 += sx; }
      if (e2 < dx) { err += dx; y0 += sy; }
    }
  },

  fillTriangle(x0, y0, x1, y1, x2, y2, color) {    let minx = Math.min(x0, x1, x2), maxx = Math.max(x0, x1, x2);
    let miny = Math.min(y0, y1, y2), maxy = Math.max(y0, y1, y2);
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx >= fb.w) maxx = fb.w - 1;
    if (maxy >= fb.h) maxy = fb.h - 1;
    const on = color ? 1 : 0;
    const edge = (ax, ay, bx, by, px, py) => (px - ax) * (by - ay) - (py - ay) * (bx - ax) >= 0;
    for (let yy = miny; yy <= maxy; ++yy) {
      for (let xx = minx; xx <= maxx; ++xx) {
        const b0 = edge(x0, y0, x1, y1, xx, yy);
        const b1 = edge(x1, y1, x2, y2, xx, yy);
        const b2 = edge(x2, y2, x0, y0, xx, yy);
        if ((b0 && b1 && b2) || (!b0 && !b1 && !b2)) fbSet(xx, yy, on);
      }
    }
  }
};

// --- Arduino 环境垫片 ---
let __nowMs = 0;
function millis() { return __nowMs; }
function random(n) { return n > 0 ? Math.floor(Math.random() * n) : 0; }
function sqrt(v) { return Math.sqrt(v); }






























let BGCOLOR = 0;
let MAINCOLOR = 1;


const DEFAULT = 0;
const TIRED = 1;
const ANGRY = 2;
const HAPPY = 3;
const SURPRISED = 4;
const SLEEPY = 5;
const EVIL = 6;
const LOVING = 7;

const LAUGHING = 8;
const FUNNY = 9;
const SAD = 10;
const CRYING = 11;
const EMBARRASSED = 12;
const SHOCKED = 13;
const THINKING = 14;
const WINKING = 15;
const COOL = 16;
const DELICIOUS = 17;
const KISSY = 18;
const SILLY = 19;
const CONFUSED = 20;
const SPEAKING = 21;


const ON = 1;
const OFF = 0;


const SHAPE_TRIANGLE = 0;
const SHAPE_ROUNDRECT = 1;

const N = 1;
const NE = 2;
const E = 3;
const SE = 4;
const S = 5;
const SW = 6;
const W = 7;
const NW = 8;
















let screenWidth = 128;
let screenHeight = 64;
let frameInterval = 20;
let fpsTimer = 0;





let tired = 0;
let angry = 0;
let happy = 0;
let curious = 0;
let surprised = 0;
let sleepy = 0;
let evil = 0;
let loving = 0;
let cyclops = 0;

let cyclopsScalePct = 140;
let cyclopsOffsetX = 0;
let cyclopsOffsetY = 0;
let cyclopsBaseW = -1;
let cyclopsBaseH = -1;







let maskBuiltinFx = 0;




let eyeBaseShape = 0;
let eyeBaseShapeR = 0;




let eyeOffsetX = 0;
let eyeOffsetY = 0;
let eyeOffsetXR = 0;
let eyeOffsetYR = 0;




let mouthShape = 0;
let mouthWidth = 40;
let mouthHeight = 16;
let mouthOffsetX = 0;
let mouthOffsetY = 20;
let mouthRadiusPct = 0;
let mouthPulse = 0;
let mouthPulseAmpPct = 25;
let mouthPulsePeriodMs = 300;
let mouthPulseMode = 0;


let mouthHoleShape = 0;
let mouthHoleWidth = 0;
let mouthHoleHeight = 0;
let mouthHoleX = 0;
let mouthHoleY = 0;
let mouthHoleRadiusPct = 0;
let eyeL_open = 0;
let eyeR_open = 0;


let laughing = 0;
let funny = 0;
let sad = 0;
let crying = 0;
let embarrassed = 0;
let shocked = 0;
let thinking = 0;
let winking = 0;
let cool = 0;
let delicious = 0;
let kissy = 0;
let silly = 0;
let confusedEmo = 0;






let eyeLwidthDefault = 36;
let eyeLheightDefault = 36;
let eyeLwidthCurrent = eyeLwidthDefault;
let eyeLheightCurrent = 1;
let eyeLwidthNext = eyeLwidthDefault;
let eyeLheightNext = eyeLheightDefault;
let eyeLheightOffset = 0;


let eyeLborderRadiusDefault = 8;
let eyeLborderRadiusCurrent = eyeLborderRadiusDefault;
let eyeLborderRadiusNext = eyeLborderRadiusDefault;


let eyeLxDefault;
let eyeLyDefault;
let eyeLx;
let eyeLy;
let eyeLxNext;
let eyeLyNext;






let eyeRwidthDefault = eyeLwidthDefault;
let eyeRheightDefault = eyeLheightDefault;
let eyeRwidthCurrent = eyeRwidthDefault;
let eyeRheightCurrent = 1;
let eyeRwidthNext = eyeRwidthDefault;
let eyeRheightNext = eyeRheightDefault;
let eyeRheightOffset = 0;


let eyeRborderRadiusDefault = 8;
let eyeRborderRadiusCurrent = eyeRborderRadiusDefault;
let eyeRborderRadiusNext = eyeRborderRadiusDefault;


let eyeRxDefault;
let eyeRyDefault;
let eyeRx;
let eyeRy;
let eyeRxNext;
let eyeRyNext;






let eyelidsHeightMax = idiv(eyeLheightDefault, 2);
let eyelidsTiredHeight = 0;
let eyelidsTiredHeightNext = eyelidsTiredHeight;
let eyelidsAngryHeight = 0;
let eyelidsAngryHeightNext = eyelidsAngryHeight;
let eyelidsHappyBottomOffsetMax = (idiv(eyeLheightDefault, 2)) + 3;
let eyelidsHappyBottomOffset = 0;
let eyelidsHappyBottomOffsetNext = 0;


let eyeSurprisedEnlargement = 0;
let eyeSurprisedEnlargementNext = 0;
let eyeSleepyReduction = 0;
let eyeSleepyReductionNext = 0;
let eyeEvilSlant = 0;
let eyeEvilSlantNext = 0;
let eyelidsEvilHeight = 0;
let eyelidsEvilHeightNext = 0;
let eyeLovingOffset = 0;
let eyeLovingOffsetNext = 0;


let eyeLidExtraHeight = 0;
let eyeLidExtraHeightNext = 0;
let eyeLidExtraShape = SHAPE_TRIANGLE;
let eyeLidExtraShapeNext = SHAPE_TRIANGLE;
let eyeLidExtraEyes = 3;
let eyeLidExtraEyesNext = 3;
let eyeBottomLidExtra = 0;
let eyeBottomLidExtraNext = 0;
let eyeBottomLidShape = SHAPE_ROUNDRECT;
let eyeBottomLidShapeNext = SHAPE_ROUNDRECT;
let eyeBottomLidEyes = 3;
let eyeBottomLidEyesNext = 3;
let eyePupilSizeMod = 0;
let eyePupilSizeModNext = 0;
let eyePupilOffX_L = 0;
let eyePupilOffX_LNext = 0;
let eyePupilOffY_L = 0;
let eyePupilOffY_LNext = 0;
let eyePupilOffX_R = 0;
let eyePupilOffX_RNext = 0;
let eyePupilOffY_R = 0;
let eyePupilOffY_RNext = 0;





let pupilSizePct = 0;
let pupilOffXPct = 0;
let pupilOffYPct = 0;




let eyeShapeCustom = false;
let eyeRadiusTopPct = 0;
let eyeRadiusBottomPct = 0;
let eyeSlopeTopPct = 0;
let eyeSlopeBottomPct = 0;
let pupilWPct = 0;
let pupilHPct = 0;
let pupilShape = 0;
let pupilRadiusPct = 0;
let pupilSplit = true;
let pupilPulse = false;
let pupilPulseAmpPct = 25;
let pupilPulsePeriodMs = 900;
let pupilPulseMode = 0;

let pupilMoveEnabled = false;
let pupilPathX1Pct = 0;
let pupilPathY1Pct = 0;
let pupilPathX2Pct = 0;
let pupilPathY2Pct = 0;
let pupilPathTravelMs = 600;
let pupilPathHoldAMs = 600;
let pupilPathHoldBMs = 600;

let pupilPathRSplit = false;
let pupilPathRX1Pct = 0;
let pupilPathRY1Pct = 0;
let pupilPathRX2Pct = 0;
let pupilPathRY2Pct = 0;
let pupilPathRTravelMs = 600;
let pupilPathRHoldAMs = 600;
let pupilPathRHoldBMs = 600;
let pathCalcX = 0;
let pathCalcY = 0;
let pathCalcS = 0;

let pupilSyncW = 0;
let pupilSyncH = 0;






let lidTopMode = 255;
let lidTopWPct = 100;
let lidTopHPct = 0;
let lidTopDxPct = 0;
let lidTopDyPct = -50;
let lidBottomMode = 255;
let lidBottomWPct = 100;
let lidBottomHPct = 0;
let lidBottomDxPct = 0;
let lidBottomDyPct = 50;


let lidTopRadiusPct = 0;
let lidBottomRadiusPct = 0;



let lidSplit = false;
let lidTopModeR = 255;
let lidTopWPctR = 100;
let lidTopHPctR = 0;
let lidTopDxPctR = 0;
let lidTopDyPctR = -50;
let lidBottomModeR = 255;
let lidBottomWPctR = 100;
let lidBottomHPctR = 0;
let lidBottomDxPctR = 0;
let lidBottomDyPctR = 50;
let lidTopRadiusPctR = 0;
let lidBottomRadiusPctR = 0;
let roundCornerX = 0;
let roundCornerY = 0;




let eyeSplit = false;
let eyeRadiusTopPctR = 0;
let eyeRadiusBottomPctR = 0;
let eyeSlopeTopPctR = 0;
let eyeSlopeBottomPctR = 0;
let heartEyesR = false;
let heartLobePctR = 25;
let heartGapPctR = 25;
let heartLobeYPctR = 25;
let heartTipPctR = 50;
let pupilSizePctR = 0;
let pupilOffXPctR = 0;
let pupilOffYPctR = 0;
let pupilShapeR = 0;
let pupilWPctR = 0;
let pupilHPctR = 0;
let pupilRadiusPctR = 0;


let heartEyes = false;
let heartLobePct = 25;
let heartGapPct = 25;
let heartLobeYPct = 25;
let heartTipPct = 50;
let sleepMarks = true;
let lovingDeco = false;



let sizePulse = false;
let sizePulseAmpPct = 20;
let sizePulsePeriodMs = 1200;
let sizePulseMode = 0;


let spaceBetweenDefault = 10;
let spaceBetweenCurrent = spaceBetweenDefault;
let spaceBetweenNext = 10;






let hFlicker = 0;
let hFlickerAlternate = 0;
let hFlickerAmplitude = 2;


let vFlicker = 0;
let vFlickerAlternate = 0;
let vFlickerAmplitude = 10;


let autoblinker = 0;
let blinkInterval = 1;
let blinkIntervalVariation = 4;
let blinktimer = 0;


let idle = 0;
let idleInterval = 1;
let idleIntervalVariation = 3;
let idleAnimationTimer = 0;


let confused = 0;
let confusedAnimationTimer = 0;
let confusedAnimationDuration = 500;
let confusedToggle = 1;


let laugh = 0;
let laughAnimationTimer = 0;
let laughAnimationDuration = 500;
let laughToggle = 1;





let sweat = 0;
let sweatBorderradius = 3;


let sweat1XPosInitial = 2;
let sweat1XPos;
let sweat1YPos = 2;
let sweat1YPosMax;
let sweat1Height = 2;
let sweat1Width = 1;


let sweat2XPosInitial = 2;
let sweat2XPos;
let sweat2YPos = 2;
let sweat2YPosMax;
let sweat2Height = 2;
let sweat2Width = 1;


let sweat3XPosInitial = 2;
let sweat3XPos;
let sweat3YPos = 2;
let sweat3YPosMax;
let sweat3Height = 2;
let sweat3Width = 1;





let tear = 0;
let tearBorderradius = 3;


let tearL_X = 0;
let tearL_Y = 0;
let tearL_YMax;
let tearL_StartY = 0;
let tearL_Height = 2;
let tearL_Width = 1;
let tearL_Fall = -1;
let tearL_FallMax = 0;


let tearR_X = 0;
let tearR_Y = 0;
let tearR_YMax;
let tearR_StartY = 0;
let tearR_Height = 2;
let tearR_Width = 1;
let tearR_Fall = -1;
let tearR_FallMax = 0;









function initEyes(disp) {
        // display 由垫片提供（见文件顶部）
        screenWidth = 128;
        screenHeight = 64;
        frameInterval = 20;
        fpsTimer = 0;
        tired = 0;
        angry = 0;
        happy = 0;
        curious = 0;
        surprised = 0;
        sleepy = 0;
        evil = 0;
        loving = 0;
        laughing = 0;
        funny = 0;
        sad = 0;
        crying = 0;
        embarrassed = 0;
        shocked = 0;
        thinking = 0;
        winking = 0;
        cool = 0;
        delicious = 0;
        kissy = 0;
        silly = 0;
        confusedEmo = 0;
        cyclops = 0;
        eyeL_open = 0;
        eyeR_open = 0;
        eyeLwidthDefault = 36;
        eyeLheightDefault = 36;
        eyeLwidthCurrent = 36;
        eyeLheightCurrent = 1;
        eyeLwidthNext = 36;
        eyeLheightNext = 36;
        eyeLheightOffset = 0;
        eyeLborderRadiusDefault = 8;
        eyeLborderRadiusCurrent = 8;
        eyeLborderRadiusNext = 8;
        eyeRwidthDefault = 36;
        eyeRheightDefault = 36;
        eyeRwidthCurrent = 36;
        eyeRheightCurrent = 1;
        eyeRwidthNext = 36;
        eyeRheightNext = 36;
        eyeRheightOffset = 0;
        eyeRborderRadiusDefault = 8;
        eyeRborderRadiusCurrent = 8;
        eyeRborderRadiusNext = 8;
        spaceBetweenDefault = 10;
        spaceBetweenCurrent = 10;
        eyeLxDefault = idiv(((screenWidth) - (eyeLwidthDefault + spaceBetweenDefault + eyeRwidthDefault)), 2);
        eyeLyDefault = (idiv((screenHeight - eyeLheightDefault), 2));
        eyeLx = eyeLxDefault;
        eyeLy = eyeLyDefault;
        eyeLxNext = eyeLxDefault;
        eyeLyNext = eyeLyDefault;
        eyeRxDefault = eyeLx + eyeLwidthCurrent + spaceBetweenDefault;
        eyeRyDefault = eyeLy + idiv((eyeLheightDefault - eyeRheightDefault), 2);
        eyeRx = eyeRxDefault;
        eyeRy = eyeRyDefault;
        eyeRxNext = eyeRxDefault;
        eyeRyNext = eyeRyDefault;
        eyelidsHeightMax = 18;
        eyelidsTiredHeight = 0;
        eyelidsTiredHeightNext = 0;
        eyelidsAngryHeight = 0;
        eyelidsAngryHeightNext = 0;
        eyelidsHappyBottomOffsetMax = 21;
        eyelidsHappyBottomOffset = 0;
        eyelidsHappyBottomOffsetNext = 0;
        eyeSurprisedEnlargement = 0;
        eyeSurprisedEnlargementNext = 0;
        eyeSleepyReduction = 0;
        eyeSleepyReductionNext = 0;
        eyeEvilSlant = 0;
        eyeEvilSlantNext = 0;
        eyelidsEvilHeight = 0;
        eyelidsEvilHeightNext = 0;
        eyeLovingOffset = 0;
        eyeLovingOffsetNext = 0;
        eyeLidExtraHeight = 0;
        eyeLidExtraHeightNext = 0;
        eyeLidExtraShape = SHAPE_TRIANGLE;
        eyeLidExtraShapeNext = SHAPE_TRIANGLE;
        eyeLidExtraEyes = 3;
        eyeLidExtraEyesNext = 3;
        eyeBottomLidExtra = 0;
        eyeBottomLidExtraNext = 0;
        eyeBottomLidShape = SHAPE_ROUNDRECT;
        eyeBottomLidShapeNext = SHAPE_ROUNDRECT;
        eyeBottomLidEyes = 3;
        eyeBottomLidEyesNext = 3;
        eyePupilSizeMod = 0;
        eyePupilSizeModNext = 0;
        eyePupilOffX_L = 0;
        eyePupilOffX_LNext = 0;
        eyePupilOffY_L = 0;
        eyePupilOffY_LNext = 0;
        eyePupilOffX_R = 0;
        eyePupilOffX_RNext = 0;
        eyePupilOffY_R = 0;
        eyePupilOffY_RNext = 0;
        spaceBetweenNext = 10;
        hFlicker = 0;
        hFlickerAlternate = 0;
        hFlickerAmplitude = 2;
        vFlicker = 0;
        vFlickerAlternate = 0;
        vFlickerAmplitude = 10;
        autoblinker = 0;
        blinkInterval = 1;
        blinkIntervalVariation = 4;
        blinktimer = 0;
        idle = 0;
        idleInterval = 1;
        idleIntervalVariation = 3;
        idleAnimationTimer = 0;
        confused = 0;
        confusedAnimationTimer = 0;
        confusedAnimationDuration = 500;
        confusedToggle = 1;
        laugh = 0;
        laughAnimationTimer = 0;
        laughAnimationDuration = 500;
        laughToggle = 1;
        sweat = 0;
        sweatBorderradius = 3;
        sweat1XPosInitial = 2;
        sweat1XPos = 2;
        sweat1YPos = 2;
        sweat1YPosMax = 0;
        sweat1Height = 2;
        sweat1Width = 1;
        sweat2XPosInitial = 2;
        sweat2XPos = 2;
        sweat2YPos = 2;
        sweat2YPosMax = 0;
        sweat2Height = 2;
        sweat2Width = 1;
        sweat3XPosInitial = 2;
        sweat3XPos = 2;
        sweat3YPos = 2;
        sweat3YPosMax = 0;
        sweat3Height = 2;
        sweat3Width = 1;
        tear = 0;
        tearBorderradius = 3;
        tearL_X = 0;
        tearL_Y = 0;
        tearL_YMax = 0;
        tearL_Height = 2;
        tearL_Width = 1;
        tearR_X = 0;
        tearR_Y = 0;
        tearR_YMax = 0;
        tearR_Height = 2;
        tearR_Width = 1;
}







function begin(width, height, frameRate) {
        screenWidth = width;
        screenHeight = height;
        display.clearDisplay();
        display.display();
        eyeLheightCurrent = 1;
        eyeRheightCurrent = 1;
        setFramerate(frameRate);
    }





function update() {

        if (millis() - fpsTimer >= frameInterval)
        {
            drawEyes();
            fpsTimer = millis();
        }
    }









function setFramerate(fps) {
        frameInterval = idiv(1000, fps);
    }






function setDisplayColors(background, main) {
        BGCOLOR = background;
        MAINCOLOR = main;
    }






function setWidth(leftEye, rightEye) {
        eyeLwidthNext = leftEye;
        eyeRwidthNext = rightEye;
        eyeLwidthDefault = leftEye;
        eyeRwidthDefault = rightEye;
        cyclopsBaseW = -1;
    }






function setHeight(leftEye, rightEye) {
        eyeLheightNext = leftEye;
        eyeRheightNext = rightEye;
        eyeLheightDefault = leftEye;
        eyeRheightDefault = rightEye;
        cyclopsBaseH = -1;


        if (screenHeight > 8)
        {
            eyeLyDefault = idiv((screenHeight - eyeLheightDefault), 2);
            eyeLy = eyeLyDefault;
            eyeLyNext = eyeLyDefault;
            eyeRyDefault = eyeLyDefault + idiv((eyeLheightDefault - eyeRheightDefault), 2);
            eyeRy = eyeRyDefault;
            eyeRyNext = eyeRyDefault;
        }
    }






function setBorderradius(leftEye, rightEye) {
        eyeLborderRadiusNext = leftEye;
        eyeRborderRadiusNext = rightEye;
        eyeLborderRadiusDefault = leftEye;
        eyeRborderRadiusDefault = rightEye;
    }





function setSpacebetween(space) {
        spaceBetweenNext = space;
        spaceBetweenDefault = space;
    }











function setMood(mood) {
        heartEyes = false;
        switch (mood)
        {
        case TIRED:
            tired = 1;
            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            sweat = 0;
            tear = 0;
            break;
        case ANGRY:
            angry = 1;
            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            tired = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            sweat = 0;
            tear = 0;
            break;
        case HAPPY:
            happy = 1;
            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            tired = 0;
            angry = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            sweat = 0;
            tear = 0;
            break;
        case SURPRISED:
            surprised = 1;
            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            tired = 0;
            angry = 0;
            happy = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            sweat = 0;
            tear = 0;
            break;
        case SLEEPY:
            sleepy = 1;
            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            evil = 0;
            loving = 0;
            sweat = 0;
            tear = 0;
            break;
        case EVIL:
            evil = 1;
            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            loving = 0;
            sweat = 0;
            tear = 0;
            break;
        case LOVING:
            loving = 1;



            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            sweat = 0;
            tear = 0;
            break;
        case LAUGHING:
            laughing = 1;
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            sweat = 0;
            tear = 0;
            break;
        case FUNNY:
            funny = 1;
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            laughing = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            sweat = 0;
            tear = 0;
            break;
        case SAD:
            sad = 1;
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            laughing = 0;
            funny = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            sweat = 0;
            tear = 0;
            break;
        case CRYING:
            crying = 1;
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            laughing = 0;
            funny = 0;
            sad = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            sweat = 0;
            tear = 1;
            break;
        case EMBARRASSED:
            embarrassed = 1;
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            sweat = 1;
            tear = 0;
            break;
        case SHOCKED:
            shocked = 1;
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            sweat = 0;
            tear = 0;
            break;
        case THINKING:
            thinking = 1;
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            sweat = 0;
            tear = 0;
            break;
        case WINKING:
            winking = 1;
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            sweat = 0;
            tear = 0;
            break;
        case COOL:
            cool = 1;
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            sweat = 0;
            tear = 0;
            break;
        case DELICIOUS:
            delicious = 1;
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            sweat = 0;
            tear = 0;
            break;
        case KISSY:
            kissy = 1;
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            silly = 0;
            confusedEmo = 0;
            sweat = 0;
            tear = 0;
            break;
        case SILLY:
            silly = 1;
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            confusedEmo = 0;
            sweat = 0;
            tear = 0;
            break;
        case CONFUSED:
            confusedEmo = 1;
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            sweat = 0;
            tear = 0;
            break;
        default:
            tired = 0;
            angry = 0;
            happy = 0;
            surprised = 0;
            sleepy = 0;
            evil = 0;
            loving = 0;
            laughing = 0;
            funny = 0;
            sad = 0;
            crying = 0;
            embarrassed = 0;
            shocked = 0;
            thinking = 0;
            winking = 0;
            cool = 0;
            delicious = 0;
            kissy = 0;
            silly = 0;
            confusedEmo = 0;
            sweat = 0;
            tear = 0;
            break;
        }
    }







function setPosition(position) {
        switch (position)
        {
        case N:
            eyeLxNext = idiv(getScreenConstraint_X(), 2);
            eyeLyNext = 0;
            break;
        case NE:
            eyeLxNext = getScreenConstraint_X();
            eyeLyNext = 0;
            break;
        case E:
            eyeLxNext = getScreenConstraint_X();
            eyeLyNext = idiv(getScreenConstraint_Y(), 2);
            break;
        case SE:
            eyeLxNext = getScreenConstraint_X();
            eyeLyNext = getScreenConstraint_Y();
            break;
        case S:
            eyeLxNext = idiv(getScreenConstraint_X(), 2);
            eyeLyNext = getScreenConstraint_Y();
            break;
        case SW:
            eyeLxNext = 0;
            eyeLyNext = getScreenConstraint_Y();
            break;
        case W:
            eyeLxNext = 0;
            eyeLyNext = idiv(getScreenConstraint_Y(), 2);
            break;
        case NW:
            eyeLxNext = 0;
            eyeLyNext = 0;
            break;
        default:
            eyeLxNext = idiv(getScreenConstraint_X(), 2);
            eyeLyNext = idiv(getScreenConstraint_Y(), 2);
            break;
        }
    }









function setAutoblinker$1(active, interval, variation) {
        autoblinker = active;
        blinkInterval = interval;
        blinkIntervalVariation = variation;
    }




function setAutoblinker$2(active) {
        autoblinker = active;
    }









function setIdleMode$1(active, interval, variation) {
        idle = active;
        idleInterval = interval;
        idleIntervalVariation = variation;
    }




function setIdleMode$2(active) {
        idle = active;
    }







function setCuriosity(curiousBit) {
        curious = curiousBit;
    }





function setCyclopsScale(pct) {
        cyclopsScalePct = (pct < 100) ? 100 : ((pct > 300) ? 300 : pct);
        applyCyclopsScale(cyclops);
    }






function setCyclopsOffset(dx, dy) {
        if (dx < -32) dx = -32;
        if (dx > 32) dx = 32;
        if (dy < -32) dy = -32;
        if (dy > 32) dy = 32;
        cyclopsOffsetX = dx;
        cyclopsOffsetY = dy;
    }










function setMaskBuiltinFx(on) {
        maskBuiltinFx = on;
    }










function setEyeBaseShape(shape) {
        eyeBaseShape = (shape > 5) ? 0 : shape;
    }

function setEyeBaseShapeR(shape) {
        eyeBaseShapeR = (shape > 5) ? 0 : shape;
    }

function setEyeOffset(dx, dy) {
        eyeOffsetX = dx;
        eyeOffsetY = dy;
    }




function setEyeOffsetR(dx, dy) {
        eyeOffsetXR = dx;
        eyeOffsetYR = dy;
    }










function setMouth(shape, w, h, dx, dy, radius) {
        mouthShape = shape;
        mouthWidth = (w < 2) ? 2 : w;
        mouthHeight = (h < 2) ? 2 : h;
        mouthOffsetX = dx;
        mouthOffsetY = dy;
        mouthRadiusPct = (radius > 100) ? 100 : radius;
    }














function setMouthHole(shape, w, h, dx, dy, radius) {
        mouthHoleShape = shape;
        mouthHoleWidth = w;
        mouthHoleHeight = h;
        mouthHoleX = dx;
        mouthHoleY = dy;
        mouthHoleRadiusPct = (radius > 100) ? 100 : radius;
    }

function setMouthPulse(on, ampPct, period, mode) {
        mouthPulse = on;
        mouthPulseAmpPct = (ampPct > 100) ? 100 : ampPct;
        mouthPulsePeriodMs = (period < 120) ? 120 : period;
        mouthPulseMode = (mode > 2) ? 0 : mode;
    }




function clearMouth() {
        mouthShape = 0;
    }

function setCyclops(cyclopsBit) {
        cyclops = cyclopsBit;




        applyCyclopsScale(cyclopsBit);
        if (cyclopsBit) {
            spaceBetweenNext = 0;
            eyeLxDefault = idiv((screenWidth - eyeLwidthDefault), 2);
        } else {
            spaceBetweenNext = spaceBetweenDefault;
            eyeLxDefault = idiv((screenWidth - (eyeLwidthDefault + spaceBetweenDefault + eyeRwidthDefault)), 2);
        }
        eyeLxNext = eyeLxDefault;
    }




function applyCyclopsScale(on) {
        if (on) {
            if (cyclopsBaseW < 0) {
                cyclopsBaseW = eyeLwidthDefault;
                cyclopsBaseH = eyeLheightDefault;
            }
            if (cyclopsBaseW < 4 || cyclopsBaseH < 4) return;
let w = idiv(cyclopsBaseW * cyclopsScalePct, 100);
let maxW = screenWidth - 6;
            if (maxW < 8) return;
            if (w > maxW) w = maxW;
let h = idiv(cyclopsBaseH * w, cyclopsBaseW);
let maxH = screenHeight - 6;
            if (maxH > 8 && h > maxH) {
                h = maxH;
                w = idiv(cyclopsBaseW * h, cyclopsBaseH);
            }
            eyeLwidthDefault = w;
            eyeLheightDefault = h;
            eyeRwidthDefault = w;
            eyeRheightDefault = h;
            eyeLwidthCurrent = w;
            eyeLheightCurrent = h;
            eyeLwidthNext = w;
            eyeLheightNext = h;
            eyeLyDefault = idiv((screenHeight - h), 2);
            eyeLy = eyeLyDefault;
            eyeLyNext = eyeLyDefault;
        } else {
            if (cyclopsBaseW >= 0) {
                eyeLwidthDefault = cyclopsBaseW;
                eyeLheightDefault = cyclopsBaseH;
                eyeRwidthDefault = cyclopsBaseW;
                eyeRheightDefault = cyclopsBaseH;
                eyeLwidthCurrent = cyclopsBaseW;
                eyeLheightCurrent = cyclopsBaseH;
                eyeLwidthNext = cyclopsBaseW;
                eyeLheightNext = cyclopsBaseH;
                cyclopsBaseW = -1;
                cyclopsBaseH = -1;
            }
            eyeLyDefault = idiv((screenHeight - eyeLheightDefault), 2);
            eyeLy = eyeLyDefault;
            eyeLyNext = eyeLyDefault;
        }
    }








function setHFlicker$1(flickerBit, Amplitude) {
        hFlicker = flickerBit;
        hFlickerAmplitude = Amplitude;
    }




function setHFlicker$2(flickerBit) {
        hFlicker = flickerBit;
    }






function setVFlicker$1(flickerBit, Amplitude) {
        vFlicker = flickerBit;
        vFlickerAmplitude = Amplitude;
    }




function setVFlicker$2(flickerBit) {
        vFlicker = flickerBit;
    }







function setSweat(sweatBit) {
        sweat = sweatBit;
    }







function setTear(tearBit) {
        tear = tearBit;
    }







function setPupilSizePercent(pct) {
        pupilSizePct = pct;
    }







function setPupilOffsetPercent(dx_pct, dy_pct) {
        pupilOffXPct = dx_pct;
        pupilOffYPct = dy_pct;
    }













function setCustomEyeShape(enable, radiusTopPct, radiusBottomPct, slopeTopPct, slopeBottomPct) {
        eyeShapeCustom = enable;
        eyeRadiusTopPct = radiusTopPct;
        eyeRadiusBottomPct = radiusBottomPct;
        eyeSlopeTopPct = slopeTopPct;
        eyeSlopeBottomPct = slopeBottomPct;
    }





function setEyeSplit(on) {
        eyeSplit = on;
    }




function setPupilSplit(on) {
        pupilSplit = on;
    }









function setPupilPath(enabled, x1Pct, y1Pct, x2Pct, y2Pct, travelMs, holdAMs, holdBMs) {
        pupilMoveEnabled = enabled;
        pupilPathX1Pct = pupilPathClamp(x1Pct);
        pupilPathY1Pct = pupilPathClamp(y1Pct);
        pupilPathX2Pct = pupilPathClamp(x2Pct);
        pupilPathY2Pct = pupilPathClamp(y2Pct);
        if (travelMs < 60) travelMs = 60;
        if (travelMs > 4000) travelMs = 4000;
        if (holdAMs > 6000) holdAMs = 6000;
        if (holdBMs > 6000) holdBMs = 6000;
        pupilPathTravelMs = travelMs;
        pupilPathHoldAMs = holdAMs;
        pupilPathHoldBMs = holdBMs;
    }




function pupilPathClamp(pct) {
        if (pct < -100) return -100;
        if (pct > 100) return 100;
        return pct;
    }




function setPupilPathR(enabled, x1Pct, y1Pct, x2Pct, y2Pct, travelMs, holdAMs, holdBMs) {
        pupilPathRSplit = enabled;
        pupilPathRX1Pct = pupilPathClamp(x1Pct);
        pupilPathRY1Pct = pupilPathClamp(y1Pct);
        pupilPathRX2Pct = pupilPathClamp(x2Pct);
        pupilPathRY2Pct = pupilPathClamp(y2Pct);
        if (travelMs < 60) travelMs = 60;
        if (travelMs > 4000) travelMs = 4000;
        if (holdAMs > 6000) holdAMs = 6000;
        if (holdBMs > 6000) holdBMs = 6000;
        pupilPathRTravelMs = travelMs;
        pupilPathRHoldAMs = holdAMs;
        pupilPathRHoldBMs = holdBMs;
    }




function calcPupilPath(x1Pct, y1Pct, x2Pct, y2Pct, travelMs, holdAMs, holdBMs, refW, refH) {
let travel = travelMs;
        if (travel < 60) travel = 60;
let holdA = holdAMs;
let holdB = holdBMs;
let cycle = holdA + holdB + travel + travel;
let t = Math.trunc(millis() % cycle);
let s = 0;
        if (t < holdA)
            s = 0;
        else if (t < holdA + travel)
            s = 1.0 * (t - holdA) / travel;
        else if (t < holdA + travel + holdB)
            s = 1;
        else
        {
let back = t - (holdA + travel + holdB);
            if (back > travel) back = travel;
            s = 1.0 - 1.0 * back / travel;
        }
        s = s * s * (3.0 - 2.0 * s);
        pathCalcS = s;
let xPct = x1Pct + (x2Pct - x1Pct) * s;
let yPct = y1Pct + (y2Pct - y1Pct) * s;
        pathCalcX = Math.trunc(xPct * refW / 100);
        pathCalcY = Math.trunc(yPct * refH / 100);
    }




function setCustomEyeShapeR(radiusTopPct, radiusBottomPct, slopeTopPct, slopeBottomPct) {
        eyeRadiusTopPctR = radiusTopPct;
        eyeRadiusBottomPctR = radiusBottomPct;
        eyeSlopeTopPctR = slopeTopPct;
        eyeSlopeBottomPctR = slopeBottomPct;
    }







function setPupilShape(shape, wPct, hPct) {
        pupilShape = shape;
        pupilWPct = wPct;
        pupilHPct = hPct;
    }




function setPupilShapeR(shape, wPct, hPct, radiusPct) {
        pupilShapeR = shape;
        pupilWPctR = wPct;
        pupilHPctR = hPct;
        pupilRadiusPctR = radiusPct;
    }

function setPupilSizePercentR(pct) {
        pupilSizePctR = pct;
    }

function setPupilOffsetPercentR(dx, dy) {
        pupilOffXPctR = dx;
        pupilOffYPctR = dy;
    }




function setHeartShapeR(lobePct, gapPct, lobeYPct, tipPct) {
        heartLobePctR = lobePct;
        heartGapPctR = gapPct;
        heartLobeYPctR = lobeYPct;
        heartTipPctR = tipPct;
    }




function setHeartEyesR(on) {
        heartEyesR = on;
    }





function setPupilRadius(radiusPct) {
        pupilRadiusPct = radiusPct;
    }








function setPupilPulse(enable, ampPct, periodMs, mode) {
        pupilPulse = enable;
        if (ampPct > 80) ampPct = 80;
        if (periodMs < 200) periodMs = 200;
        if (periodMs > 8000) periodMs = 8000;
        if (mode > 2) mode = 0;
        pupilPulseAmpPct = ampPct;
        pupilPulsePeriodMs = periodMs;
        pupilPulseMode = mode;
    }







function setManualLid(topMode, topHeightPct, bottomMode, bottomHeightPct) {
        if (topMode == 255 && bottomMode == 255)
        {
            lidTopMode = 255;
            lidBottomMode = 255;
            return;
        }
        lidTopMode = topMode;
        lidTopWPct = 100;
        lidTopHPct = topHeightPct;
        lidTopDxPct = 0;
        lidTopDyPct = -50;
        lidBottomMode = bottomMode;
        lidBottomWPct = 100;
        lidBottomHPct = bottomHeightPct;
        lidBottomDxPct = 0;
        lidBottomDyPct = 50;
    }










function setTopLid(mode, wPct, hPct, dxPct, dyPct) {
        lidTopMode = mode;
        lidTopWPct = wPct;
        lidTopHPct = hPct;
        lidTopDxPct = dxPct;
        lidTopDyPct = dyPct;
    }




function setBottomLid(mode, wPct, hPct, dxPct, dyPct) {
        lidBottomMode = mode;
        lidBottomWPct = wPct;
        lidBottomHPct = hPct;
        lidBottomDxPct = dxPct;
        lidBottomDyPct = dyPct;
    }






function setLidRadius(topPct, botPct) {
        lidTopRadiusPct = topPct > 100 ? 100 : topPct;
        lidBottomRadiusPct = botPct > 100 ? 100 : botPct;
    }




function setLidRadiusR(topPct, botPct) {
        lidTopRadiusPctR = topPct > 100 ? 100 : topPct;
        lidBottomRadiusPctR = botPct > 100 ? 100 : botPct;
    }






function setLidSplit(split) {
        lidSplit = split;
    }




function setTopLidR(mode, wPct, hPct, dxPct, dyPct) {
        lidTopModeR = mode;
        lidTopWPctR = wPct;
        lidTopHPctR = hPct;
        lidTopDxPctR = dxPct;
        lidTopDyPctR = dyPct;
    }




function setBottomLidR(mode, wPct, hPct, dxPct, dyPct) {
        lidBottomModeR = mode;
        lidBottomWPctR = wPct;
        lidBottomHPctR = hPct;
        lidBottomDxPctR = dxPct;
        lidBottomDyPctR = dyPct;
    }









function setSizePulse$1(enable, ampPct, periodMs, mode) {
        sizePulse = enable;
        if (ampPct > 80) ampPct = 80;
        if (periodMs < 200) periodMs = 200;
        if (periodMs > 8000) periodMs = 8000;
        if (mode > 2) mode = 0;
        sizePulseAmpPct = ampPct;
        sizePulsePeriodMs = periodMs;
        sizePulseMode = mode;
    }




function setSizePulse$2(enable) {
        sizePulse = enable;
    }







function setHeartEyes(enable) {
        heartEyes = enable;
    }









function setHeartShape(lobePct, gapPct, lobeYPct, tipPct) {
        heartLobePct = lobePct;
        heartGapPct = gapPct;
        heartLobeYPct = lobeYPct;
        heartTipPct = tipPct;
    }





function setSleepMarks(enable) {
        sleepMarks = enable;
    }




function setLovingDeco(enable) {
        lovingDeco = enable;
    }









function getScreenConstraint_X() {





        if (cyclops)
        {
let c = screenWidth - eyeLwidthCurrent;
            return (c < 0) ? 0 : c;
        }
        return screenWidth - eyeLwidthCurrent - spaceBetweenCurrent - eyeRwidthCurrent;
    }





function getScreenConstraint_Y() {
        return screenHeight - eyeLheightDefault;
    }










function close$1() {
        eyeLheightNext = 1;
        eyeRheightNext = 1;
        eyeL_open = 0;
        eyeR_open = 0;
    }




function open$1() {
        eyeL_open = 1;
        eyeR_open = 1;
    }




function blink$1() {
        close();
        open();
    }








function close$2(left, right) {
        if (left)
        {
            eyeLheightNext = 1;
            eyeL_open = 0;
        }
        if (right)
        {
            eyeRheightNext = 1;
            eyeR_open = 0;
        }
    }






function open$2(left, right) {
        if (left)
        {
            eyeL_open = 1;
        }
        if (right)
        {
            eyeR_open = 1;
        }
    }






function blink$2(left, right) {
        close(left, right);
        open(left, right);
    }








function anim_confused() {
        confused = 1;
    }




function anim_laugh() {
        laugh = 1;
    }










function fillRoundTriangle(x1, y1, x2, y2, x3, y3, r, color) {
        if (r <= 0)
        {
            display.fillTriangle(x1, y1, x2, y2, x3, y3, color);
            return;
        }
let ok = cornerCenter(x1, y1, x2, y2, x3, y3, r);
let c0x = roundCornerX, c0y = roundCornerY;
        if (ok) ok = cornerCenter(x2, y2, x3, y3, x1, y1, r);
let c1x = roundCornerX, c1y = roundCornerY;
        if (ok) ok = cornerCenter(x3, y3, x1, y1, x2, y2, r);
let c2x = roundCornerX, c2y = roundCornerY;
        if (!ok)
        {
            display.fillTriangle(x1, y1, x2, y2, x3, y3, color);
            return;
        }
        display.fillTriangle(c0x, c0y, c1x, c1y, c2x, c2y, color);
        display.fillEllipse(c0x, c0y, r, r, color);
        display.fillEllipse(c1x, c1y, r, r, color);
        display.fillEllipse(c2x, c2y, r, r, color);
    }





function cornerCenter(ax, ay, bx, by, cx, cy, r) {
let ux = bx - ax, uy = by - ay;
let vx = cx - ax, vy = cy - ay;
let lu = sqrt(ux * ux + uy * uy);
let lv = sqrt(vx * vx + vy * vy);
        if (lu < 1e-6 || lv < 1e-6)
            return false;
        ux /= lu;
        uy /= lu;
        vx /= lv;
        vy /= lv;
let cosT = ux * vx + uy * vy;
        if (cosT > 0.999 || cosT < -0.999)
            return false;
let sinHalf = sqrt((1.0 - cosT) / 2.0);
        if (sinHalf < 1e-4)
            return false;
let px2 = ux + vx, py2 = uy + vy;
let lp = sqrt(px2 * px2 + py2 * py2);
        if (lp < 1e-6)
            return false;
        px2 /= lp;
        py2 /= lp;
        roundCornerX = Math.trunc(ax + px2 * (r / sinHalf) + 0.5);
        roundCornerY = Math.trunc(ay + py2 * (r / sinHalf) + 0.5);
        return true;
    }




function fillPupilEllipseRows(x0, y0, w, h) {
        if (w < 1 || h < 1) return;
        for (let dy = 0; dy < h; dy++)
        {
let ny = (2.0 * (dy + 0.5) / h) - 1.0;
let k = 1.0 - ny * ny;
            if (k < 0) k = 0;
let halfW = Math.trunc(0.5 * w * sqrt(k));
            if (halfW < 1) halfW = 1;
            display.fillRoundRect(x0 + idiv(w, 2) - halfW, y0 + dy, halfW * 2, 1, 0, BGCOLOR);
        }
    }

function fillPupilHalfEllipseRows(x0, y0, w, h, upper) {
        if (w < 1 || h < 1) return;
        for (let dy = 0; dy < h; dy++)
        {
            if (upper ? (dy > idiv((h - 1), 2)) : (dy < idiv(h, 2))) continue;
let ny = (2.0 * (dy + 0.5) / h) - 1.0;
let k = 1.0 - ny * ny;
            if (k < 0) k = 0;
let halfW = Math.trunc(0.5 * w * sqrt(k));
            if (halfW < 1) halfW = 1;
            display.fillRoundRect(x0 + idiv(w, 2) - halfW, y0 + dy, halfW * 2, 1, 0, BGCOLOR);
        }
    }





function drawEyes() {

    // ★ 2026-11-29 maskBuiltinFx 打开时（编辑器里恒为 1），外观必须 100% 由参数表决定：
    //   清掉 setMood 塞进来的表情标志。否则「难过」瞳孔缩到 7px、「惊讶」放大到 15px、
    //   「爱慕」压扁、「尴尬」加汗滴、「思考」斜看… 全都会盖在你调的参数上 ——
    //   "全部重置成原始眼球"之后 22 个表情还是各不相同，就是这个原因。
    //   汗滴/泪滴/心形眼是用户自己开的叠加开关，不在此列。
    if (maskBuiltinFx) {
        tired = angry = happy = surprised = sleepy = evil = loving = 0;
        laughing = funny = sad = crying = embarrassed = shocked = thinking = 0;
        winking = cool = delicious = kissy = silly = confusedEmo = 0;
    }




        if (cyclops)
        {
            eyeRwidthCurrent = 0;
            eyeRheightCurrent = 0;
            spaceBetweenCurrent = 0;

            applyCyclopsScale(true);
            eyeLxDefault = idiv((screenWidth - eyeLwidthDefault), 2);
        }


        if (curious)
        {

            if (eyeLxNext <= 10)
            {
                eyeLheightOffset = 8;
            }

            else if (eyeLxNext >= (getScreenConstraint_X() - 10) && cyclops)
            {
                eyeLheightOffset = 8;
            }
            else
            {
                eyeLheightOffset = 0;
            }

            if (eyeRxNext >= screenWidth - eyeRwidthCurrent - 10)
            {
                eyeRheightOffset = 8;
            }
            else
            {
                eyeRheightOffset = 0;
            }
        }
        else
        {
            eyeLheightOffset = 0;
            eyeRheightOffset = 0;
        }


        eyeLheightCurrent = smooth1(eyeLheightCurrent, eyeLheightNext + eyeLheightOffset);





let eyeVCenterFix = idiv((eyeLheightDefault - eyeLheightCurrent), 2);
        eyeLy -= idiv(eyeLheightOffset, 2);

        eyeRheightCurrent = smooth1(eyeRheightCurrent, eyeRheightNext + eyeRheightOffset);



        eyeRy -= idiv(eyeRheightOffset, 2);


        if (eyeL_open)
        {

            if (eyeLheightCurrent <= 1 + eyeLheightOffset)
            {
                eyeLheightNext = eyeLheightDefault;
            }
        }
        if (eyeR_open)
        {

            if (eyeRheightCurrent <= 1 + eyeRheightOffset)
            {
                eyeRheightNext = eyeRheightDefault;
            }
        }


        eyeLwidthCurrent = smooth1(eyeLwidthCurrent, eyeLwidthNext);

        eyeRwidthCurrent = smooth1(eyeRwidthCurrent, eyeRwidthNext);


        spaceBetweenCurrent = idiv((spaceBetweenCurrent + spaceBetweenNext), 2);


        eyeLx = idiv((eyeLx + eyeLxNext), 2);
        eyeLy = idiv((eyeLy + eyeLyNext), 2);


        eyeRxNext = eyeLxNext + eyeLwidthCurrent + spaceBetweenCurrent;
        eyeRyNext = eyeLyNext + idiv((eyeLheightDefault - eyeRheightDefault), 2);
        eyeRx = idiv((eyeRx + eyeRxNext), 2);
        eyeRy = idiv((eyeRy + eyeRyNext), 2);


        eyeLborderRadiusCurrent = idiv((eyeLborderRadiusCurrent + eyeLborderRadiusNext), 2);

        eyeRborderRadiusCurrent = idiv((eyeRborderRadiusCurrent + eyeRborderRadiusNext), 2);




        if (autoblinker)
        {

            if (millis() >= blinktimer)
            {
                blink();
                blinktimer = millis() + (blinkInterval * 1000) + (random(blinkIntervalVariation) * 1000);
            }
        }


        if (laugh)
        {
            if (laughToggle)
            {
                setVFlicker(1, 5);
                laughAnimationTimer = millis();
                laughToggle = 0;
            }
            else if (millis() >= laughAnimationTimer + laughAnimationDuration)
            {
                setVFlicker(0, 0);
                laughToggle = 1;
                laugh = 0;
            }
        }


        if (confused)
        {
            if (confusedToggle)
            {
                setHFlicker(1, 20);
                confusedAnimationTimer = millis();
                confusedToggle = 0;
            }
            else if (millis() >= confusedAnimationTimer + confusedAnimationDuration)
            {
                setHFlicker(0, 0);
                confusedToggle = 1;
                confused = 0;
            }
        }


        if (idle)
        {
            if (millis() >= idleAnimationTimer)
            {
                eyeLxNext = random(getScreenConstraint_X());
                eyeLyNext = random(getScreenConstraint_Y());
                idleAnimationTimer = millis() + (idleInterval * 1000) + (random(idleIntervalVariation) * 1000);
            }
        }


        if (hFlicker)
        {
            if (hFlickerAlternate)
            {
                eyeLx += hFlickerAmplitude;
                eyeRx += hFlickerAmplitude;
            }
            else
            {
                eyeLx -= hFlickerAmplitude;
                eyeRx -= hFlickerAmplitude;
            }
            hFlickerAlternate = !hFlickerAlternate;
        }


        if (vFlicker)
        {
            if (vFlickerAlternate)
            {
                eyeLy += vFlickerAmplitude;
                eyeRy += vFlickerAmplitude;
            }
            else
            {
                eyeLy -= vFlickerAmplitude;
                eyeRy -= vFlickerAmplitude;
            }
            vFlickerAlternate = !vFlickerAlternate;
        }


        if (cyclops)
        {
            eyeRwidthCurrent = 0;
            eyeRheightCurrent = 0;
            spaceBetweenCurrent = 0;
        }









        if (tired)
        {
            eyelidsTiredHeightNext = idiv(eyeLheightCurrent, 2);
            eyelidsAngryHeightNext = 0;
        }
        else
        {
            eyelidsTiredHeightNext = 0;
        }

        if (angry)
        {
            eyelidsAngryHeightNext = idiv(eyeLheightCurrent, 2);
            eyelidsTiredHeightNext = 0;
        }
        else
        {
            eyelidsAngryHeightNext = 0;
        }

        if (happy)
        {
            eyelidsHappyBottomOffsetNext = idiv(eyeLheightCurrent, 2);
        }
        else
        {
            eyelidsHappyBottomOffsetNext = 0;
        }

        if (surprised)
        {
            eyeSurprisedEnlargementNext = 4;
        }
        else
        {
            eyeSurprisedEnlargementNext = 0;
        }

        if (sleepy)
        {
            eyeSleepyReductionNext = idiv(eyeLheightCurrent, 3);
        }
        else
        {
            eyeSleepyReductionNext = 0;
        }

        if (evil)
        {
            eyeEvilSlantNext = 3;
            eyelidsEvilHeightNext = idiv(eyeLheightCurrent, 2);
        }
        else
        {
            eyeEvilSlantNext = 0;
            eyelidsEvilHeightNext = 0;
        }

        if (loving)
        {
            eyeLovingOffsetNext = 2;
        }
        else
        {
            eyeLovingOffsetNext = 0;
        }


        eyeLidExtraHeightNext = 0;
        eyeLidExtraShapeNext = SHAPE_TRIANGLE;
        eyeLidExtraEyesNext = 3;
        eyeBottomLidExtraNext = 0;
        eyeBottomLidShapeNext = SHAPE_ROUNDRECT;
        eyeBottomLidEyesNext = 3;
        if (laughing)
        {
            eyeLidExtraHeightNext = idiv(eyeLheightCurrent, 5);
            eyeBottomLidExtraNext = idiv(eyeLheightCurrent, 6);
        }
        else if (funny)
        {
            eyeLidExtraHeightNext = idiv(eyeLheightCurrent, 3);
            eyeLidExtraEyesNext = 1;
        }
        else if (sad)
        {
            eyeLidExtraHeightNext = idiv(eyeLheightCurrent, 2);
        }
        else if (crying)
        {
            eyeLidExtraHeightNext = idiv(eyeLheightCurrent * 2, 3);
        }
        else if (embarrassed)
        {
            eyeLidExtraHeightNext = idiv(eyeLheightCurrent, 4);
            eyeBottomLidExtraNext = idiv(eyeLheightCurrent, 4);
        }
        else if (thinking)
        {
            eyeLidExtraHeightNext = idiv(eyeLheightCurrent, 3);
            eyeLidExtraShapeNext = SHAPE_TRIANGLE;
            eyeLidExtraEyesNext = 3;
        }
        else if (winking)
        {

            eyeBottomLidExtraNext = idiv(eyeLheightCurrent, 6);
            eyeBottomLidShapeNext = SHAPE_ROUNDRECT;
            eyeBottomLidEyesNext = 3;
        }
        else if (cool)
        {
            eyeLidExtraHeightNext = idiv(eyeLheightCurrent, 3);
            eyeLidExtraShapeNext = SHAPE_ROUNDRECT;
        }
        else if (delicious)
        {
            eyeBottomLidExtraNext = idiv(eyeLheightCurrent, 3);
            eyeLidExtraHeightNext = idiv(eyeLheightCurrent, 6);
        }
        else if (kissy)
        {
            eyeBottomLidExtraNext = idiv(eyeLheightCurrent, 3);
            eyeLidExtraHeightNext = idiv(eyeLheightCurrent, 4);
        }
        else if (silly)
        {

        }




        eyePupilSizeModNext = 0;
        eyePupilOffX_LNext = 0;
        eyePupilOffY_LNext = 0;
        eyePupilOffX_RNext = 0;
        eyePupilOffY_RNext = 0;



        // ★ 2026-11-29 这一整块是「按表情改瞳孔大小/位置」（难过瞳孔缩小、思考斜看…），
        //   原来不受 maskBuiltinFx 管，导致「全部重置成原始眼球」后点不同表情瞳孔
        //   仍是 4px / 7px / 15px 各不相同 —— 参数表里明明都是同一个 10px。
        //   maskBuiltinFx 的语义就是"外观 100% 由参数表决定"，这里一并纳管。
        if (!maskBuiltinFx)
        {
        if (tired)
        {
            eyePupilOffY_LNext = 3;
            eyePupilOffY_RNext = 3;
        }

        if (angry)
        {
            eyePupilOffY_LNext = 2;
            eyePupilOffY_RNext = 2;
        }

        if (happy)
        {
            eyePupilOffY_LNext = -2;
            eyePupilOffY_RNext = -2;
        }


        if (sleepy)
        {
            eyePupilOffY_LNext = 5;
            eyePupilOffY_RNext = 5;
        }

        if (evil)
        {
            eyePupilOffX_LNext = -3;
            eyePupilOffX_RNext = 3;
            eyePupilSizeModNext = 2;
        }

        if (loving)
        {
            eyePupilOffY_LNext = -3;
            eyePupilOffY_RNext = -3;
            eyePupilSizeModNext = 2;
        }


        if (laughing)
        {

        }
        else if (funny)
        {

        }
        else if (sad)
        {
            eyePupilSizeModNext = 6;
            eyePupilOffY_LNext = 2;
            eyePupilOffY_RNext = 2;
        }
        else if (crying)
        {
            eyePupilSizeModNext = 8;
            eyePupilOffY_LNext = 3;
            eyePupilOffY_RNext = 3;
        }
        else if (embarrassed)
        {
            eyePupilSizeModNext = 4;
            eyePupilOffX_LNext = 3;
            eyePupilOffY_LNext = 4;
            eyePupilOffX_RNext = 3;
            eyePupilOffY_RNext = 4;
        }
        else if (shocked)
        {

        }
        else if (thinking)
        {
            eyePupilSizeModNext = 2;
            eyePupilOffX_LNext = 3;
            eyePupilOffY_LNext = -5;
            eyePupilOffX_RNext = 3;
            eyePupilOffY_RNext = 3;
        }
        else if (winking)
        {

        }
        else if (cool)
        {
            eyePupilSizeModNext = 4;
            eyePupilOffX_LNext = -4;
            eyePupilOffY_LNext = 1;
            eyePupilOffX_RNext = -4;
            eyePupilOffY_RNext = 1;
        }
        else if (delicious)
        {
            eyePupilSizeModNext = 4;
            eyePupilOffY_LNext = -2;
            eyePupilOffY_RNext = -2;
        }
        else if (kissy)
        {
            eyePupilSizeModNext = 2;
            eyePupilOffY_LNext = -3;
            eyePupilOffY_RNext = -3;
        }
        else if (silly)
        {
            eyePupilSizeModNext = 2;
            eyePupilOffX_LNext = 3;
            eyePupilOffX_RNext = -3;
        }
        else if (confusedEmo)
        {
            eyePupilSizeModNext = 2;
            eyePupilOffX_LNext = 3;
            eyePupilOffX_RNext = -3;
        }
        }





        eyeSurprisedEnlargement = idiv((eyeSurprisedEnlargement + eyeSurprisedEnlargementNext), 2);
        eyeSleepyReduction = idiv((eyeSleepyReduction + eyeSleepyReductionNext), 2);
        eyeEvilSlant = idiv((eyeEvilSlant + eyeEvilSlantNext), 2);
        eyeLovingOffset = idiv((eyeLovingOffset + eyeLovingOffsetNext), 2);
        eyelidsTiredHeight = idiv((eyelidsTiredHeight + eyelidsTiredHeightNext), 2);
        eyelidsAngryHeight = idiv((eyelidsAngryHeight + eyelidsAngryHeightNext), 2);
        eyelidsHappyBottomOffset = idiv((eyelidsHappyBottomOffset + eyelidsHappyBottomOffsetNext), 2);
        eyeLidExtraHeight = idiv((eyeLidExtraHeight + eyeLidExtraHeightNext), 2);
        eyeBottomLidExtra = idiv((eyeBottomLidExtra + eyeBottomLidExtraNext), 2);
        eyeLidExtraShape = eyeLidExtraShapeNext;
        eyeBottomLidShape = eyeBottomLidShapeNext;
        eyeLidExtraEyes = eyeLidExtraEyesNext;
        eyeBottomLidEyes = eyeBottomLidEyesNext;
        eyePupilSizeMod = idiv((eyePupilSizeMod + eyePupilSizeModNext), 2);
        eyePupilOffX_L = idiv((eyePupilOffX_L + eyePupilOffX_LNext), 2);
        eyePupilOffY_L = idiv((eyePupilOffY_L + eyePupilOffY_LNext), 2);
        eyePupilOffX_R = idiv((eyePupilOffX_R + eyePupilOffX_RNext), 2);
        eyePupilOffY_R = idiv((eyePupilOffY_R + eyePupilOffY_RNext), 2);
        eyelidsEvilHeight = idiv((eyelidsEvilHeight + eyelidsEvilHeightNext), 2);


let drawEyeLx = eyeLx;
let drawEyeLy = eyeLy + eyeVCenterFix;
let drawEyeRx = eyeRx;



let drawEyeRy = eyeRy + idiv((eyeRheightDefault - eyeRheightCurrent), 2);
let drawEyeLwidth = eyeLwidthCurrent;
let drawEyeLheight = eyeLheightCurrent;
let drawEyeRwidth = eyeRwidthCurrent;
let drawEyeRheight = eyeRheightCurrent;


        if (!maskBuiltinFx && surprised && eyeSurprisedEnlargement > 0)
        {
            drawEyeLwidth += eyeSurprisedEnlargement;
            drawEyeRwidth += eyeSurprisedEnlargement;
            drawEyeLheight += eyeSurprisedEnlargement;
            drawEyeRheight += eyeSurprisedEnlargement;
            drawEyeLx -= idiv(eyeSurprisedEnlargement, 2);
            drawEyeRx -= idiv(eyeSurprisedEnlargement, 2);
            drawEyeLy -= idiv(eyeSurprisedEnlargement, 2);
            drawEyeRy -= idiv(eyeSurprisedEnlargement, 2);
        }

        if (!maskBuiltinFx && shocked)
        {
let shockEnlarge = 6;
            drawEyeLwidth += shockEnlarge;
            drawEyeRwidth += shockEnlarge;
            drawEyeLheight += shockEnlarge;
            drawEyeRheight += shockEnlarge;
            drawEyeLx -= idiv(shockEnlarge, 2);
            drawEyeRx -= idiv(shockEnlarge, 2);
            drawEyeLy -= idiv(shockEnlarge, 2);
            drawEyeRy -= idiv(shockEnlarge, 2);
            eyeLborderRadiusCurrent = idiv(drawEyeLheight, 2);
            eyeRborderRadiusCurrent = idiv(drawEyeRheight, 2);
        }


        if (!maskBuiltinFx && sleepy && eyeSleepyReduction > 0)
        {
            drawEyeLheight -= eyeSleepyReduction;
            drawEyeRheight -= eyeSleepyReduction;
            drawEyeLy += idiv(eyeSleepyReduction, 2);
            drawEyeRy += idiv(eyeSleepyReduction, 2);
        }

        if (!maskBuiltinFx && thinking)
        {
let rEyeReduction = idiv(drawEyeRheight, 3);
            drawEyeRheight -= rEyeReduction;
            drawEyeRy += idiv(rEyeReduction, 2);
        }

        if (!maskBuiltinFx && silly)
        {
let lEnlarge = idiv(drawEyeLwidth, 4);
            drawEyeLwidth += lEnlarge;
            drawEyeLx -= idiv(lEnlarge, 2);
            drawEyeLheight += lEnlarge;
            drawEyeLy -= idiv(lEnlarge, 2);
let rShrink = idiv(drawEyeRwidth, 5);
            drawEyeRwidth -= rShrink;
            drawEyeRx += idiv(rShrink, 2);
            drawEyeRheight -= rShrink;
            drawEyeRy += idiv(rShrink, 2);
        }

        if (!maskBuiltinFx && embarrassed)
        {
let lReduction = idiv(drawEyeLheight, 3);
            drawEyeLheight -= lReduction;
            drawEyeLy += idiv(lReduction, 2);
let rReduction = idiv(drawEyeRheight, 3);
            drawEyeRheight -= rReduction;
            drawEyeRy += idiv(rReduction, 2);
        }

        if (!maskBuiltinFx && loving)
        {
            drawEyeLheight = idiv(drawEyeLheight * 2, 3);
            drawEyeRheight = idiv(drawEyeRheight * 2, 3);
            drawEyeLy += idiv(drawEyeLheight, 2);
            drawEyeRy += idiv(drawEyeRheight, 2);
        }

        if (!maskBuiltinFx && winking)
        {
let lReduction = idiv(drawEyeLheight, 3);
            drawEyeLheight -= lReduction;
            drawEyeLy += idiv(lReduction, 2);
        }




        if (sizePulse)
        {
let period = sizePulsePeriodMs;
            if (period < 200) period = 200;
let phase = Math.trunc(millis() % period);
let tp = 1.0 * phase / period;
let tri = (tp < 0.5) ? (tp * 2.0) : (2.0 - tp * 2.0);
let smooth = tri * tri * (3.0 - 2.0 * tri);
let ampPx = idiv(drawEyeLheight * sizePulseAmpPct, 100);
let delta = Math.trunc(smooth * ampPx - ampPx / 2.0 + 0.5);
let dh = (sizePulseMode == 2) ? 0 : delta;
let dw = (sizePulseMode == 1) ? 0 : delta;
            drawEyeLheight += dh;
            drawEyeRheight += dh;
            drawEyeLy -= idiv(dh, 2);
            drawEyeRy -= idiv(dh, 2);
            drawEyeLwidth += dw;
            drawEyeRwidth += dw;
            drawEyeLx -= idiv(dw, 2);
            drawEyeRx -= idiv(dw, 2);
        }






        if (cyclops)
        {
            drawEyeRwidth = 0;
            drawEyeRheight = 0;
            drawEyeRx = screenWidth + 64;
            drawEyeRy = screenHeight + 64;

            drawEyeLx += cyclopsOffsetX;
            drawEyeLy += cyclopsOffsetY;
        }


        drawEyeLx += eyeOffsetX;
        drawEyeLy += eyeOffsetY;
        if (!cyclops)
        {
            drawEyeRx += eyeSplit ? eyeOffsetXR : eyeOffsetX;
            drawEyeRy += eyeSplit ? eyeOffsetYR : eyeOffsetY;
        }



        display.clearDisplay();





function fillEyeBody(ex, ey, ew, eh, rNormal, right) {


let useR = eyeSplit && right;
let hEyes = useR ? heartEyesR : heartEyes;
let hLobe = useR ? heartLobePctR : heartLobePct;
let hGap = useR ? heartGapPctR : heartGapPct;
let hLobeY = useR ? heartLobeYPctR : heartLobeYPct;
let hTip = useR ? heartTipPctR : heartTipPct;
let rTopPct = useR ? eyeRadiusTopPctR : eyeRadiusTopPct;
let rBotPct = useR ? eyeRadiusBottomPctR : eyeRadiusBottomPct;

let sTopPct = useR ? eyeSlopeTopPctR : eyeSlopeTopPct;
let sBotPct = useR ? eyeSlopeBottomPctR : eyeSlopeBottomPct;



let baseShape = useR ? eyeBaseShapeR : eyeBaseShape;
            if (baseShape >= 1)
            {
let bcx = ex + idiv(ew, 2);
let bcy = ey + idiv(eh, 2);
                if (baseShape == 1)
                {
                    display.fillEllipse(bcx, bcy, idiv(ew, 2), idiv(eh, 2), MAINCOLOR);
                }
                else if (baseShape == 2)
                {
let br = (ew < eh) ? (idiv(ew, 2)) : (idiv(eh, 2));
                    display.fillEllipse(bcx, bcy, br, br, MAINCOLOR);
                }
                else if (baseShape == 3)
                {

                    display.fillTriangle(ex, ey + eh, ex + ew, ey + eh, bcx, ey, MAINCOLOR);
                }
                else if (baseShape == 4)
                {
                    display.fillTriangle(ex, ey, ex + ew, ey, bcx, ey + eh, MAINCOLOR);
                }
                else
                {
                    display.fillTriangle(bcx, ey, ex, bcy, bcx, ey + eh, MAINCOLOR);
                    display.fillTriangle(bcx, ey, ex + ew, bcy, bcx, ey + eh, MAINCOLOR);
                }
                return;
            }






            if (hEyes)
            {
let cx = ex + idiv(ew, 2);
let cy = ey + idiv(eh, 2);
let r = idiv(ew * hLobe, 100);
let g = idiv(ew * hGap, 100);
let lobeY = cy - idiv(eh * hLobeY, 100);
let tipY = cy + idiv(eh * hTip, 100);
                if (eh < 6 || r < 2)
                {
                    display.fillRoundRect(ex, ey, ew, eh, rNormal, MAINCOLOR);
                    return;
                }


                if (g < 0) g = 0;
                if (g >= r) g = r - 1;
                display.fillEllipse(cx - g, lobeY, r, r, MAINCOLOR);
                display.fillEllipse(cx + g, lobeY, r, r, MAINCOLOR);

let halfBase = g + r + 1;
                display.fillTriangle(cx - halfBase, lobeY, cx + halfBase, lobeY, cx, tipY, MAINCOLOR);
                return;
            }
            if (!eyeShapeCustom || (rTopPct == 0 && rBotPct == 0 && sTopPct == 0 && sBotPct == 0))
            {
                display.fillRoundRect(ex, ey, ew, eh, rNormal, MAINCOLOR);
                return;
            }
let rtx = (rTopPct > 0) ? (idiv(ew * rTopPct, 100)) : rNormal;
let rty = (rTopPct > 0) ? (idiv(eh * rTopPct, 100)) : rNormal;
let rbx = (rBotPct > 0) ? (idiv(ew * rBotPct, 100)) : rNormal;
let rby = (rBotPct > 0) ? (idiv(eh * rBotPct, 100)) : rNormal;
            display.fillEyeBody(ex, ey, ew, eh, rtx, rty, rbx, rby,
                                 idiv(ew * sTopPct, 100), idiv(ew * sBotPct, 100), MAINCOLOR);
}


        pupilSyncW = 0;
        pupilSyncH = 0;
        fillEyeBody(drawEyeLx, drawEyeLy, drawEyeLwidth, drawEyeLheight, eyeLborderRadiusCurrent, false);
        if (!cyclops)
        {
            fillEyeBody(drawEyeRx, drawEyeRy, drawEyeRwidth, drawEyeRheight, eyeRborderRadiusCurrent, true);
        }








function calcPupilSize(shortSide, sizePct, isRight) {
let sz = (sizePct > 0) ? (idiv(shortSide * sizePct, 100)) : 12;
            if (surprised && eyeSurprisedEnlargement > 0)
            {
                sz += eyeSurprisedEnlargement;
            }
            else
            {
                sz -= eyePupilSizeMod;
                if (sz < 6)
                    sz = 6;
            }
            if (sz > shortSide - 2)
                sz = (shortSide > 3) ? (shortSide - 2) : 1;

let cap = idiv(shortSide, 2);
            if (sz > cap)
                sz = cap;

let useR = isRight && eyeSplit && pupilSplit;
let hrt = useR ? heartEyesR : heartEyes;
let pct = useR ? pupilSizePctR : pupilSizePct;
            if (hrt && pct == 0)
                sz = 0;
            return sz;
}
let eyeShortSide = (drawEyeLwidth < drawEyeLheight) ? drawEyeLwidth : drawEyeLheight;
let eyeShortSideR = (drawEyeRwidth < drawEyeRheight) ? drawEyeRwidth : drawEyeRheight;
let basePupilSize = calcPupilSize(eyeShortSide, pupilSizePct, false);
let basePupilSizeR = (eyeSplit && pupilSplit) ? calcPupilSize(eyeShortSideR, pupilSizePctR, true) : basePupilSize;
        if (!pupilSplit && eyeShortSideR > 3 && basePupilSizeR > eyeShortSideR - 2)
            basePupilSizeR = eyeShortSideR - 2;


let pupilAddX = idiv(drawEyeLwidth * pupilOffXPct, 100);
let pupilAddY = idiv(drawEyeLheight * pupilOffYPct, 100);

let pupilAddRX = (eyeSplit && pupilSplit) ? (idiv(drawEyeRwidth * pupilOffXPctR, 100)) : pupilAddX;
let pupilAddRY = (eyeSplit && pupilSplit) ? (idiv(drawEyeRheight * pupilOffYPctR, 100)) : pupilAddY;
let pupilMoveX = 0;
let pupilMoveY = 0;
let pupilPathS = 0;
let pupilPathSR = 0;
let pathLAx = 0, pathLAy = 0, pathLBx = 0, pathLBy = 0;
let pathRAx = 0, pathRAy = 0, pathRBx = 0, pathRBy = 0;
        if (pupilMoveEnabled)
        {
            calcPupilPath(pupilPathX1Pct, pupilPathY1Pct, pupilPathX2Pct, pupilPathY2Pct,
                          pupilPathTravelMs, pupilPathHoldAMs, pupilPathHoldBMs, drawEyeLwidth, drawEyeLheight);
            pupilMoveX = pathCalcX;
            pupilMoveY = pathCalcY;
            pupilPathS = pathCalcS;
            pathLAx = Math.trunc(idiv(pupilPathX1Pct * drawEyeLwidth, 100));
            pathLAy = Math.trunc(idiv(pupilPathY1Pct * drawEyeLheight, 100));
            pathLBx = Math.trunc(idiv(pupilPathX2Pct * drawEyeLwidth, 100));
            pathLBy = Math.trunc(idiv(pupilPathY2Pct * drawEyeLheight, 100));
            pupilAddX = pupilMoveX;
            pupilAddY = pupilMoveY;
            if (pupilPathRSplit && eyeSplit && pupilSplit)
            {

                calcPupilPath(pupilPathRX1Pct, pupilPathRY1Pct, pupilPathRX2Pct, pupilPathRY2Pct,
                              pupilPathRTravelMs, pupilPathRHoldAMs, pupilPathRHoldBMs, drawEyeRwidth, drawEyeRheight);
                pupilAddRX = pathCalcX;
                pupilAddRY = pathCalcY;
                pupilPathSR = pathCalcS;
                pathRAx = Math.trunc(idiv(pupilPathRX1Pct * drawEyeRwidth, 100));
                pathRAy = Math.trunc(idiv(pupilPathRY1Pct * drawEyeRheight, 100));
                pathRBx = Math.trunc(idiv(pupilPathRX2Pct * drawEyeRwidth, 100));
                pathRBy = Math.trunc(idiv(pupilPathRY2Pct * drawEyeRheight, 100));
            }
            else
            {

                pathRAx = Math.trunc(idiv(pupilPathX1Pct * drawEyeRwidth, 100));
                pathRAy = Math.trunc(idiv(pupilPathY1Pct * drawEyeRheight, 100));
                pathRBx = Math.trunc(idiv(pupilPathX2Pct * drawEyeRwidth, 100));
                pathRBy = Math.trunc(idiv(pupilPathY2Pct * drawEyeRheight, 100));
                pupilPathSR = pupilPathS;
                if (eyeSplit && pupilSplit)
                {
let spanRX = pathRBx - pathRAx;
let spanRY = pathRBy - pathRAy;
                    pupilAddRX = pathRAx + Math.trunc(spanRX * pupilPathS);
                    pupilAddRY = pathRAy + Math.trunc(spanRY * pupilPathS);
                }
                else
                {
                    pupilAddRX = pupilMoveX;
                    pupilAddRY = pupilMoveY;
                }
            }
        }


let pupilLX = drawEyeLx + idiv(drawEyeLwidth, 2) - idiv(basePupilSize, 2) + eyePupilOffX_L + pupilAddX;
let pupilLY = drawEyeLy + idiv(drawEyeLheight, 2) - idiv(basePupilSize, 2) + eyePupilOffY_L + pupilAddY;
        let pupilRX = drawEyeRx + idiv(drawEyeRwidth, 2) - idiv(basePupilSizeR, 2)
                    + ((pupilSplit && eyeSplit) ? eyePupilOffX_R : eyePupilOffX_L) + pupilAddRX;
        let pupilRY = drawEyeRy + idiv(drawEyeRheight, 2) - idiv(basePupilSizeR, 2)
                    + ((pupilSplit && eyeSplit) ? eyePupilOffY_R : eyePupilOffY_L) + pupilAddRY;


function clampPupilPos(v, eye_start, eye_size, pupil_size) {
let lo = eye_start + 1;
let hi = eye_start + eye_size - pupil_size - 1;
            if (hi < lo)
                return eye_start + idiv((eye_size - pupil_size), 2);
            if (v < lo)
                return lo;
            if (v > hi)
                return hi;
            return v;
}
function pupilFitsEye(px, py, pw, ph, ex, ey, ew, eh, right) {
let useR = right && eyeSplit;
let baseShape = useR ? eyeBaseShapeR : eyeBaseShape;
let heart = useR ? heartEyesR : heartEyes;
function insideEllipse(x, y, cx, cy, rx, ry) {
                if (rx <= 0 || ry <= 0) return false;
let dx = (x - cx) / rx;
let dy = (y - cy) / ry;
                return dx * dx + dy * dy <= 1.0;
}
function insideTriangle(px0, py0, ax, ay, bx, by, cx, cy) {
let d1 = (px0 - bx) * (ay - by) - (ax - bx) * (py0 - by);
let d2 = (px0 - cx) * (by - cy) - (bx - cx) * (py0 - cy);
let d3 = (px0 - ax) * (cy - ay) - (cx - ax) * (py0 - ay);
let neg = d1 < 0 || d2 < 0 || d3 < 0;
let pos = d1 > 0 || d2 > 0 || d3 > 0;
                return !(neg && pos);
}
let roundRadius = useR ? eyeRborderRadiusCurrent : eyeLborderRadiusCurrent;
let rTopPct = useR ? eyeRadiusTopPctR : eyeRadiusTopPct;
let rBotPct = useR ? eyeRadiusBottomPctR : eyeRadiusBottomPct;
let sTopPct = useR ? eyeSlopeTopPctR : eyeSlopeTopPct;
let sBotPct = useR ? eyeSlopeBottomPctR : eyeSlopeBottomPct;
let heartLobe = useR ? heartLobePctR : heartLobePct;
let heartGap = useR ? heartGapPctR : heartGapPct;
let heartLobeY = useR ? heartLobeYPctR : heartLobeYPct;
let heartTip = useR ? heartTipPctR : heartTipPct;
let cx = ex + idiv(ew, 2);
let cy = ey + idiv(eh, 2);
            if (baseShape == 1 || baseShape == 2)
            {
let rx = (baseShape == 2) ? ((ew < eh) ? idiv(ew, 2) : idiv(eh, 2)) : idiv(ew, 2);
let ry = (baseShape == 2) ? rx : idiv(eh, 2);
                for (let yy = py; yy < py + ph; yy++)
                    for (let xx = px; xx < px + pw; xx++)
                        if (!insideEllipse(xx, yy, cx, cy, rx, ry)) return false;
                return true;
            }
            if (baseShape == 3 || baseShape == 4 || baseShape == 5)
            {
                for (let yy = py; yy < py + ph; yy++)
                    for (let xx = px; xx < px + pw; xx++)
                    {
let inside = false;
                        if (baseShape == 3)
                            inside = insideTriangle(xx, yy, ex, ey + eh, ex + ew, ey + eh, cx, ey);
                        else if (baseShape == 4)
                            inside = insideTriangle(xx, yy, ex, ey, ex + ew, ey, cx, ey + eh);
                        else
                            inside = insideTriangle(xx, yy, cx, ey, ex, cy, cx, ey + eh) ||
                                     insideTriangle(xx, yy, cx, ey, ex + ew, cy, cx, ey + eh);
                        if (!inside) return false;
                    }
                return true;
            }
            if (heart)
            {
let r = idiv(ew * heartLobe, 100);
let g = idiv(ew * heartGap, 100);
let lobeY = cy - idiv(eh * heartLobeY, 100);
let tipY = cy + idiv(eh * heartTip, 100);
                if (eh < 6 || r < 2) heart = false;
                else if (g >= r) g = r - 1;
                for (let yy = py; yy < py + ph; yy++)
                    for (let xx = px; xx < px + pw; xx++)
                    {
                        let inside = !heart ||
                            insideEllipse(xx, yy, cx - g, lobeY, r, r) ||
                            insideEllipse(xx, yy, cx + g, lobeY, r, r) ||
                            insideTriangle(xx, yy, cx - (g + r + 1), lobeY,
                                           cx + (g + r + 1), lobeY, cx, tipY);
                        if (!inside) return false;
                    }
                return true;
            }
let custom = eyeShapeCustom && (rTopPct || rBotPct || sTopPct || sBotPct);
let rtx = custom ? ((rTopPct > 0) ? idiv(ew * rTopPct, 100) : roundRadius) : roundRadius;
let rty = custom ? ((rTopPct > 0) ? idiv(eh * rTopPct, 100) : roundRadius) : roundRadius;
let rbx = custom ? ((rBotPct > 0) ? idiv(ew * rBotPct, 100) : roundRadius) : roundRadius;
let rby = custom ? ((rBotPct > 0) ? idiv(eh * rBotPct, 100) : roundRadius) : roundRadius;
            if (rtx > idiv(ew, 2)) rtx = idiv(ew, 2);
            if (rbx > idiv(ew, 2)) rbx = idiv(ew, 2);
            if (rty > idiv(eh, 2)) rty = idiv(eh, 2);
            if (rby > idiv(eh, 2)) rby = idiv(eh, 2);
            if (custom && rty + rby > eh)
            {
                rty = idiv(rty * eh, (rty + rby));
                rby = idiv(rby * eh, (rty + rby > 0 ? (rty + rby) : 1));
            }
let span = (ew > 1) ? ew - 1 : 1;
let topSlope = idiv(ew * ((sTopPct >= 0) ? sTopPct : -sTopPct), 100);
let bottomSlope = idiv(ew * ((sBotPct >= 0) ? sBotPct : -sBotPct), 100);
            for (let yy = py; yy < py + ph; yy++)
                for (let xx = px; xx < px + pw; xx++)
                {
let u = xx - ex;
let v = yy - ey;
let vt = 0, vb = eh - 1;
                    if (custom)
                    {
                        if (sTopPct > 0) vt = idiv(topSlope * u, span);
                        else if (sTopPct < 0) vt = idiv(topSlope * (span - u), span);
                        if (sBotPct > 0) vb = eh - 1 - idiv(bottomSlope * u, span);
                        else if (sBotPct < 0) vb = eh - 1 + idiv(bottomSlope * (span - u), span);
                    }
                    if (u < 0 || u >= ew || v < vt || v > vb) return false;
                    if (custom)
                    {
let q = 0;
                        if (rty > 0 && rtx > 0 && (v - vt) < rty)
                        {
let du = (u < rtx) ? (rtx - u) : ((u >= ew - rtx) ? (u - (ew - 1 - rtx)) : -1);
                            if (du >= 0)
                            {
let dv = rty - (v - vt);
                                q = idiv(du * du, (rtx * rtx)) + idiv(dv * dv, (rty * rty));
                                if (q > 1.0) return false;
                            }
                        }
                        if (rby > 0 && rbx > 0 && (vb - v) < rby)
                        {
let du = (u < rbx) ? (rbx - u) : ((u >= ew - rbx) ? (u - (ew - 1 - rbx)) : -1);
                            if (du >= 0)
                            {
let dv = rby - (vb - v);
                                q = idiv(du * du, (rbx * rbx)) + idiv(dv * dv, (rby * rby));
                                if (q > 1.0) return false;
                            }
                        }
                    }
                    else if (roundRadius > 0)
                    {
let r = roundRadius;
                        if (r > idiv(ew, 2)) r = idiv(ew, 2);
                        if (r > idiv(eh, 2)) r = idiv(eh, 2);
let dx = (u < r) ? (r - u) : ((u >= ew - r) ? (u - (ew - 1 - r)) : 0);
let dy = (v < r) ? (r - v) : ((v >= eh - r) ? (v - (eh - 1 - r)) : 0);
                        if (dx > 0 && dy > 0 && dx * dx + dy * dy > r * r) return false;
                    }
                }
            return true;
}
        if (!cyclops)
        {
            pupilRX = clampPupilPos(pupilRX, drawEyeRx, drawEyeRwidth, basePupilSizeR);
            pupilRY = clampPupilPos(pupilRY, drawEyeRy, drawEyeRheight, basePupilSizeR);
        }
        pupilLX = clampPupilPos(pupilLX, drawEyeLx, drawEyeLwidth, basePupilSize);
        pupilLY = clampPupilPos(pupilLY, drawEyeLy, drawEyeLheight, basePupilSize);


function fillPupilShape(px, py, sz, rad, ex, ey, ew, eh, right) {

let useR = eyeSplit && pupilSplit && right;
let pShape = useR ? pupilShapeR : pupilShape;
let pWPct = useR ? pupilWPctR : pupilWPct;
let pHPct = useR ? pupilHPctR : pupilHPct;
let pRadPct = useR ? pupilRadiusPctR : pupilRadiusPct;

let pw = sz;
let ph = sz;
let sizeRefW = (right && !pupilSplit) ? drawEyeLwidth : ew;
let sizeRefH = (right && !pupilSplit) ? drawEyeLheight : eh;

            if (pWPct > 0) pw = idiv(sizeRefW * pWPct, 100);
            if (pHPct > 0) ph = idiv(sizeRefH * pHPct, 100);

            if (pupilPulse)
            {
let pperiod = pupilPulsePeriodMs;
                if (pperiod < 200) pperiod = 200;
let pphase = Math.trunc(millis() % pperiod);
let ptp = 1.0 * pphase / pperiod;
let ptri = (ptp < 0.5) ? (ptp * 2.0) : (2.0 - ptp * 2.0);
let psmooth = ptri * ptri * (3.0 - 2.0 * ptri);
let pampW = idiv(pw * pupilPulseAmpPct, 100);
let pampH = idiv(ph * pupilPulseAmpPct, 100);
let pdw = (pupilPulseMode == 1) ? 0 : Math.trunc(psmooth * pampW - pampW / 2.0 + 0.5);
let pdh = (pupilPulseMode == 2) ? 0 : Math.trunc(psmooth * pampH - pampH / 2.0 + 0.5);
                pw += pdw;
                ph += pdh;
            }
            if (right && !pupilSplit)
            {
let maxW = (ew > 2) ? (ew - 2) : 1;
let maxH = (eh > 2) ? (eh - 2) : 1;
                if (pw > maxW) pw = maxW;
                if (ph > maxH) ph = maxH;
            }
            if (pw < 1) pw = 1;
            if (ph < 1) ph = 1;



            if (ew < 9 || eh < 14) return;
            if (pw < 2 || ph < 2) return;

let px2 = px + idiv(sz, 2) - idiv(pw, 2);
let py2 = py + idiv(sz, 2) - idiv(ph, 2);
            px2 = clampPupilPos(px2, ex, ew, pw);
            py2 = clampPupilPos(py2, ey, eh, ph);
            if (pupilMoveEnabled)
            {



let useRPath = eyeSplit && pupilSplit && right;
let lmOffX = useRPath ? eyePupilOffX_R : eyePupilOffX_L;
let lmOffY = useRPath ? eyePupilOffY_R : eyePupilOffY_L;
let lmAx = useRPath ? pathRAx : pathLAx;
let lmAy = useRPath ? pathRAy : pathLAy;
let lmBx = useRPath ? pathRBx : pathLBx;
let lmBy = useRPath ? pathRBy : pathLBy;



let syncSize = eyeSplit && !pupilSplit;
let reuseSize = syncSize && right && pupilSyncW > 0;
                if (reuseSize)
                {
                    pw = pupilSyncW;
                    ph = pupilSyncH;
                }
let centerX = ex + idiv(ew, 2) - idiv(pw, 2);
let centerY = ey + idiv(eh, 2) - idiv(ph, 2);
                if (!reuseSize)
                {
                    while (pw > 3 && ph > 3 && !pupilFitsEye(centerX, centerY, pw, ph, ex, ey, ew, eh, right))
                    {
                        pw--;
                        ph--;
                        centerX = ex + idiv(ew, 2) - idiv(pw, 2);
                        centerY = ey + idiv(eh, 2) - idiv(ph, 2);
                    }
                    if (pw <= 3 || ph <= 3) return;
                    if (!pupilFitsEye(centerX, centerY, pw, ph, ex, ey, ew, eh, right)) return;
let minW = idiv(pw * 75, 100);
                    if (minW < 3) minW = 3;
let fitTry = 0;
                    while (pw > minW && ph > minW && fitTry < 80)
                    {
                        centerX = ex + idiv(ew, 2) - idiv(pw, 2);
                        centerY = ey + idiv(eh, 2) - idiv(ph, 2);
let testAx = centerX + lmOffX + lmAx;
let testAy = centerY + lmOffY + lmAy;
let testBx = centerX + lmOffX + lmBx;
let testBy = centerY + lmOffY + lmBy;
                        if (pupilFitsEye(testAx, testAy, pw, ph, ex, ey, ew, eh, right) &&
                            pupilFitsEye(testBx, testBy, pw, ph, ex, ey, ew, eh, right))
                            break;
                        pw--;
                        ph--;
                        fitTry++;
                    }
                }
                else
                {

let reuseTry = 0;
                    while (pw > 3 && ph > 3 && reuseTry < 48 &&
                           !pupilFitsEye(centerX, centerY, pw, ph, ex, ey, ew, eh, right))
                    {
                        pw--;
                        ph--;
                        centerX = ex + idiv(ew, 2) - idiv(pw, 2);
                        centerY = ey + idiv(eh, 2) - idiv(ph, 2);
                        reuseTry++;
                    }
                    if (pw <= 3 || ph <= 3) return;
                }
                centerX = ex + idiv(ew, 2) - idiv(pw, 2);
                centerY = ey + idiv(eh, 2) - idiv(ph, 2);
                if (!pupilFitsEye(centerX, centerY, pw, ph, ex, ey, ew, eh, right)) return;
                if (syncSize && !right)
                {
                    pupilSyncW = pw;
                    pupilSyncH = ph;
                }
let endAx = centerX + lmOffX + lmAx;
let endAy = centerY + lmOffY + lmAy;
let endBx = centerX + lmOffX + lmBx;
let endBy = centerY + lmOffY + lmBy;
                if (!pupilFitsEye(endAx, endAy, pw, ph, ex, ey, ew, eh, right))
                {
let lo = 0, hi = 1;
                    for (let i = 0; i < 10; i++)
                    {
let t = (lo + hi) / 2.0;
let testX = centerX + Math.trunc((endAx - centerX) * t);
let testY = centerY + Math.trunc((endAy - centerY) * t);
                        if (pupilFitsEye(testX, testY, pw, ph, ex, ey, ew, eh, right)) lo = t;
                        else hi = t;
                    }
                    endAx = centerX + Math.trunc((endAx - centerX) * lo);
                    endAy = centerY + Math.trunc((endAy - centerY) * lo);
                }
                if (!pupilFitsEye(endBx, endBy, pw, ph, ex, ey, ew, eh, right))
                {
let lo = 0, hi = 1;
                    for (let i = 0; i < 10; i++)
                    {
let t = (lo + hi) / 2.0;
let testX = centerX + Math.trunc((endBx - centerX) * t);
let testY = centerY + Math.trunc((endBy - centerY) * t);
                        if (pupilFitsEye(testX, testY, pw, ph, ex, ey, ew, eh, right)) lo = t;
                        else hi = t;
                    }
                    endBx = centerX + Math.trunc((endBx - centerX) * lo);
                    endBy = centerY + Math.trunc((endBy - centerY) * lo);
                }
let spanX = endBx - endAx;
let spanY = endBy - endAy;
let adjX = (spanX >= 0) ? 0.5 : -0.5;
let adjY = (spanY >= 0) ? 0.5 : -0.5;
let pathSThis = useRPath ? pupilPathSR : pupilPathS;
                px2 = endAx + Math.trunc(spanX * pathSThis + adjX);
                py2 = endAy + Math.trunc(spanY * pathSThis + adjY);
                if (!pupilFitsEye(px2, py2, pw, ph, ex, ey, ew, eh, right))
                {
                    px2 = centerX;
                    py2 = centerY;
                }
            }



let rr = 0;
            if (pRadPct > 0)
                rr = idiv(pw * pRadPct, 100);
            else if (pShape == 0)
                rr = rad;

let shape = pShape;

            switch (shape)
            {
            case 1:
                fillPupilEllipseRows(px2, py2, pw, ph);
                break;
            case 3:
            {
let r3 = (pRadPct > 0) ? (idiv(pw * pRadPct, 100)) : 0;
                fillRoundTriangle(px2 + idiv(pw, 2), py2, px2 + pw - 1, py2 + ph - 1, px2, py2 + ph - 1, r3, BGCOLOR);
                break;
            }
            case 4:
            {
let r4 = (pRadPct > 0) ? (idiv(pw * pRadPct, 100)) : 0;
                fillRoundTriangle(px2 + idiv(pw, 2), py2 + ph - 1, px2, py2, px2 + pw - 1, py2, r4, BGCOLOR);
                break;
            }
            case 5:
                fillPupilHalfEllipseRows(px2, py2, pw, ph, true);
                break;
            case 6:
                fillPupilHalfEllipseRows(px2, py2, pw, ph, false);
                break;
            case 7:
            {
let r = idiv(pw, 4);
                if (r < 2 || ph < 6)
                {
                    display.fillRoundRect(px2, py2, pw, ph, rr, BGCOLOR);
                    break;
                }
let cxh = px2 + idiv(pw, 2);
let lobeY = py2 + idiv(ph, 4);
                display.fillEllipse(cxh - r, lobeY, r, r, BGCOLOR);
                display.fillEllipse(cxh + r, lobeY, r, r, BGCOLOR);
                display.fillTriangle(cxh - (2 * r + 1), lobeY, cxh + (2 * r + 1), lobeY,
                                      cxh, py2 + ph - 1, BGCOLOR);
                break;
            }
            default:
                display.fillRoundRect(px2, py2, pw, ph, rr, BGCOLOR);
                break;
            }
}


function drawPupilL(sz, r) {
            fillPupilShape(pupilLX, pupilLY, sz, r, drawEyeLx, drawEyeLy, drawEyeLwidth, drawEyeLheight, false);
}
function drawPupilR(sz, r) {
            if (!cyclops)
                fillPupilShape(pupilRX, pupilRY, sz, r, drawEyeRx, drawEyeRy, drawEyeRwidth, drawEyeRheight, true);
}


        if (shocked)
        {
let tinyPupil = 6;
            drawPupilL(tinyPupil, idiv(tinyPupil, 2));
            drawPupilR(tinyPupil, idiv(tinyPupil, 2));
        }

        else if (surprised && eyeSurprisedEnlargement > 0)
        {
            drawPupilL(basePupilSize, idiv(basePupilSize, 2));
            drawPupilR(basePupilSizeR, idiv(basePupilSizeR, 2));
        }
        else
        {

            if (basePupilSize > 0)
            {
let radius = idiv(basePupilSize, 2);
                if (radius < 1)
                    radius = 1;
                drawPupilL(basePupilSize, radius);
            }
            if (basePupilSizeR > 0)
            {
let radiusR = idiv(basePupilSizeR, 2);
                if (radiusR < 1)
                    radiusR = 1;
                drawPupilR(basePupilSizeR, radiusR);
            }
        }


        if (eyelidsTiredHeight > 0 && lidTopMode == 255 && (!lidSplit || lidTopModeR == 255))
        {
            if (!cyclops)
            {

                display.fillRoundRect(
                    drawEyeLx - 1,
                    drawEyeLy - 1,
                    drawEyeLwidth + 2,
                    eyelidsTiredHeight + 2,
                    eyeLborderRadiusCurrent,
                    BGCOLOR);

                display.fillRoundRect(
                    drawEyeRx - 1,
                    drawEyeRy - 1,
                    drawEyeRwidth + 2,
                    eyelidsTiredHeight + 2,
                    eyeRborderRadiusCurrent,
                    BGCOLOR);
            }
            else
            {

                display.fillRoundRect(
                    drawEyeLx - 1,
                    drawEyeLy - 1,
                    drawEyeLwidth + 2,
                    eyelidsTiredHeight + 2,
                    eyeLborderRadiusCurrent,
                    BGCOLOR);
            }
        }

        if (eyelidsAngryHeight > 0 && lidTopMode == 255 && (!lidSplit || lidTopModeR == 255))
        {
            if (!cyclops)
            {

                display.fillTriangle(drawEyeLx, drawEyeLy - 1, drawEyeLx + drawEyeLwidth, drawEyeLy - 1, drawEyeLx + drawEyeLwidth, drawEyeLy + eyelidsAngryHeight - 1, BGCOLOR);
                display.fillTriangle(drawEyeRx - 1, drawEyeRy - 1, drawEyeRx + drawEyeRwidth - 1, drawEyeRy - 1, drawEyeRx - 1, drawEyeRy + eyelidsAngryHeight - 1, BGCOLOR);
            }
            else
            {


                display.fillTriangle(
                    drawEyeLx - 1,
                    drawEyeLy - 2,
                    drawEyeLx + idiv(drawEyeLwidth, 2) - 1,
                    drawEyeLy - 2,
                    drawEyeLx + idiv(drawEyeLwidth, 2) - 1,
                    drawEyeLy + eyelidsAngryHeight - 2,
                    BGCOLOR);

                display.fillTriangle(
                    drawEyeLx + drawEyeLwidth - 1,
                    drawEyeLy - 2,
                    drawEyeLx + idiv(drawEyeLwidth, 2) - 1,
                    drawEyeLy - 2,
                    drawEyeLx + idiv(drawEyeLwidth, 2) - 1,
                    drawEyeLy + eyelidsAngryHeight - 2,
                    BGCOLOR);
            }
        }

        if (eyelidsHappyBottomOffset > 0 && lidBottomMode == 255 && (!lidSplit || lidBottomModeR == 255))
        {
            if (!cyclops)
            {
                display.fillRoundRect(drawEyeLx - 1, (drawEyeLy + drawEyeLheight) - eyelidsHappyBottomOffset + 1,
                                       drawEyeLwidth + 2, drawEyeLheight, eyeLborderRadiusCurrent, BGCOLOR);
                display.fillRoundRect(drawEyeRx - 1, (drawEyeRy + drawEyeRheight) - eyelidsHappyBottomOffset + 1,
                                       drawEyeRwidth + 2, drawEyeRheight, eyeRborderRadiusCurrent, BGCOLOR);
            }
            else
            {
                display.fillRoundRect(drawEyeLx - 1, (drawEyeLy + drawEyeLheight) - eyelidsHappyBottomOffset + 1,
                                       drawEyeLwidth + 2, drawEyeLheight, eyeLborderRadiusCurrent, BGCOLOR);
            }
        }




        if (eyeLidExtraHeight > 0 && lidTopMode == 255 && (!lidSplit || lidTopModeR == 255))
        {
            if (!cyclops)
            {
                if (eyeLidExtraEyes == 3 || eyeLidExtraEyes == 1)
                {
                    if (eyeLidExtraShape == SHAPE_TRIANGLE)
                    {

                        if (thinking)
                            display.fillTriangle(drawEyeLx - 2, drawEyeLy - 1,
                                                   drawEyeLx + drawEyeLwidth - 1, drawEyeLy - 1,
                                                   drawEyeLx + drawEyeLwidth, drawEyeLy + eyeLidExtraHeight - 1, BGCOLOR);
                        else
                            display.fillTriangle(drawEyeLx - 2, drawEyeLy - 1,
                                                   drawEyeLx + drawEyeLwidth - 1, drawEyeLy - 1,
                                                   drawEyeLx - 2, drawEyeLy + eyeLidExtraHeight - 1, BGCOLOR);
                    }
                    else
                        display.fillRoundRect(drawEyeLx - 2, drawEyeLy - 1, drawEyeLwidth + 4, eyeLidExtraHeight + 2, eyeLborderRadiusCurrent, BGCOLOR);
                }
                if (eyeLidExtraEyes == 3 || eyeLidExtraEyes == 2)
                {
                    if (eyeLidExtraShape == SHAPE_TRIANGLE)
                    {

                        if (kissy || thinking)
                            display.fillTriangle(drawEyeRx - 1, drawEyeRy - 1,
                                                  drawEyeRx + drawEyeRwidth + 1, drawEyeRy - 1,
                                                  drawEyeRx , drawEyeRy + eyeLidExtraHeight - 1, BGCOLOR);
                        else
                            display.fillTriangle(drawEyeRx - 1, drawEyeRy - 1,
                                                  drawEyeRx + drawEyeRwidth + 1, drawEyeRy - 1,
                                                  drawEyeRx + drawEyeRwidth , drawEyeRy + eyeLidExtraHeight - 1, BGCOLOR);
                    }
                    else
                        display.fillRoundRect(drawEyeRx - 2, drawEyeRy - 1, drawEyeRwidth + 4, eyeLidExtraHeight + 2, eyeRborderRadiusCurrent, BGCOLOR);
                }
            }
            else
            {

                if (eyeLidExtraEyes == 3 || eyeLidExtraEyes == 1)
                {
                    if (eyeLidExtraShape == SHAPE_TRIANGLE)



                        display.fillTriangle(drawEyeLx - 2, drawEyeLy - 1,
                                              drawEyeLx + drawEyeLwidth + 2, drawEyeLy - 1,
                                              drawEyeLx - 2, drawEyeLy + eyeLidExtraHeight - 1, BGCOLOR);
                    else
                        display.fillRoundRect(drawEyeLx - 2, drawEyeLy - 1, drawEyeLwidth + 4, eyeLidExtraHeight + 2, eyeLborderRadiusCurrent, BGCOLOR);
                }
            }
        }




        if (eyeBottomLidExtra > 0 && lidBottomMode == 255 && (!lidSplit || lidBottomModeR == 255))
        {
            if (!cyclops)
            {
                if (eyeBottomLidEyes == 3 || eyeBottomLidEyes == 1)
                {
                    if (eyeBottomLidShape == SHAPE_TRIANGLE)
                        display.fillTriangle(drawEyeLx, drawEyeLy + drawEyeLheight + 1,
                                              drawEyeLx + drawEyeLwidth, drawEyeLy + drawEyeLheight + 1,
                                              drawEyeLx, drawEyeLy + drawEyeLheight - eyeBottomLidExtra + 1, BGCOLOR);
                    else
                        display.fillRoundRect(drawEyeLx - 1, (drawEyeLy + drawEyeLheight) - eyeBottomLidExtra + 1,
                                               drawEyeLwidth + 2, eyeBottomLidExtra + 2, eyeLborderRadiusCurrent, BGCOLOR);
                }
                if (eyeBottomLidEyes == 3 || eyeBottomLidEyes == 2)
                {
                    if (eyeBottomLidShape == SHAPE_TRIANGLE)
                        display.fillTriangle(drawEyeRx - 1, drawEyeRy + drawEyeRheight + 1,
                                              drawEyeRx + drawEyeRwidth - 1, drawEyeRy + drawEyeRheight + 1,
                                              drawEyeRx + drawEyeRwidth - 1, drawEyeRy + drawEyeRheight - eyeBottomLidExtra + 1, BGCOLOR);
                    else
                        display.fillRoundRect(drawEyeRx - 1, (drawEyeRy + drawEyeRheight) - eyeBottomLidExtra + 1,
                                               drawEyeRwidth + 2, eyeBottomLidExtra + 2, eyeRborderRadiusCurrent, BGCOLOR);
                }
            }
            else
            {

                if (eyeBottomLidEyes == 3 || eyeBottomLidEyes == 1)
                {
                    if (eyeBottomLidShape == SHAPE_TRIANGLE)
                        display.fillTriangle(drawEyeLx - 2, drawEyeLy + drawEyeLheight + 1,
                                              drawEyeLx + drawEyeLwidth + 2, drawEyeLy + drawEyeLheight + 1,
                                              drawEyeLx - 2, drawEyeLy + drawEyeLheight - eyeBottomLidExtra + 1, BGCOLOR);
                    else
                        display.fillRoundRect(drawEyeLx - 2, (drawEyeLy + drawEyeLheight) - eyeBottomLidExtra + 1,
                                               drawEyeLwidth + 4, eyeBottomLidExtra + 2, eyeLborderRadiusCurrent, BGCOLOR);
                }
            }
        }




function drawLidMask(ex, ey, ew, eh, mode, wPct, hPct, dxPct, dyPct, radPct, isTop) {
            if (mode < 1 || mode > 9)
                return;
let w = idiv(ew * wPct, 100);
let h = idiv(eh * hPct, 100);
            if (w < 1) w = 1;
            if (h < 1) h = 1;
let cx = ex + idiv(ew, 2) + idiv(ew * dxPct, 100);
let cy = ey + idiv(eh, 2) + idiv(eh * dyPct, 100);

let shortSide = (w < h) ? w : h;
let rr = idiv(shortSide * radPct, 100);
            if (rr > idiv(shortSide, 2)) rr = idiv(shortSide, 2);
            if (mode == 2)
            {
                display.fillRoundRect(cx - idiv(w, 2), cy - idiv(h, 2), w, h, rr, BGCOLOR);
                if (rr > 0)
                {


                    if (isTop)
                        display.fillRoundRect(cx - idiv(w, 2), cy - idiv(h, 2), w, idiv(h, 2) + 1, 0, BGCOLOR);
                    else
                        display.fillRoundRect(cx - idiv(w, 2), cy, w, idiv(h, 2) + 1, 0, BGCOLOR);
                }
            }
            else if (mode == 3)
            {
                display.fillEllipse(cx, cy, idiv(w, 2), idiv(h, 2), BGCOLOR);
            }
            else if (mode == 1)
            {
                if (isTop)
                    fillRoundTriangle(cx - idiv(w, 2), cy - idiv(h, 2), cx + idiv(w, 2), cy - idiv(h, 2), cx, cy + idiv(h, 2), rr, BGCOLOR);
                else
                    fillRoundTriangle(cx - idiv(w, 2), cy + idiv(h, 2), cx + idiv(w, 2), cy + idiv(h, 2), cx, cy - idiv(h, 2), rr, BGCOLOR);
            }



            else if (mode == 4)
            {
                fillRoundTriangle(cx + idiv(w, 2), cy - idiv(h, 2), cx + idiv(w, 2), cy + idiv(h, 2), cx - idiv(w, 2), cy, rr, BGCOLOR);
            }
            else if (mode == 5)
            {
                fillRoundTriangle(cx - idiv(w, 2), cy - idiv(h, 2), cx + idiv(w, 2), cy, cx - idiv(w, 2), cy + idiv(h, 2), rr, BGCOLOR);
            }
            else if (mode == 6)
            {
                fillRoundTriangle(cx - idiv(w, 2), cy - idiv(h, 2), cx + idiv(w, 2), cy - idiv(h, 2), cx - idiv(w, 2), cy + idiv(h, 2), rr, BGCOLOR);
            }
            else if (mode == 7)
            {
                fillRoundTriangle(cx - idiv(w, 2), cy - idiv(h, 2), cx + idiv(w, 2), cy - idiv(h, 2), cx + idiv(w, 2), cy + idiv(h, 2), rr, BGCOLOR);
            }
            else if (mode == 8)
            {
                fillRoundTriangle(cx - idiv(w, 2), cy + idiv(h, 2), cx - idiv(w, 2), cy - idiv(h, 2), cx + idiv(w, 2), cy + idiv(h, 2), rr, BGCOLOR);
            }
            else
            {
                fillRoundTriangle(cx + idiv(w, 2), cy + idiv(h, 2), cx + idiv(w, 2), cy - idiv(h, 2), cx - idiv(w, 2), cy + idiv(h, 2), rr, BGCOLOR);
            }
}
        if (lidTopMode != 255 || (lidSplit && lidTopModeR != 255))
        {
            drawLidMask(drawEyeLx, drawEyeLy, drawEyeLwidth, drawEyeLheight,
                        lidTopMode, lidTopWPct, lidTopHPct, lidTopDxPct, lidTopDyPct, lidTopRadiusPct, true);
            if (!cyclops)
            {
                if (lidSplit)
                    drawLidMask(drawEyeRx, drawEyeRy, drawEyeRwidth, drawEyeRheight,
                                lidTopModeR, lidTopWPctR, lidTopHPctR, lidTopDxPctR, lidTopDyPctR, lidTopRadiusPctR, true);
                else
                    drawLidMask(drawEyeRx, drawEyeRy, drawEyeRwidth, drawEyeRheight,
                                lidTopMode, lidTopWPct, lidTopHPct, lidTopDxPct, lidTopDyPct, lidTopRadiusPct, true);
            }
        }
        if (lidBottomMode != 255 || (lidSplit && lidBottomModeR != 255))
        {
            drawLidMask(drawEyeLx, drawEyeLy, drawEyeLwidth, drawEyeLheight,
                        lidBottomMode, lidBottomWPct, lidBottomHPct, lidBottomDxPct, lidBottomDyPct, lidBottomRadiusPct, false);
            if (!cyclops)
            {
                if (lidSplit)
                    drawLidMask(drawEyeRx, drawEyeRy, drawEyeRwidth, drawEyeRheight,
                                lidBottomModeR, lidBottomWPctR, lidBottomHPctR, lidBottomDxPctR, lidBottomDyPctR, lidBottomRadiusPctR, false);
                else
                    drawLidMask(drawEyeRx, drawEyeRy, drawEyeRwidth, drawEyeRheight,
                                lidBottomMode, lidBottomWPct, lidBottomHPct, lidBottomDxPct, lidBottomDyPct, lidBottomRadiusPct, false);
            }
        }


        if (sweat)
        {

            if (sweat1YPos <= sweat1YPosMax)
            {
                sweat1YPos += 0.5;
            }
            else
            {
                sweat1XPosInitial = random(30);
                sweat1YPos = 2;
                sweat1YPosMax = (random(10) + 10);
                sweat1Width = 1;
                sweat1Height = 2;
            }
            if (sweat1YPos <= idiv(sweat1YPosMax, 2))
            {
                sweat1Width += 0.5;
                sweat1Height += 0.5;
            }
            else
            {
                sweat1Width -= 0.1;
                sweat1Height -= 0.5;
            }
            sweat1XPos = sweat1XPosInitial - (sweat1Width / 2);
            display.fillRoundRect(sweat1XPos, sweat1YPos, sweat1Width, sweat1Height, sweatBorderradius, MAINCOLOR);


            if (sweat2YPos <= sweat2YPosMax)
            {
                sweat2YPos += 0.5;
            }
            else
            {
                sweat2XPosInitial = random((screenWidth - 60)) + 30;
                sweat2YPos = 2;
                sweat2YPosMax = (random(10) + 10);
                sweat2Width = 1;
                sweat2Height = 2;
            }
            if (sweat2YPos <= idiv(sweat2YPosMax, 2))
            {
                sweat2Width += 0.5;
                sweat2Height += 0.5;
            }
            else
            {
                sweat2Width -= 0.1;
                sweat2Height -= 0.5;
            }
            sweat2XPos = sweat2XPosInitial - (sweat2Width / 2);
            display.fillRoundRect(sweat2XPos, sweat2YPos, sweat2Width, sweat2Height, sweatBorderradius, MAINCOLOR);


            if (sweat3YPos <= sweat3YPosMax)
            {
                sweat3YPos += 0.5;
            }
            else
            {
                sweat3XPosInitial = (screenWidth - 30) + (random(30));
                sweat3YPos = 2;
                sweat3YPosMax = (random(10) + 10);
                sweat3Width = 1;
                sweat3Height = 2;
            }
            if (sweat3YPos <= idiv(sweat3YPosMax, 2))
            {
                sweat3Width += 0.5;
                sweat3Height += 0.5;
            }
            else
            {
                sweat3Width -= 0.1;
                sweat3Height -= 0.5;
            }
            sweat3XPos = sweat3XPosInitial - (sweat3Width / 2);
            display.fillRoundRect(sweat3XPos, sweat3YPos, sweat3Width, sweat3Height, sweatBorderradius, MAINCOLOR);
        }


        if (tear)
        {

            tearL_X = drawEyeLx + idiv(drawEyeLwidth, 2) - tearL_Width / 2;
            if (tearL_Fall < 0 || tearL_Fall > tearL_FallMax)
            {
                tearL_Fall = 0;
                tearL_FallMax = random(12) + 10;
                tearL_Width = 2;
                tearL_Height = 3;
            }
            else
            {
                tearL_Fall += 0.5;
            }

            if (tearL_Fall <= tearL_FallMax / 2)
            {
                tearL_Width += 0.7;
                tearL_Height += 0.8;
            }
            else
            {
                tearL_Width -= 0.1;
                tearL_Height -= 0.5;
            }

            tearL_Y = drawEyeLy + drawEyeLheight + 1 + tearL_Fall;
            tearL_StartY = drawEyeLy + drawEyeLheight + 1;
            tearL_YMax = Math.trunc(tearL_StartY + tearL_FallMax);

            if (tearL_Width < 1) tearL_Width = 1;
            if (tearL_Height < 1) tearL_Height = 1;
            display.fillRoundRect(tearL_X, tearL_Y, tearL_Width, tearL_Height, tearBorderradius, MAINCOLOR);


            if (!cyclops)
            {
                tearR_X = drawEyeRx + idiv(drawEyeRwidth, 2) - tearR_Width / 2;
                if (tearR_Fall < 0 || tearR_Fall > tearR_FallMax)
                {
                    tearR_Fall = 0;
                    tearR_FallMax = random(12) + 10;
                    tearR_Width = 2;
                    tearR_Height = 3;
                }
                else
                {
                    tearR_Fall += 0.5;
                }
                if (tearR_Fall <= tearR_FallMax / 2)
                {
                    tearR_Width += 0.7;
                    tearR_Height += 0.8;
                }
                else
                {
                    tearR_Width -= 0.1;
                    tearR_Height -= 0.5;
                }
                tearR_Y = drawEyeRy + drawEyeRheight + 1 + tearR_Fall;
                tearR_StartY = drawEyeRy + drawEyeRheight + 1;
                tearR_YMax = Math.trunc(tearR_StartY + tearR_FallMax);
                if (tearR_Width < 1) tearR_Width = 1;
                if (tearR_Height < 1) tearR_Height = 1;
                display.fillRoundRect(tearR_X, tearR_Y, tearR_Width, tearR_Height, tearBorderradius, MAINCOLOR);
            }
        }





        if (sleepy && eyeSleepyReduction > 0 && lidTopMode == 255 && lidBottomMode == 255 && !lidSplit)
        {
            if (!cyclops)
            {
                display.fillTriangle(drawEyeLx, drawEyeLy + idiv(drawEyeLheight, 2), drawEyeLx + drawEyeLwidth, drawEyeLy + idiv(drawEyeLheight, 2),
                                      drawEyeLx, drawEyeLy + idiv(drawEyeLheight, 2) + eyeSleepyReduction, BGCOLOR);
                display.fillTriangle(drawEyeRx - 1, drawEyeRy + idiv(drawEyeRheight, 2), drawEyeRx + drawEyeRwidth - 1, drawEyeRy + idiv(drawEyeRheight, 2),
                                      drawEyeRx + drawEyeRwidth - 1, drawEyeRy + idiv(drawEyeRheight, 2) + eyeSleepyReduction, BGCOLOR);
            }
            else
            {
                display.fillTriangle(drawEyeLx, drawEyeLy + idiv(drawEyeLheight, 2), drawEyeLx + drawEyeLwidth, drawEyeLy + idiv(drawEyeLheight, 2),
                                      drawEyeLx + idiv(drawEyeLwidth, 2), drawEyeLy + idiv(drawEyeLheight, 2) + eyeSleepyReduction, BGCOLOR);
            }
        }


        if (eyelidsEvilHeight > 0 && lidTopMode == 255 && (!lidSplit || lidTopModeR == 255))
        {
            if (!cyclops)
            {
                display.fillRoundRect(
                    drawEyeLx + 4,
                    drawEyeLy - 2,
                    drawEyeLwidth,
                    eyelidsEvilHeight,
                    eyeLborderRadiusCurrent,
                    BGCOLOR);
                display.fillRoundRect(
                    drawEyeRx - 4,
                    drawEyeRy - 2,
                    drawEyeRwidth,
                    eyelidsEvilHeight,
                    eyeRborderRadiusCurrent,
                    BGCOLOR);
            }
            else
            {
                display.fillRoundRect(
                    drawEyeLx + 4,
                    drawEyeLy - 2,
                    drawEyeLwidth -8,
                    eyelidsEvilHeight,
                    eyeLborderRadiusCurrent,
                    BGCOLOR);
            }
        }



        if (loving && eyeLovingOffset > 0 && !heartEyes)
        {



            if (lovingDeco)
            {
let heartX = drawEyeLx + idiv(drawEyeLwidth, 2);
let heartY = drawEyeLy - 8 - eyeLovingOffset;
                display.fillTriangle(heartX - 3, heartY + 2, heartX, heartY - 2, heartX + 2, heartY + 2, MAINCOLOR);
                display.fillTriangle(heartX - 2, heartY + 2, heartX, heartY - 2, heartX + 3, heartY + 2, MAINCOLOR);
                display.fillTriangle(heartX - 3, heartY + 2, heartX + 3, heartY + 2, heartX, heartY + 5, MAINCOLOR);

                if (!cyclops)
                {
                    heartX = drawEyeRx + idiv(drawEyeRwidth, 2);
                    display.fillTriangle(heartX - 3, heartY + 2, heartX, heartY - 2, heartX + 2, heartY + 2, MAINCOLOR);
                    display.fillTriangle(heartX - 2, heartY + 2, heartX, heartY - 2, heartX + 3, heartY + 2, MAINCOLOR);
                    display.fillTriangle(heartX - 3, heartY + 2, heartX + 3, heartY + 2, heartX, heartY + 5, MAINCOLOR);
                }
            }

let lovingBottomOffset = idiv(drawEyeLheight, 5);
            if (lovingBottomOffset < 4) lovingBottomOffset = 4;
            display.fillRoundRect(drawEyeLx - 1, (drawEyeLy + drawEyeLheight) - lovingBottomOffset + 1,
                                   drawEyeLwidth + 2, lovingBottomOffset + 2, eyeLborderRadiusCurrent, BGCOLOR);
            if (!cyclops)
            {
                display.fillRoundRect(drawEyeRx - 1, (drawEyeRy + drawEyeRheight) - lovingBottomOffset + 1,
                                       drawEyeRwidth + 2, lovingBottomOffset + 2, eyeRborderRadiusCurrent, BGCOLOR);
            }
        }



        if (sleepy && sleepMarks)
        {
let zStep = 1000;
let zPhase = Math.trunc(millis() % (zStep * 3));
let zVisible = idiv(zPhase, zStep) + 1;
let zRight = (cyclops ? drawEyeLx + drawEyeLwidth : drawEyeRx + drawEyeRwidth);
let zTop = (cyclops ? drawEyeLy : drawEyeRy);
            for (let zi = 0; zi < zVisible && zi < 3; zi++)
            {
let zSize = 4 + zi;
let zx = zRight + 1 + zi * 4;
let zy = zTop - 2 - zi * 6 - zSize;
                if (zx > screenWidth - zSize - 1) zx = screenWidth - zSize - 1;
                if (zy < 1) zy = 1;
                display.drawLine(zx, zy, zx + zSize, zy, MAINCOLOR);
                display.drawLine(zx, zy + zSize, zx + zSize, zy + zSize, MAINCOLOR);
                display.drawLine(zx + zSize, zy + 1, zx, zy + zSize - 1, MAINCOLOR);
            }
        }







        if (mouthShape >= 1 && mouthShape <= 7)
        {
let mw = mouthWidth;
let mh = mouthHeight;
            if (mouthPulse)
            {
let mperiod = (mouthPulsePeriodMs < 120) ? 120 : mouthPulsePeriodMs;
let mphase = Math.trunc(millis() % mperiod);
let mtp = 1.0 * mphase / mperiod;
let mtri = (mtp < 0.5) ? (mtp * 2.0) : (2.0 - mtp * 2.0);
let msm = mtri * mtri * (3.0 - 2.0 * mtri);


let mampH = idiv(mouthHeight * mouthPulseAmpPct, 100);
let mampW = idiv(mouthWidth * mouthPulseAmpPct, 100);
let mdH = (mouthPulseMode == 2) ? 0 : Math.trunc(msm * mampH);
let mdW = (mouthPulseMode == 1) ? 0 : Math.trunc(msm * mampW);
                mh += mdH;
                mw += mdW;
                if (mh < 2) mh = 2;
                if (mw < 2) mw = 2;
            }
let mcx = idiv(screenWidth, 2) + mouthOffsetX;
let mcy = idiv(screenHeight, 2) + mouthOffsetY;



function drawMouthShape(ccx, ccy, cw, ch, shape, radPct, color) {
                if (cw < 2) cw = 2;
                if (ch < 2) ch = 2;
let cx0 = ccx - idiv(cw, 2);
let cy0 = ccy - idiv(ch, 2);
let cshort = (cw < ch) ? cw : ch;
let crr = idiv(cshort * radPct, 100);
                if (shape == 1)
                {
                    display.fillRoundRect(cx0, cy0, cw, ch, crr, color);
                }
                else if (shape == 2)
                {
                    display.fillEllipse(ccx, ccy, idiv(cw, 2), idiv(ch, 2), color);
                }
                else if (shape == 3)
                {
let crx = idiv(cw, 2);
let cry = ch;
                    for (let cdy = 0; cdy < cry; cdy++)
                    {
let ct = 1.0 * cdy / cry;
let ck = 1.0 - (1.0 - ct) * (1.0 - ct);
                        if (ck < 0) ck = 0;
let cdx = Math.trunc(crx * sqrt(ck));
                        display.fillRoundRect(ccx - cdx, cy0 + cdy, cdx * 2 + 1, 1, 0, color);
                    }
                }
                else if (shape == 4)
                {
let crx = idiv(cw, 2);
let cry = ch;
                    for (let cdy = 0; cdy < cry; cdy++)
                    {
let ct = 1.0 * cdy / cry;
let ck = 1.0 - ct * ct;
                        if (ck < 0) ck = 0;
let cdx = Math.trunc(crx * sqrt(ck));
                        display.fillRoundRect(ccx - cdx, cy0 + cdy, cdx * 2 + 1, 1, 0, color);
                    }
                }
                else if (shape == 5)
                {
                    fillRoundTriangle(cx0, cy0 + ch, cx0 + cw, cy0 + ch, ccx, cy0, crr, color);
                }
                else if (shape == 6)
                {
                    fillRoundTriangle(cx0, cy0, cx0 + cw, cy0, ccx, cy0 + ch, crr, color);
                }
                else
                {
let cr2 = (cw < ch) ? (idiv(cw, 2)) : (idiv(ch, 2));
                    display.fillEllipse(ccx, ccy, cr2, cr2, color);
                }
}

            drawMouthShape(mcx, mcy, mw, mh, mouthShape, mouthRadiusPct, MAINCOLOR);


            if (mouthHoleShape >= 1 && mouthHoleShape <= 7 &&
                mouthHoleWidth >= 2 && mouthHoleHeight >= 2)
            {
                drawMouthShape(mcx + mouthHoleX, mcy + mouthHoleY,
                               mouthHoleWidth, mouthHoleHeight, mouthHoleShape,
                               mouthHoleRadiusPct, BGCOLOR);
            }
        }

        display.display();

    }



// ===== C++ 重载派发（按实参个数，等价于原库的重载解析）=====
// setAutoblinker: 3 参 → setAutoblinker$1 | 1 参 → setAutoblinker$2
function setAutoblinker(...a) {
  if (a.length >= 3) return setAutoblinker$1(...a);
  return setAutoblinker$2(...a);
}
// setIdleMode: 3 参 → setIdleMode$1 | 1 参 → setIdleMode$2
function setIdleMode(...a) {
  if (a.length >= 3) return setIdleMode$1(...a);
  return setIdleMode$2(...a);
}
// setHFlicker: 2 参 → setHFlicker$1 | 1 参 → setHFlicker$2
function setHFlicker(...a) {
  if (a.length >= 2) return setHFlicker$1(...a);
  return setHFlicker$2(...a);
}
// setVFlicker: 2 参 → setVFlicker$1 | 1 参 → setVFlicker$2
function setVFlicker(...a) {
  if (a.length >= 2) return setVFlicker$1(...a);
  return setVFlicker$2(...a);
}
// setSizePulse: 4 参 → setSizePulse$1 | 1 参 → setSizePulse$2
function setSizePulse(...a) {
  if (a.length >= 4) return setSizePulse$1(...a);
  return setSizePulse$2(...a);
}
// close: 0 参 → close$1 | 2 参 → close$2
function close(...a) {
  if (a.length >= 2) return close$2(...a);
  return close$1(...a);
}
// open: 0 参 → open$1 | 2 参 → open$2
function open(...a) {
  if (a.length >= 2) return open$2(...a);
  return open$1(...a);
}
// blink: 0 参 → blink$1 | 2 参 → blink$2
function blink(...a) {
  if (a.length >= 2) return blink$2(...a);
  return blink$1(...a);
}

// ===== 对外接口（给网页用）=====
const RoboEyesPort = {
  init(width, height, fps) {
    fbInit(width, height);
    BGCOLOR = 0; MAINCOLOR = 1;
    initEyes(display);
    begin(width, height, fps);
  },
  setNow(ms) { __nowMs = ms; },
  update() { update(); },
  draw() { drawEyes(); },
  setMood(m) { setMood(m); },
  setWidth(l, r) { setWidth(l, r); },
  setHeight(l, r) { setHeight(l, r); },
  setBorderradius(l, r) { setBorderradius(l, r); },
  setSpacebetween(v) { setSpacebetween(v); },
  setPupilSizePercent(v) { setPupilSizePercent(v); },
  setPupilOffsetPercent(dx, dy) { setPupilOffsetPercent(dx, dy); },
  setCustomEyeShape(on, rTop, rBot, sTop, sBot) { setCustomEyeShape(on, rTop, rBot, sTop, sBot); },
  setPupilShape(shape, wPct, hPct) { setPupilShape(shape, wPct, hPct); },
  setPupilRadius(pct) { setPupilRadius(pct); },
  setPupilPulse(on, ampPct, periodMs, mode) { setPupilPulse(on, ampPct, periodMs, mode); },
  setPupilPath(enabled, x1, y1, x2, y2, travelMs, holdAMs, holdBMs) { setPupilPath(enabled, x1, y1, x2, y2, travelMs, holdAMs, holdBMs); },
  setPupilPathR(enabled, x1, y1, x2, y2, travelMs, holdAMs, holdBMs) { setPupilPathR(enabled, x1, y1, x2, y2, travelMs, holdAMs, holdBMs); },
  setManualLid(topMode, topPct, botMode, botPct) { setManualLid(topMode, topPct, botMode, botPct); },
  setHeartEyes(on) { setHeartEyes(on); },
  setSizePulse(on, ampPct, periodMs, mode) { setSizePulse(on, ampPct, periodMs, mode); },
  setHeartShape(lobePct, lobeYPct, tipPct, widthPct) { setHeartShape(lobePct, lobeYPct, tipPct, widthPct); },
  setTopLid(mode, wPct, hPct, dxPct, dyPct) { setTopLid(mode, wPct, hPct, dxPct, dyPct); },
  setBottomLid(mode, wPct, hPct, dxPct, dyPct) { setBottomLid(mode, wPct, hPct, dxPct, dyPct); },
  setLidRadius(topPct, botPct) { setLidRadius(topPct, botPct); },
  setLidRadiusR(topPct, botPct) { setLidRadiusR(topPct, botPct); },
  setLidSplit(on) { setLidSplit(on); },
  setTopLidR(mode, wPct, hPct, dxPct, dyPct) { setTopLidR(mode, wPct, hPct, dxPct, dyPct); },
  setBottomLidR(mode, wPct, hPct, dxPct, dyPct) { setBottomLidR(mode, wPct, hPct, dxPct, dyPct); },
  setEyeSplit(on) { setEyeSplit(on); },
  setPupilSplit(on) { setPupilSplit(on); },
  setCustomEyeShapeR(rTop, rBot, sTop, sBot) { setCustomEyeShapeR(rTop, rBot, sTop, sBot); },
  setPupilSizePercentR(v) { setPupilSizePercentR(v); },
  setPupilOffsetPercentR(dx, dy) { setPupilOffsetPercentR(dx, dy); },
  setPupilShapeR(shape, wPct, hPct, radiusPct) { setPupilShapeR(shape, wPct, hPct, radiusPct); },
  setHeartEyesR(on) { setHeartEyesR(on); },
  setHeartShapeR(lobePct, gapPct, lobeYPct, tipPct) { setHeartShapeR(lobePct, gapPct, lobeYPct, tipPct); },
  setSleepMarks(on) { setSleepMarks(on); },
  setLovingDeco(on) { setLovingDeco(on); },
  setFramerate(v) { setFramerate(v); },
  setPosition(v) { setPosition(v); },
  setCuriosity(v) { setCuriosity(v); },
  setCyclops(v) { setCyclops(v); },
  setCyclopsScale(pct) { setCyclopsScale(pct); },
  setCyclopsOffset(dx, dy) { setCyclopsOffset(dx, dy); },
  setMaskBuiltinFx(on) { setMaskBuiltinFx(on); },
  setEyeOffset(dx, dy) { setEyeOffset(dx, dy); },
  setEyeBaseShape(s) { setEyeBaseShape(s); },
  setEyeBaseShapeR(s) { setEyeBaseShapeR(s); },
  setEyeOffsetR(dx, dy) { setEyeOffsetR(dx, dy); },
  setMouth(shape, w, h, dx, dy, r) { setMouth(shape, w, h, dx, dy, r); },
  setMouthPulse(on, amp, period, mode) { setMouthPulse(on, amp, period, mode); },
  setMouthHole(shape, w, h, dx, dy, r) { setMouthHole(shape, w, h, dx, dy, r); },
  clearMouth() { clearMouth(); },
  setAutoblinker(on, interval, variation) { setAutoblinker(on, interval, variation); },
  setIdleMode(on, interval, variation) { setIdleMode(on, interval, variation); },
  setSweat(v) { setSweat(v); },
  setTear(v) { setTear(v); },
  setHFlicker(on, amp) { setHFlicker(on, amp); },
  setVFlicker(on, amp) { setVFlicker(on, amp); },
  animLaugh() { anim_laugh(); },
  animConfused() { anim_confused(); },
  getFb() { return fb; },
  getDisplay() { return display; },
  // 调试用：把关键运行态吐出来核对（瞳孔/尺寸/间距）
  getState() {
    return {
      eyeLx, eyeLy, eyeRx, eyeRy,
      eyeLwidthCurrent, eyeLheightCurrent, eyeRwidthCurrent, eyeRheightCurrent,
      eyeLwidthNext, eyeLheightNext,
      spaceBetweenCurrent, spaceBetweenNext,
      radiusL: eyeLborderRadiusCurrent, radiusR: eyeRborderRadiusCurrent,
      pupilOffX_L: eyePupilOffX_L, pupilOffY_L: eyePupilOffY_L,
      pupilOffX_R: eyePupilOffX_R, pupilOffY_R: eyePupilOffY_R,
      pupilSizeMod: eyePupilSizeMod,
      pupilSizePct, pupilOffXPct, pupilOffYPct,
      eyeShapeCustom, eyeRadiusTopPct, eyeRadiusBottomPct, eyeSlopeTopPct, eyeSlopeBottomPct,
      pupilWPct, pupilHPct, pupilShape, lidTopMode, lidTopWPct, lidTopHPct, lidTopRadiusPct, lidBottomMode, lidBottomWPct, lidBottomHPct, lidBottomRadiusPct,
      eyeLheightDefault, eyeRheightDefault, eyeRyDefault, eyeLyDefault, eyeRyNext, eyeLyNext,
      eyeSplit, spaceBetweenDefault,
      eyelidTired: eyelidsTiredHeight, eyelidAngry: eyelidsAngryHeight,
      eyelidExtra: eyeLidExtraHeight, bottomLidExtra: eyeBottomLidExtra,
      surprisedEnlarge: eyeSurprisedEnlargement, sleepyReduction: eyeSleepyReduction,
      evilSlant: eyeEvilSlant, lovingOffset: eyeLovingOffset,
      curious: curious, cyclops: cyclops, sweat: sweat, tear: tear,
      hFlicker, vFlicker, hFlickerAmplitude, vFlickerAmplitude,
      moodState: [tired, angry, happy, surprised, sleepy, evil, loving, laughing, funny,
                  sad, crying, embarrassed, shocked, thinking, winking, cool, delicious,
                  kissy, silly, confusedEmo]
    };
  },
  getFrameInterval() { return frameInterval; },
  getIdleParams() { return { idle, idleInterval, idleIntervalVariation }; },
  getBlinkParams() { return { autoblinker, blinkInterval, blinkIntervalVariation }; },
  getGeometry() {
    return { eyeLw: eyeLwidthDefault, eyeLh: eyeLheightDefault, eyeRw: eyeRwidthDefault,
             eyeRh: eyeRheightDefault, radiusL: eyeLborderRadiusDefault,
             radiusR: eyeRborderRadiusDefault, space: spaceBetweenDefault,
             screenWidth: screenWidth, screenHeight: screenHeight };
  }
};

if (typeof module !== 'undefined' && module.exports) module.exports = RoboEyesPort;
__root.RoboEyesPort = RoboEyesPort;

})(typeof window !== 'undefined' ? window : globalThis);
