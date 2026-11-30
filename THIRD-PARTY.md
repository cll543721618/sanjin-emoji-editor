# 第三方组件与许可（THIRD-PARTY）

本仓库包含两部分：**作者原创代码** 和 **基于 GPL 第三方库的衍生作品**。公开发布前请看这一页。

---

## 1. FluxGarage RoboEyes（衍生作品，GPL-3.0-or-later）

| 项 | 内容 |
|---|---|
| 原名 | FluxGarage RoboEyes for OLED Displays **V 1.1.1** |
| 原作者 | Dennis Hoelscher（(C) 2024-2025，www.fluxgarage.com / youtube.com/@FluxGarage） |
| 原许可 | **GNU GPL v3.0-or-later**（全文见 [LICENSE](LICENSE) 与 `移植包/third_party/roboeyes/LICENSE.txt`） |
| 本仓库中的文件 | `移植包/third_party/roboeyes/src/FluxGarage_RoboEyes.h`（已修改）<br>`roboeyes_port.js`（由上述 C++ 机械转译成 JS，自动生成）<br>三个固件项目里的同名文件与本份**逐字节一致** |
| 修改者 | 三斤（SJ）—— 昵称「每逢佳节瘦三斤」，抖音号 **373859925**，sj 系列小智固件 / OLED 表情编辑器作者 |
| 修改时间 | 2026-10-21 起，持续至 2026-11-30 |

### 改了什么（对应 GPL v3 §5a 的"注明改动"）

- 新增第 22 个表情 **SPEAKING(21)**；屏蔽原库"每表情硬编码几何变形"
- 可组合眼型（矩形 / 椭圆 / 正圆 + 上下圆角 + 上下斜率）、眼球整体像素偏移
- 自由遮罩：上/下各一套，形状可换（三角 / 圆角矩形 / 无）+ 平移缩放 + 圆角
- 左/右眼完全分开编辑（眼型、遮罩、瞳孔、两点移动路径各自一套）
- 瞳孔手动微调 + 两点往返移动（含 A / B 点停顿）、瞳孔形状与宽高独立
- 独眼放大（只剩一只眼时按比例放大）
- 嘴巴（说话 / 唱歌 / 吃东西），支持挖空成圆环；心形眼、睡觉 Z 符号
- 尺寸脉动（整只眼忽大忽小，区别于眨眼）
- ESP-IDF 兼容的 Arduino 风格类型垫片、中文注释、按板级可调的默认值

> 上述改动**没有**移除原作者版权声明，且本文件继续以 GPL-3.0-or-later 授权。

---

## 2. 作者原创代码（可单独采用 MIT）

下面这些**不含** GPL 代码，作者保留著作权，可自行选择许可（建议 MIT，见 README）：
（作者：三斤（SJ）—— 昵称「每逢佳节瘦三斤」，抖音号 373859925）

- `index.html`（表情编辑器本体）
- `blogger_emotions.js`（作者调好的 22 套表情参数）
- `移植包/src/roboeyes_adapter.h` / `.cc`（RoboEyes → LVGL / esp_lcd 适配层）
  ⚠️ 注意：它 `#include` 了 GPL 的 `FluxGarage_RoboEyes.h`，**编进固件一起分发时整个固件受 GPL 约束**；
  单独看这份源码本身是作者原创。
- `build_preview.py` / `sync_project.py` / `打开编辑器.bat` / 各 Markdown 文档

---

## 3. 分发时你要满足的条件（GPL-3.0 摘要，非法律意见）

1. **保留**所有版权声明、`LICENSE`、本 `THIRD-PARTY.md`；
2. 你修改过的 GPL 文件要**注明"已修改"和日期**（已在 `FluxGarage_RoboEyes.h` 顶部写好）；
3. 分发**二进制固件**（含 RoboEyes）时，必须能让接收者拿到**对应源码**（GitHub 仓库链接即可）；
4. 不能用 GPL 代码做**闭源商业固件**：一旦对外发布含该库的固件，整体即受 GPL 约束。

> 换句话说：**你现在把编辑器 + 移植包开源到 GitHub，正好完全符合 GPL**；
> 但今后如果要卖"闭源固件"，就不能带这个库，得换成自己从零实现的眼睛引擎。
