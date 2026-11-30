#!/usr/bin/env python3
"""把 main/third_party/roboeyes/src/FluxGarage_RoboEyes.h 机械转译成 JS。

为什么不手写：表情/眨眼/瞳孔的动画逻辑全在原头文件里，手写会走样。
本脚本只做语法层面的等价转换（类拉平成全局函数、去掉 C++ 类型、-> 改 .），
逻辑表达式一律不动；额外只处理一处语义差异：
  C++ 的 int/int 是截断除法，JS 是浮点除法 —— 检测到两边都是整型时换成 idiv(a, b)。

运行： python build_preview.py <固件仓库根目录>     （例如 python build_preview.py E:\music_dj_idf6）
产物： roboeyes_port.js（自动生成，不要手改）
"""

import re
import pathlib
import sys

# ★ 2026-11-29 独立工作区版：工具已抽出固件仓库，仓库路径改成命令行传入
if len(sys.argv) > 1:
    ROOT = pathlib.Path(sys.argv[1]).resolve()
else:
    ROOT = pathlib.Path(__file__).resolve().parents[2]
    if not (ROOT / "main" / "third_party" / "roboeyes" / "src" / "FluxGarage_RoboEyes.h").exists():
        print("用法: python build_preview.py <固件仓库根目录>")
        print("例如: python build_preview.py E:\\music_dj_idf6")
        sys.exit(1)
HEADER = ROOT / "main" / "third_party" / "roboeyes" / "src" / "FluxGarage_RoboEyes.h"
OUT = pathlib.Path(__file__).resolve().parent / "roboeyes_port.js"

FLOAT_TYPES = {"float", "double"}
RET_TYPES = ["void", "bool", "int", "byte", "uint8_t", "uint16_t", "float", "unsigned long", "unsigned short"]
TYPE_ALT = (r"unsigned\s+long|unsigned\s+short|unsigned\s+char|unsigned\s+int|signed\s+char|uint32_t|uint16_t|uint8_t|"
            r"byte|int|bool|float|double|long|short")

# 函数返回类型（用于整数除法推断）
FUNC_RET_INT = {"getScreenConstraint_X", "getScreenConstraint_Y"}


def strip_comments(text: str) -> str:
    """去掉 // 与 /* */ 注释（本文件没有字符串字面量，可以直接按行处理）。

    注意顺序：先跳过整块注释内部的整行（那里可能有 https:// 这种 URL），
    再对普通行先砍 // 再砍 /*。否则 `//****` 这类横幅会被误判成块注释开头。
    """
    out = []
    in_block = False
    for line in text.splitlines():
        if in_block:
            if "*/" in line:
                line = line.split("*/", 1)[1]
                in_block = False
            else:
                out.append("")
                continue
        line = line.split("//", 1)[0]
        while "/*" in line:
            before, _, rest = line.partition("/*")
            if "*/" in rest:
                line = before + rest.split("*/", 1)[1]
            else:
                line = before
                in_block = True
                break
        out.append(line.rstrip())
    return "\n".join(out)


def parse_params(raw: str):
    """'byte mood, int interval' -> (['mood','interval'], {'mood':'int',...})"""
    raw = raw.strip()
    if not raw or raw == "void":
        return [], {}
    names, types = [], {}
    for part in raw.split(","):
        part = part.strip()
        m = re.match(r"^(.*?)([A-Za-z_]\w*)\s*$", part)
        if not m:
            continue
        typename, name = m.group(1).strip(), m.group(2)
        typename = typename.rstrip("*&").strip()
        names.append(name)
        types[name] = "float" if typename in FLOAT_TYPES else "int"
    return names, types


def build_type_map(lines):
    """收集所有声明，得到 变量名 -> int/float。"""
    types = {}
    decl_re = re.compile(r"^\s*(?:%s)\s+([A-Za-z_]\w*)\s*(?:=|;|\()" % TYPE_ALT)
    for line in lines:
        m = decl_re.match(line)
        if not m:
            continue
        typename = " ".join(line.strip().split()[:2]) if line.strip().startswith("unsigned") \
            else line.strip().split()[0]
        types[m.group(1)] = "float" if typename in FLOAT_TYPES else "int"
    return types


def _scan_left_atom(line: str, pos: int):
    """从 pos 向前取一个原子（标识符/数字/括号组），返回其实起下标。"""
    i = pos
    while i >= 0 and line[i] == " ":
        i -= 1
    if i < 0:
        return None
    if line[i] == ")":
        depth, j = 0, i
        while j >= 0:
            if line[j] == ")":
                depth += 1
            elif line[j] == "(":
                depth -= 1
                if depth == 0:
                    break
            j -= 1
        if j < 0:
            return None
        k = j - 1
        while k >= 0 and line[k] == " ":
            k -= 1
        if k >= 0 and (line[k].isalnum() or line[k] in "_."):
            while k >= 0 and (line[k].isalnum() or line[k] in "_."):
                k -= 1
            return k + 1
        return j
    j = i
    while j >= 0 and (line[j].isalnum() or line[j] in "._"):
        j -= 1
    return j + 1


def _scan_right_atom(line: str, pos: int):
    """从 pos 向后取一个原子，返回其结束下标（不含）。"""
    k = pos
    while k < len(line) and line[k] == " ":
        k += 1
    if k >= len(line):
        return None
    if line[k] == "(":
        depth, j = 0, k
        while j < len(line):
            if line[j] == "(":
                depth += 1
            elif line[j] == ")":
                depth -= 1
                if depth == 0:
                    break
            j += 1
        return j + 1 if j < len(line) else None
    j = k
    while j < len(line) and (line[j].isalnum() or line[j] in "._"):
        j += 1
    # 标识符后面紧跟调用括号 → 一并纳入
    p = j
    while p < len(line) and line[p] == " ":
        p += 1
    if p < len(line) and line[p] == "(":
        depth, q = 0, p
        while q < len(line):
            if line[q] == "(":
                depth += 1
            elif line[q] == ")":
                depth -= 1
                if depth == 0:
                    break
            q += 1
        if q < len(line):
            return q + 1
    return j


def atom_bounds(line: str, idx: int):
    """取 '/' 左右两侧的原子表达式 [l_start, r_end)。

    关键：C++ 里 `*` 和 `/` 同级且左结合，所以 `a * 2 / 3` 的左操作数是 `a * 2`。
    左侧扫描必须把前面的 `* 原子` 一并吃进来，否则会算成 `a * idiv(2,3)` = 0。
    """
    l = _scan_left_atom(line, idx - 1)
    if l is None:
        return None
    while True:
        k = l - 1
        while k >= 0 and line[k] == " ":
            k -= 1
        if k < 0 or line[k] != "*":
            break
        prev = _scan_left_atom(line, k - 1)
        if prev is None:
            break
        l = prev
    r = _scan_right_atom(line, idx + 1)
    if r is None:
        return None
    return l, r


def classify(expr: str, types) -> str:
    expr = expr.strip()
    while expr.startswith("(") and expr.endswith(")"):
        depth, whole = 0, True
        for pos, ch in enumerate(expr):
            depth += 1 if ch == "(" else (-1 if ch == ")" else 0)
            if depth == 0 and pos != len(expr) - 1:
                whole = False
                break
        if not whole:
            break
        expr = expr[1:-1].strip()
    if re.fullmatch(r"-?\d+", expr):
        return "int"
    if re.fullmatch(r"-?\d*\.\d+", expr) or re.fullmatch(r"-?\d+\.", expr):
        return "float"
    if re.fullmatch(r"[A-Za-z_]\w*", expr):
        return types.get(expr, "int")
    for name in re.findall(r"[A-Za-z_]\w*", expr):
        if types.get(name) == "float":
            return "float"
    # 只要出现小数常量（1.5 / 0.5 之类）就是浮点运算；注意不能用 "去成员访问" 的写法，
    # 否则 0.5 里的 ".5" 会被当成成员名剥掉 → 误判成整型 → 椭圆被算成阶梯状。
    if re.search(r"(?<![\w.])\d+\.\d+", expr):
        return "float"
    return "int"


def convert_divisions(line: str, types, stats):
    """把整型除法改成 idiv(a, b)（从右往左处理，避免下标失效）。"""
    positions = []
    i = 0
    while i < len(line):
        ch = line[i]
        if ch == "/":
            prev = line[i - 1] if i else ""
            nxt = line[i + 1] if i + 1 < len(line) else ""
            if prev not in "/*" and nxt not in "/*=":
                positions.append(i)
        i += 1
    for idx in reversed(positions):
        b = atom_bounds(line, idx)
        if not b:
            stats["keep"] += 1
            continue
        l_start, r_end = b
        left, right = line[l_start:idx].strip(), line[idx + 1:r_end].strip()
        if classify(left, types) == "int" and classify(right, types) == "int":
            line = line[:l_start] + "idiv(" + left + ", " + right + ")" + line[r_end:]
            stats["idiv"] += 1
        else:
            stats["keep"] += 1
    return line


def scan_signatures(lines):
    """预扫所有函数签名，找出 C++ 重载（同名不同参数个数）。"""
    sigs = {}
    for line in lines:
        m = re.match(r"^(%s)\s+([A-Za-z_]\w*)\s*\((.*)\)\s*$" % "|".join(RET_TYPES), line.strip())
        if not m:
            continue
        names, _ = parse_params(m.group(3))
        sigs.setdefault(m.group(2), []).append(len(names))
    return {k: v for k, v in sigs.items() if len(v) > 1}


def convert_casts(line: str) -> str:
    """Integer casts become Math.trunc; floating-point casts are unnecessary in JS."""
    line = re.sub(r"\(\s*(?:float|double)\s*\)\s*", "", line)
    line = re.sub(r"\(\s*(?:int|byte|uint8_t|uint16_t)\s*\)\s*\(([^()]*(?:\([^()]*\)[^()]*)*)\)",
                  r"Math.trunc(\1)", line)
    line = re.sub(r"\(\s*(?:int|byte|uint8_t|uint16_t)\s*\)\s*([A-Za-z_]\w*)",
                  r"Math.trunc(\1)", line)
    return line


def transpile(src: str):
    code = strip_comments(src)
    lines = code.splitlines()
    types = build_type_map(lines)
    overloads = scan_signatures(lines)
    over_used = {}
    stats = {"idiv": 0, "keep": 0, "warn": []}
    out, skip_brace = [], False
    lambda_pending = 0

    for raw in lines:
        s = raw.strip()
        if not s:
            out.append("")
            continue
        if s.startswith("#define _FLUXGARAGE") or s.startswith("typedef"):
            continue
        if s.startswith("#define"):
            parts = s.split(None, 2)
            if len(parts) >= 3 and re.fullmatch(r"-?\d+", parts[2].strip()):
                out.append("const %s = %s;" % (parts[1], parts[2].strip()))
            else:
                stats["warn"].append("未处理的 define: " + s)
            continue
        if re.match(r"^#(include|ifndef|endif|ifdef)", s):
            continue
        if re.match(r"^template\s*<", s):
            continue
        if re.match(r"^class\s+RoboEyes", s):
            skip_brace = True   # 类体的那个 '{' 要一起丢掉
            continue
        if s in ("public:", "private:", "protected:"):
            continue
        if s == "};":
            if lambda_pending > 0:
                lambda_pending -= 1
                out.append("}")
            continue
        lam = re.match(r"^auto\s+([A-Za-z_]\w*)\s*=\s*\[&?\]\((.*)\)$", s)
        if lam:
            lname, lparams = lam.group(1), lam.group(2)
            names, ptypes = parse_params(lparams)
            types.update(ptypes)
            out.append("function %s(%s) {" % (lname, ", ".join(names)))
            skip_brace = True
            lambda_pending += 1
            continue
        if re.match(r"^RoboEyes\(AdafruitDisplay\s*&\s*disp\)$", s):
            out.append("function initEyes(disp) {")
            skip_brace = True
            lambda_pending += 1   # 构造函数结尾是 `};`，需要补一个 `}`
            continue
        m = re.match(r"^(%s)\s+([A-Za-z_]\w*)\s*\((.*)\)\s*$" % "|".join(RET_TYPES), s)
        if m:
            fname, params = m.group(2), m.group(3)
            names, ptypes = parse_params(params)
            types.update(ptypes)
            if fname in overloads:
                k = over_used.get(fname, 0)
                over_used[fname] = k + 1
                emitted = "%s$%d" % (fname, k + 1)
            else:
                emitted = fname
            out.append("function %s(%s) {" % (emitted, ", ".join(names)))
            skip_brace = True
            continue
        if skip_brace and s == "{":
            skip_brace = False
            continue
        mm = re.match(r"^(%s)\s+([A-Za-z_]\w*)\s*(?:=\s*(.+?))?;\s*$" % TYPE_ALT, s)
        if mm:
            name, init = mm.group(2), mm.group(3)
            decl = "let %s%s;" % (name, (" = " + init) if init is not None else "")
            # 声明行同样要过一遍类型转换 + 整数除法（漏了会让坐标变成 25.5 这种小数 → 写不进 1 位缓冲）
            out.append(convert_divisions(convert_casts(decl), types, stats))
            continue
        if re.match(r"^AdafruitDisplay\s*\*\s*display\s*;$", s):
            continue
        local = re.sub(r"\b(%s)\s+([A-Za-z_]\w*)\s*=" % TYPE_ALT, r"let \2 =", s)
        local = re.sub(r"\b(%s)\s+([A-Za-z_]\w*)\s*;" % TYPE_ALT, r"let \2;", local)
        if local != s:
            line = raw.replace(s, local)
        else:
            line = raw
        line = line.replace("display->", "display.")
        out.append(convert_divisions(convert_casts(line), types, stats))

    body = "\n".join(out).replace("display = &disp;", "// display 由垫片提供（见文件顶部）")
    return body, stats, overloads


PRELUDE = """// ===== 自动生成，请勿手改 =====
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
"""

EPILOGUE = """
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
"""


def main():
    src = HEADER.read_text(encoding="utf-8")
    body, stats, overloads = transpile(src)

    # C++ 重载（同名不同参数个数）在 JS 里会互相覆盖 → 生成按实参个数派发的包装函数
    disp = ["", "// ===== C++ 重载派发（按实参个数，等价于原库的重载解析）====="]
    for name, counts in overloads.items():
        calls = " | ".join("%d 参 → %s$%d" % (c, name, i + 1) for i, c in enumerate(counts))
        widest = max(counts)
        narrow = [i for i, c in enumerate(counts) if c != widest]
        disp.append("// %s: %s" % (name, calls))
        disp.append("function %s(...a) {" % name)
        disp.append("  if (a.length >= %d) return %s$%d(...a);" % (widest, name, counts.index(widest) + 1))
        for i in narrow:
            disp.append("  return %s$%d(...a);" % (name, i + 1))
        disp.append("}")
    dispatchers = "\n".join(disp)

    js = PRELUDE + "\n" + body + "\n" + dispatchers + "\n" + EPILOGUE
    OUT.write_text(js, encoding="utf-8")
    print("wrote", OUT)
    print("lines:", js.count("\n") + 1)
    print("idiv wraps:", stats["idiv"], " float divisions kept:", stats["keep"])
    for w in stats["warn"]:
        print("WARN:", w)
    leftovers = []
    for i, line in enumerate(body.splitlines(), 1):
        if re.search(r"(?<![A-Za-z_])(byte|uint8_t|uint16_t|unsigned long)(?![A-Za-z_])", line) or "->" in line:
            leftovers.append("%d: %s" % (i, line.strip()))
    print("leftover C++ syntax:", len(leftovers))
    for l in leftovers[:15]:
        print("  ", l)

    # ★ 2026-10-22 自动 bump index.html 里 roboeyes_port.js?v=N。
    #   以前每改一次库都要手动改这个版本号，忘了就会拿浏览器缓存里的旧 port 跑，
    #   表现为"新加的方法 is not a function"，很难一眼看出来。
    idx = OUT.parent / "index.html"
    if idx.exists():
        html = idx.read_text(encoding="utf-8")
        m = re.search(r"roboeyes_port\.js\?v=(\d+)", html)
        if m:
            ver = int(m.group(1)) + 1
            html = re.sub(r"roboeyes_port\.js\?v=\d+", "roboeyes_port.js?v=%d" % ver, html)
            idx.write_text(html, encoding="utf-8")
            print("bumped index.html port cache -> v=%d" % ver)


if __name__ == "__main__":
    sys.exit(main())
