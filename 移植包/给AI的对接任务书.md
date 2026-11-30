# 给 AI 的对接任务书：把 RoboEyes 眼睛装进「原生小智」

> 这份是给**原生小智**（78/xiaozhi-esp32，没有 RoboEyes 的固件）用的。
> 如果你拿到的是作者固件（`main/display/roboeyes_adapter.cc` 已存在），别做这套，直接换表情表。
>
> 本流程已在 `78/xiaozhi-esp32` 的 `main` 分支真实源码上核对过：
> `OledDisplay` 的私有成员就是 `panel_io_` / `panel_`，用的是 `lvgl_port_init` + `lvgl_port_add_disp`，
> 只有一个 `SetEmotion()`，128×64 与 128×32 各一套 `SetupUI_*`。

## ✅ 实测验证记录（2026-11-30）

> **本流程不改分区表。** 搬表情只往 app 里加代码（适配器 + 表情库），分区表保持小智原生那份就行
> （`partitions/v2/16m.csv`：`ota_0/ota_1` 各 4MB、`assets` 8MB）。实测 app 只用到 `0x26f650`，余量 38%。
> 本文附录里提到的 `model` 分区，只属于「顺带开唤醒词」这件**可选**的事，与表情功能无关，可以完全跳过。

| 项目 | 值 |
|---|---|
| 源码 | `78/xiaozhi-esp32` `main` 分支（tarball，`oled_display.cc` 与线上 MD5 一致） |
| 工具链 | ESP-IDF **6.1**，xtensa-esp-elf **15.2.0**，C++23 |
| 组件 | `lvgl/lvgl ~9.5.0`、`esp_lvgl_port ~2.9.2`、`78/xiaozhi-fonts ~2.0.0` |
| 板型 | `CONFIG_BOARD_TYPE_BREAD_COMPACT_WIFI=y`、`CONFIG_OLED_SSD1306_128X32=y` |
| 结果 | **`Project build complete.`** 0 error；`xiaozhi.bin` = **0x2708a0**（2559KB），分区余 38% |
| 编译产物 | `roboeyes_adapter.cc.obj` 965KB、`oled_display.cc.obj` 498KB，`libmain.a` 链接通过 |

这次实测额外暴露了 3 个「我们自己的固件能过、原生小智过不去」的问题，已写进第 2 步和排错表：
`-Werror=type-limits`、`set_source_files_properties ... not scriptable`、Windows 命令行超 32767 字符。

> 尚未验证：真机屏幕上的实际绘制效果（需要 SSD1306 128×64/128×32 的实物板子）。

**关于路径（先读这条）**

**关于路径（先读这条）**- 本文里所有 `main/...` 路径，都以**你的固件项目根目录**（含 `main/` 的那一层）为基准，
  和本移植包解压到 C 盘 / D 盘 / 桌面都无关，**不存在任何写死的绝对路径**。
- 「移植包」= 与本编辑器 `index.html` 同目录的那个文件夹。AI 拿不到它时：
  1. **优先从作者的公开仓库拉**（仓库：<https://github.com/cll543721618/sanjin-emoji-editor>）：
     `移植包/src/roboeyes_adapter.h`、`移植包/src/roboeyes_adapter.cc`、
     `移植包/third_party/roboeyes/src/FluxGarage_RoboEyes.h`、`.../LICENSE.txt`、`.../CMakeLists.txt`、`.../library.properties`
     （raw 直链把路径里的「移植包」按 URL 编码成 `%E7%A7%BB%E6%A4%8D%E5%8C%85` 即可）
     下载线路（按顺序尝试，均为实测可访问）：
     1. **Gitee 镜像（国内首选，无需加速器）**：`https://gitee.com/a-sword-strikes/sanjin-emoji-editor/raw/master/移植包/...`
        （会 302 到 `raw.giteeusercontent.com` 签名地址，注意跟随重定向）
     2. jsDelivr：`https://cdn.jsdelivr.net/gh/cll543721618/sanjin-emoji-editor@master/移植包/...`
     3. GitHub 官方：`https://raw.githubusercontent.com/cll543721618/sanjin-emoji-editor/master/移植包/...`
     4. 代理：`https://ghproxy.net/https://raw.githubusercontent.com/...`
     **最稳的仍是不联网**：作者提供的离线 zip 解压后本地使用，或由用户把 `src` / `third_party` 直接拖进对话。
  2. 拉不到（被墙/无网）再让人把 `移植包/src` 和 `移植包/third_party` 复制进项目的 `main/` 下。
- 不要凭记忆重写 `roboeyes_adapter.cc`（1900 行），一定用移植包里那份。

---

## 0. 先做三个判断（不符合就别动手）

| 判断 | 要求 | 不符合怎么办 |
|---|---|---|
| 屏 | **128×64 或 128×32 单色 OLED**（SSD1306 / SH1106） | 彩色 LCD（`lcd_display.cc`，如 ESP32-S3-BOX）**不支持**，先问用户 |
| 代码 | 有 `main/display/oled_display.cc/.h` 且含 `SetupUI_128x64` / `SetupUI_128x32` | 没有 → 不是同一个显示层，把 `main/display/` 文件清单列给用户 |
| 面板句柄 | 类里有 `esp_lcd_panel_io_handle_t` 和 `esp_lcd_panel_handle_t` 成员 | 没有 → 传两个 `nullptr`，退化成纯 LVGL 画布（能跑但慢，且会和 LVGL 争刷新） |

---

## 1. 原生表情现在是怎么做出来的

`main/display/oled_display.cc`：

```
OledDisplay::SetEmotion(name)
  → noto_emoji_get_utf8(name)            // 名字 → emoji 字形
  → 没有就 material_symbols_get_utf8()   // 退到 Material 图标
  → lv_label_set_text(emotion_label_, ...)
```

`emotion_label_` 在 128×64 布局里挂在 `content_left_` 下，**只占 32px 宽**。
所以原生表情 = 屏幕左边一个小图标。

我们的做法：让 `RoboEyesAdapter` **整屏接管面板**，变成一对会眨眼、会游走的眼睛。
代价是眼睛运行时 LVGL 是停的 → 顶栏图标、聊天字幕会看不见（面板被独占）。这是预期行为。

---

## 2. 六步移植

### 第 1 步 复制文件（路径一字不差）

```
<项目根>/main/third_party/roboeyes/src/FluxGarage_RoboEyes.h
<项目根>/main/third_party/roboeyes/CMakeLists.txt
<项目根>/main/third_party/roboeyes/library.properties
<项目根>/main/third_party/roboeyes/LICENSE.txt
<项目根>/main/display/roboeyes_adapter.h
<项目根>/main/display/roboeyes_adapter.cc
```

- 表情库是 **GPL-3.0-or-later**，`LICENSE.txt` 必须随项目一起分发；适配器是作者原创。
- 适配器只依赖 `lvgl / esp_lcd / esp_timer / freertos / esp_log`，`main` 组件本来就有，**不用加 REQUIRES**。

### 第 2 步 `main/CMakeLists.txt`：两处

原生小智用的是 `set(SOURCES ...)`（不是 `SRCS`）：

```cmake
            "display/oled_display.cc"
            "display/roboeyes_adapter.cc"      # ← 加这一行
```

**必须先放行告警**（原生小智整仓 `-Werror`，表情库头文件里的
`type-limits` 会被当错误 → 编译失败）。在 `set(INCLUDE_DIRS ...)` 之后加：

```cmake
# 必须包在 if 里：IDF 的 component 依赖扫描阶段会 include 本文件，
# 那时 set_source_files_properties 是不可脚本化命令，会报 "not scriptable"
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    set_source_files_properties("display/roboeyes_adapter.cc" PROPERTIES
        COMPILE_OPTIONS "-Wno-type-limits;-Wno-unused-variable;-Wno-sign-compare;-Wno-unused-but-set-variable")
endif()
```

`INCLUDE_DIRS` 里已经有 `"."`，`#include "roboeyes_adapter.h"` 和适配器内部的
`#include "third_party/roboeyes/src/FluxGarage_RoboEyes.h"` 都能找到，**不用再改**。

### 第 3 步 `main/display/display.h`：加两个虚函数

紧跟 `virtual bool SetEmotion(const char* emotion);` 之后：

```cpp
    // 眼睛动画模式（RoboEyes）：为 true 时由显示层整屏接管画面
    virtual void SetAnimatedEmotionMode(bool enable) { (void)enable; }
    virtual bool IsAnimatedEmotionMode() const { return false; }
```

### 第 4 步 `main/display/oled_display.h`

```cpp
#include <memory>
#include <string>

#include "roboeyes_adapter.h"
```

私有成员：

```cpp
    std::unique_ptr<RoboEyesAdapter> roboeyes_adapter_;
    bool animated_emotion_mode_ = false;
    std::string last_emotion_ = "neutral";
```

public 区：

```cpp
    virtual void SetAnimatedEmotionMode(bool enable) override;
    virtual bool IsAnimatedEmotionMode() const override { return animated_emotion_mode_; }
```

### 第 5 步 `main/display/oled_display.cc`：四处

**(a) 析构函数最开头**（必须在 `lv_obj_del(content_)` **之前**，眼睛画布挂在 `content_` 下面）

```cpp
OledDisplay::~OledDisplay() {
    if (roboeyes_adapter_ != nullptr) {
        roboeyes_adapter_->Pause();
        roboeyes_adapter_.reset();
    }
    if (content_ != nullptr) {
        lv_obj_del(content_);
    }
    ...
```

**(b) 【不要】在 `SetupUI()` 里自动开眼睛**

配网二维码、"去小智官网激活"的提示，都是在 `SetupUI()` 之后才画到 LVGL 上的。
眼睛一旦整屏接管就会把它们盖住 —— 真机实测：屏幕上看不到配网页面，设备永远配不上网。
`SetupUI()` 末尾只留一句注释提醒，**不要**调 `SetAnimatedEmotionMode(true)`。

**(c) 改由 `main/application.cc` 按设备状态控制**

在 `Application::HandleStateChangedEvent()` 里，取到 `display` / `led` 之后加：

```cpp
    // RoboEyes：只有正常对话状态才让眼睛整屏接管；其余状态交还 LVGL
    if (display != nullptr) {
        bool eyes_on = (new_state == kDeviceStateIdle || new_state == kDeviceStateListening ||
                        new_state == kDeviceStateSpeaking);
        display->SetAnimatedEmotionMode(eyes_on);
    }
```

| 状态 | 屏幕归谁 | 原因 |
|---|---|---|
| `kDeviceStateIdle` / `Listening` / `Speaking` | 眼睛 | 正常对话，脸就是眼睛 |
| `kDeviceStateStarting` / `WifiConfiguring` / `Activating` | LVGL | 要显示配网二维码、激活码 |
| `kDeviceStateConnecting` / `Notifying` / `Upgrading` / `FatalError` | LVGL | 要显示状态文字、进度、报错 |

**(d) 说话表情必须配一个 120ms 节拍器（否则一定失败）**

原生 `case kDeviceStateSpeaking:` 里只有 `SetStatus()`，不设表情——不加就是"说话时一直停在待命表情"。
但**只加 `SetEmotion("speaking")` 也不够**：服务端 `llm` 消息里带 `emotion`（如 `happy`），
会在说话途中把 `speaking` 顶掉，真机表现就是"说话时一直是开心脸、没有嘴巴"。

正确做法（与作者三个产品线的固件一致）：**120ms 一次，按"真的在放音"重设表情**。

```cpp
        case kDeviceStateSpeaking:
            display->SetStatus(Lang::Strings::SPEAKING);
            display->SetEmotion("speaking");   // 立即响应
```

`application.h`：

```cpp
    esp_timer_handle_t speech_viseme_timer_handle_ = nullptr;
    std::string speech_viseme_applied_;
    void UpdateSpeechViseme();
```

`Initialize()` 里（紧跟 clock timer 启动之后）：

```cpp
    esp_timer_create_args_t viseme_timer_args = {
        .callback = [](void* arg) -> void { static_cast<Application*>(arg)->UpdateSpeechViseme(); },
        .arg = this, .dispatch_method = ESP_TIMER_TASK,
        .name = "speech_viseme", .skip_unhandled_events = true };
    esp_timer_create(&viseme_timer_args, &speech_viseme_timer_handle_);
    esp_timer_start_periodic(speech_viseme_timer_handle_, 120000);   // 120ms
```

实现：

```cpp
void Application::UpdateSpeechViseme() {
    if (GetDeviceState() != kDeviceStateSpeaking) { speech_viseme_applied_.clear(); return; }
    const bool audible = !audio_service_.IsPlaybackIdle();   // 真在放音才算"在说"
    const std::string want = audible ? std::string("speaking") : std::string("neutral");
    if (want == speech_viseme_applied_) return;
    speech_viseme_applied_ = want;
    auto display = Board::GetInstance().GetDisplay();
    if (display == nullptr) return;
    Schedule([display, want]() { display->SetEmotion(want.c_str()); });
}
```

效果：说话时有嘴巴；思考中/句间停顿（没放音）自动收回；服务端 emotion 顶掉后 120ms 内拉回。

**另外给 `Display` 加 `SetTalking(bool)`**（供状态切换时立即生效，可选但推荐）：
`oled_display.cc` 里实现为 `talking_ = on;` 并在 `SetEmotion()` 的眼睛分支外按需重设一次。

**(c) `SetEmotion()` 开头分流**（原生 emoji 逻辑整体保留在后面当兜底）

```cpp
bool OledDisplay::SetEmotion(const char* emotion) {
    if (emotion != nullptr) {
        last_emotion_ = emotion;
    }
    if (animated_emotion_mode_ && roboeyes_adapter_ != nullptr) {
        DisplayLockGuard lock(this);
        roboeyes_adapter_->SetEmotion(emotion != nullptr ? emotion : "neutral");
        return true;
    }
    auto lvgl_theme = static_cast<LvglTheme*>(current_theme_);   // ← 原生逻辑从这里往下不变
    ...
```

**(d) 新增 `SetAnimatedEmotionMode()`**（放在 `SetTheme()` 前面）

```cpp
void OledDisplay::SetAnimatedEmotionMode(bool enable) {
    if (animated_emotion_mode_ == enable) {
        return;
    }

    DisplayLockGuard lock(this);

    if (enable) {
        // 直写面板前必须先停掉 LVGL 的刷新任务，否则两边同时写 I2C 会崩
        if (panel_ != nullptr) {
            lvgl_port_stop();
        }
        if (roboeyes_adapter_ == nullptr) {
            roboeyes_adapter_ = std::make_unique<RoboEyesAdapter>();
            lv_obj_t* parent = (content_left_ != nullptr) ? content_left_ : content_;
            if (!roboeyes_adapter_->Begin(parent, width(), height(), 30, panel_io_, panel_)) {
                ESP_LOGE(TAG, "Failed to initialize RoboEyesAdapter");
                roboeyes_adapter_.reset();
                if (panel_ != nullptr) {
                    lvgl_port_resume();
                }
                return;
            }
        } else {
            roboeyes_adapter_->Resume();
        }
        animated_emotion_mode_ = true;
        if (emotion_label_ != nullptr) {
            lv_obj_add_flag(emotion_label_, LV_OBJ_FLAG_HIDDEN);
        }
        roboeyes_adapter_->SetEmotion(last_emotion_.c_str());
    } else {
        if (roboeyes_adapter_ != nullptr) {
            roboeyes_adapter_->Pause();
        }
        animated_emotion_mode_ = false;
        if (panel_ != nullptr) {
            lvgl_port_resume();
        }
        if (emotion_label_ != nullptr) {
            lv_obj_remove_flag(emotion_label_, LV_OBJ_FLAG_HIDDEN);
        }
    }
}
```

### 第 6 步 编译前必须确认两个 Kconfig

`idf.py menuconfig` → **Xiaozhi Assistant**，或者直接改 `sdkconfig`：

| 开关 | 值 | 说明 |
|---|---|---|
| `CONFIG_OLED_SSD1306_128X64` | `=y`（同时 `# ...128X32 is not set`） | 表情是按 **128×64** 做的就用这个 |
| `CONFIG_OLED_SSD1306_128X32` | `=y`（同时关掉 128X64） | 表情是按 **128×32** 做的就用这个 |
| `CONFIG_OLED_SH1106_128X64` | `=y` | 板子是 SH1106 时选这个 |
| `CONFIG_LANGUAGE_ZH_CN` | `=y` | **必须**；同时 `# CONFIG_LANGUAGE_EN_US is not set` |

**选错屏幕的现象**：眼睛只占上半屏、只画出一部分、看着像没对齐。
**不改语言的现象**：配网提示、状态文字全是英文（原生小智默认 `LANGUAGE_EN_US`，国际版默认值）。

只改 sdkconfig 不需要 `idf.py fullclean`，直接 `idf.py build` 即可（增量）。

### 第 7 步 编译 + 上机

```powershell
idf.py set-target esp32s3        # 或你的目标芯片
idf.py menuconfig                # Xiaozhi Assistant → Board Type → bread-compact-wifi
                                 #                  → OLED Type → SSD1306 128*64
idf.py build                     # 必须 0 error
idf.py -p COMx flash monitor
```

**期望现象**：上电后整屏是一对眼睛（白色眼白 + 黑瞳孔），会自动眨眼、隔几秒游走；
顶栏图标和聊天字幕看不见 = 面板被眼睛独占，正常。
说「开心」「生气」等，眼睛表情跟着变（走我们的 22 个表情表）。

**退回原生 emoji**：`SetAnimatedEmotionMode(false)` → 内部 `Pause()` + `lvgl_port_resume()`，
原生 `emotion_label_` 重新显示。

---

## 3. 踩过的坑（照抄，别"优化"）

| 坑 | 后果 | 正确做法 |
|---|---|---|
| 屏幕选型与表情高度不一致（表情 128×64 却编成 128×32，或反过来） | 眼睛只占上半屏 / 只画一部分 / 像没对齐，容易误判成"移植失败" | 按第 6 步选 `CONFIG_OLED_SSD1306_128X64` 或 `128X32`，与表情包高度一致 |
| 语言没改（默认 `LANGUAGE_EN_US`） | 配网、状态提示全是英文，用户以为刷错固件 | `CONFIG_LANGUAGE_ZH_CN=y`，关掉 `LANGUAGE_EN_US` |
| 先 `Begin()` 后 `lvgl_port_stop()` | 两个任务同时写 I2C → Interrupt WDT / 死机重启 | 先 `lvgl_port_stop()` |
| 关闭时用固定 `delay()` 代替 `Pause()` 的等待 | 眼睛任务还在写一帧时 LVGL 就接管 → 画面撕裂 / 总线错乱 | 用 `Pause()`，它内部等 `drawing_` 落下 |
| 调用方同步再调 `Update()` | 两个任务同时写位图 → 卡死 | 眼睛自己的面板任务在画，别插手 |
| 重复 `SetAnimatedEmotionMode(true)` | 反复 stop/resume LVGL，闪烁甚至卡顿 | 内部靠 `animated_emotion_mode_` 判重，调用方不用愁 |
| 眼睛模式下还去刷 LVGL（时钟/歌词） | 画面被眼睛盖掉，或互相抢屏 | 面板已独占；要么关眼睛，要么别刷 |
| 在 `SetupUI()` 里开机就开眼睛 | **配网二维码 / 激活提示被盖住，用户永远配不上网**（真机实测踩过） | 眼睛由 `Application::HandleStateChangedEvent()` 按状态开关，见第 5 步 (b)(c) |
| `idle` 状态下弹通知（音量、提示文案）看不见 | 通知画进 LVGL 了，但面板正被眼睛直写 | 已知限制。要在 idle 时显示通知：先 `SetAnimatedEmotionMode(false)`，显示完再开回来 |

---

## 4. 编译期常见报错

| 报错 | 原因 | 处理 |
|---|---|---|
| `ninja: fatal: CreateProcess: The parameter is incorrect` | Windows 单条命令行超 32767 字符（xiaozhi 的 `project_elf_src` 塞了几百个 `-D` 版本宏） | `idf.py -DCMAKE_NINJA_FORCE_RESPONSE_FILE=ON build`，或把项目放到更短的路径（如 `E:\xz\`） |
| `set_source_files_properties command is not scriptable` | 第 2 步那段没包 `if(NOT CMAKE_BUILD_EARLY_EXPANSION)` | 按任务书里的写法包起来 |
| `lvgl_port_stop` was not declared | 没包含头文件 | `#include <esp_lvgl_port.h>`（原生 `oled_display.cc` 已包含） |
| `RoboEyes` / `AdafruitShim` 未定义 | 库文件没放对位置 | 检查 `main/third_party/roboeyes/src/FluxGarage_RoboEyes.h` 是否逐字节一致 |
| `undefined reference to RoboEyesAdapter::*` | 源码没加进 `SOURCES` | 第 2 步那一行 |
| `-Werror=type-limits` 在 adapter 上炸 | 表情库头文件的告警被 `-Werror` 提升 | 第 2 步的 `set_source_files_properties` |

---

## 5. 之后才是「换表情」

移植完成、看到眼睛之后，才用编辑器「🤖 复制给 AI 用」里那份 JSON 的 `cpp` 段，
替换 `roboeyes_adapter.cc` 里的 `kEyeStyles` / `kMoodStates` / `kMoodOffsets` /
`kMoodEyeBases` / `kMoodMouths`。要第 22 个「说话」表情，按 `_meta.extra_define` 那三处改。

---

## 附录：顺带把「你好小智」唤醒词打开（可选）

原生小智默认 `CONFIG_WAKE_WORD_DISABLED=y`（面包板省 flash），只能按键唤醒。S3 + PSRAM 的板子可以开 AFE 唤醒词：

```ini
# CONFIG_WAKE_WORD_DISABLED is not set
CONFIG_USE_AFE_WAKE_WORD=y
CONFIG_SR_WN_WN9S_NIHAOXIAOZHI=y       # esp-sr 的 "你好小智" 模型
```

### 还必须给它一个 `model` 分区（这一步最容易漏）

esp-sr 的 `MODEL_DATA_PATH` 是**二选一**：`MODEL_IN_FLASH`（默认）/ `MODEL_IN_SDCARD`。
**没有"把模型编进 app"这个选项**，所以模型只能放在名为 `model` 的分区里。
小智默认的 `partitions/v2/16m.csv` 里没有这个分区，于是运行时报：

```
E MODEL_LOADER: Can not find model in partition table
W AFE_CONFIG: wakenet model not found. please load wakenet model...
I Application: Startup wake word hint skipped (wake word running=0, error=0)
```

现象就是：唤醒词静默失效，只能按键。修法是把 `assets`（原 8MB，实际只用几百 KB）缩小，腾 2MB 给模型：

```csv
assets,   data, spiffs,  0x800000,  2M
model,    data, spiffs,  0xa00000,  2M
```

只要分区表里出现 `model`，esp-sr 的 CMake 会自动生成 `build/srmodels/srmodels.bin` 并挂到 `flash` 目标上
（见 `espressif__esp-sr/CMakeLists.txt` 的 `Add model partition and flash srmodels.bin` 段），
`idf.py flash` 会把它烧进 `model` 分区，不需要手动处理。

`sdkconfig` + 分区表都改了 → 会触发接近全量的重编（10~20 分钟），**不需要** fullclean。
注意 `assets` 的偏移没变（仍 `0x800000`），所以设备里原有 assets 不会失效。

## 6. 许可
- `FluxGarage_RoboEyes.h`：GPL-3.0-or-later，© 2024-2025 Dennis Hoelscher / FluxGarage，本项目做了修改（见文件头「修改声明」）。
- `roboeyes_adapter.*`、本编辑器：**三斤（SJ）** 原创 —— 昵称「每逢佳节瘦三斤」，抖音号 **373859925**（sj 系列小智固件与 OLED 表情编辑器作者）。
- 把 GPL 代码编进固件后，**整体固件受 GPL 约束**，可以开源分发，但不能闭源商用。
- 转发/二次开发请保留库文件头的「修改声明」与上面的作者信息（GPL v3 §5a 要求注明改动与日期）。
