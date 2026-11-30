# 移植包 · 怎么用（给粉丝）

> 这是「表情编辑器」的**配套零件**。作用：让你把编辑器里调好的表情，真的装进你的小智固件里。

## 情况 A：你用的是作者的固件（含 RoboEyes）

什么都不用做 —— 编辑器里点「🤖 复制给 AI 用」，粘给 AI 就行，它会直接替换表情表。

## 情况 B：你用的是原生小智 / 别人的固件

原生小智的表情是**预先画好的动画图片**（LVGL emoji 资源），
而编辑器里调的是**运行时绘制的矢量眼球**（RoboEyes），两套东西不一样。
所以要先把这套"眼睛引擎"装进你的项目，再换表情表。

### 三步

1. **把「移植包」整个文件夹解压/复制出来**（和编辑器放在一起就行，不用解压到项目里）；
2. 打开编辑器 → 点 **「🤖 复制给 AI 用」** → 它会自动附上「移植包在哪、复制到哪、怎么接」的完整说明；
3. 把复制到的内容**整段粘给你的 AI**（豆包 / DeepSeek / Copilot 都行），
   并按 AI 的要求，把下面这几个文件的内容贴给它（对话型 AI 读不到你硬盘）：

```
移植包/src/roboeyes_adapter.h
移植包/src/roboeyes_adapter.cc
移植包/third_party/roboeyes/src/FluxGarage_RoboEyes.h
移植包/third_party/roboeyes/LICENSE.txt
```

> 用 VS Code / Cursor 这类能读文件的 AI，直接说「读 E:\表情编辑器\移植包\给AI的对接任务书.md」更省事。

### 文件清单

| 文件 | 是什么 | 放哪 |
|---|---|---|
| `src/roboeyes_adapter.h` | 适配器头（作者原创，234 行） | `<项目>/main/display/` |
| `src/roboeyes_adapter.cc` | 适配器实现（作者原创，1938 行） | `<项目>/main/display/` |
| `third_party/roboeyes/src/FluxGarage_RoboEyes.h` | 表情库本体（4305 行，GPL-3.0） | `<项目>/main/third_party/roboeyes/src/` |
| `third_party/roboeyes/LICENSE.txt` | 上面那个库的许可证，**必须一起放** | `<项目>/main/third_party/roboeyes/` |
| `third_party/roboeyes/CMakeLists.txt` | 库的组件描述 | 同上 |
| `给AI的对接任务书.md` | 给 AI 看的完整步骤 | 不用放项目里 |

### 许可证要说清

`FluxGarage_RoboEyes.h` 是 **GPL-3.0-or-later**（FluxGarage RoboEyes v1.1.1）。
你可以免费使用、修改、分发，但：

- 分发时必须保留 `LICENSE.txt`；
- 你对外发布的固件（含二进制）同样受 GPL 约束 —— 需要提供对应源码。

`roboeyes_adapter.cc/.h` 是作者自己写的，跟库分开，不受 GPL 影响。

### 常见问题

**Q：我的屏不是 OLED，是彩屏 LCD 行不行？**
A：这套眼睛是按 128×64 **单色**屏画的（一个像素 1 bit）。彩屏要重新做像素映射，
先把 `main/boards/<你的板型>/` 的显示初始化代码发给 AI 或作者判断。

**Q：装完之后原来的 emoji 表情还有吗？**
A：没有。这套是"整套替换"——眼睛由代码实时画，不再播放 emoji 图片。

**Q：会不会很占空间？**
A：库 + 适配器一共约 **280 KB 源码**，编进固件后实测约 **+35~40 KB** flash。C3 那种小 flash 要先看分区余量。
