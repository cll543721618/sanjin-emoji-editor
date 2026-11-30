/*
 * FluxGarage RoboEyes for OLED Displays V 1.1.1
 * 基于 Adafruit GFX 库的图形基元（如圆角矩形和三角形），在 OLED 屏幕上绘制流畅动画的机器人眼睛。
 *
 * Copyright (C) 2024-2025 Dennis Hoelscher
 * www.fluxgarage.com
 * www.youtube.com/@FluxGarage
 *
 *
 * 本程序为自由软件：您可以重新分发和/或修改它
 * 根据自由软件基金会发布的 GNU 通用公共许可证条款，
 * 无论是许可证的第 3 版，还是（按您的选择）任何后续版本。
 *
 * 本程序的分发希望它会有用，
 * 但没有任何担保；甚至没有适销性或特定用途适用性的
 * 默示担保。有关更多详细信息，请参阅 GNU 通用公共许可证。
 *
 * 您应该已经随本程序收到了一份 GNU 通用公共许可证副本。
 * 如果没有，请参见 <https://www.gnu.org/licenses/>。
 *
 * ---------------------------------------------------------------
 * 修改声明（GNU GPL v3 §5a：修改过的文件必须保留声明并注明改动与日期）
 *
 *   本文件基于 FluxGarage RoboEyes v1.1.1 修改而来，原作者 Dennis Hoelscher
 *   (C) 2024-2025, www.fluxgarage.com / www.youtube.com/@FluxGarage。
 *   修改者：三金（SJ）
 *           昵称「每逢佳节瘦三斤」  抖音号 373859925
 *           sj 系列小智固件与 OLED 表情编辑器作者
 *   修改时间：2026-10-21 起，持续至 2026-11-30
 *
 *   主要改动：
 *     · 新增第 22 个表情 SPEAKING(21)，并屏蔽原库"每表情硬编码几何变形"
 *     · 可组合眼型（矩形/椭圆/正圆 + 上下圆角 + 上下斜率）、眼球整体偏移
 *     · 自由遮罩：上下各一套，可换形状（三角/圆角矩形/无）+ 平移缩放 + 圆角
 *     · 左/右眼完全分开编辑（眼型、遮罩、瞳孔、移动路径各自一套）
 *     · 瞳孔手动微调、两点往返移动（含 A/B 停顿）、形状与宽高独立
 *     · 独眼放大（只剩一只眼时按比例放大，避免小眼球杵在中间）
 *     · 嘴巴（说话/唱歌/吃东西），支持挖空成圆环；心形眼、睡觉 Z 符号
 *     · 尺寸脉动（整只眼忽大忽小，区别于眨眼）
 *     · 与 ESP-IDF 兼容的 Arduino 风格类型垫片（byte 等）
 *     · 中文注释、按板级可调的默认值
 *
 *   本文件（含上述改动）仍按 GNU GPL v3.0-or-later 发布，
 *   完整许可证见同目录 LICENSE.txt 或 <https://www.gnu.org/licenses/>。
 * ---------------------------------------------------------------
 */

#ifndef _FLUXGARAGE_ROBOEYES_H
#define _FLUXGARAGE_ROBOEYES_H

// 兼容 ESP-IDF 的 Arduino 风格类型定义
#include <cstdint>
#include <cmath>
typedef uint8_t byte;

//*********************************************************************************************
//  全局常量定义
//*********************************************************************************************

// 显示颜色
uint8_t BGCOLOR = 0;   // 背景色和覆盖层颜色（单色屏用 0，灰度屏如 SSD1322 用 0x00）
uint8_t MAINCOLOR = 1; // 绘制颜色（单色屏用 1，灰度屏如 SSD1322 用 0x0F 表示最大亮度）

// 情绪模式
#define DEFAULT 0   // neutral‑默认平静
#define TIRED 1     // relaxed‑疲惫慵懒
#define ANGRY 2     // angry‑生气
#define HAPPY 3     // happy‑开心
#define SURPRISED 4 // surprised‑惊讶
#define SLEEPY 5    // sleepy‑犯困瞌睡
#define EVIL 6      // confident‑坏笑得意
#define LOVING 7    // loving‑爱慕花痴

#define LAUGHING 8     // laughing‑大笑
#define FUNNY 9        // funny‑搞笑
#define SAD 10         // sad‑难过忧伤
#define CRYING 11      // crying‑大哭
#define EMBARRASSED 12 // embarrassed‑害羞尴尬
#define SHOCKED 13     // shocked‑极度震惊
#define THINKING 14    // thinking‑思索思考
#define WINKING 15     // winking‑单眼眨眼调皮
#define COOL 16        // cool‑耍酷
#define DELICIOUS 17   // delicious‑馋嘴流口水
#define KISSY 18       // kissy‑飞吻
#define SILLY 19       // silly‑搞怪傻气吐舌
#define CONFUSED 20    // confused‑迷茫疑惑
#define SPEAKING 21    // speaking‑说话（库内不带任何硬编码变形，外观全靠上层表 + 嘴巴）

// 开关控制
#define ON 1  // 开启
#define OFF 0 // 关闭

// 预设位置选择
#define SHAPE_TRIANGLE 0  // 上眼皮/下眼皮遮罩：三角形
#define SHAPE_ROUNDRECT 1 // 上眼皮/下眼皮遮罩：圆角矩形

#define N 1  // 北，上方居中
#define NE 2 // 东北，右上
#define E 3  // 东，右中
#define SE 4 // 东南，右下
#define S 5  // 南，下方居中
#define SW 6 // 西南，左下
#define W 7  // 西，左中
#define NW 8 // 西北，左上
// 正中间请设置为 DEFAULT

//*********************************************************************************************
//  RoboEyes 模板类
//*********************************************************************************************
// 构造函数：接收一个有效的 Adafruit 显示对象的引用（例如 Adafruit_SSD1327）
// 示例: roboEyes<Adafruit_SSD1327> = eyes(display);
template <typename AdafruitDisplay>
class RoboEyes
{
private:
    // 注意：目前所有成员仍然是公开可访问的。请负责任地使用，不要搞乱东西 :)

public:
    //============================================================================
    //  1. 显示对象与屏幕设置
    //============================================================================

    // Adafruit 显示对象的引用
    AdafruitDisplay *display;

    // 屏幕尺寸和最大帧率
    int screenWidth = 128;      // OLED 显示宽度，单位像素
    int screenHeight = 64;      // OLED 显示高度，单位像素
    int frameInterval = 20;     // 帧间隔默认值，对应 50 帧/秒 (1000/50 = 20 毫秒)
    unsigned long fpsTimer = 0; // 用于帧率计时的定时器

    //============================================================================
    //  2. 情绪表情标志
    //============================================================================

    bool tired = 0;     // 疲惫
    bool angry = 0;     // 生气
    bool happy = 0;     // 开心
    bool curious = 0;   // 如果为 true，当眼睛看向左右时外眼角会变大
    bool surprised = 0; // 睁大眼睛（惊讶）
    bool sleepy = 0;    // 半闭眼睛（困倦）
    bool evil = 0;      // 眯眼+斜视（邪恶）
    bool loving = 0;    // 心形眼睛（爱慕）
    bool cyclops = 0;   // 如果为 true，只绘制一只眼睛（独眼模式）
    // ★ 2026-10-21 独眼放大：只剩一只眼时按比例放大，否则一个眼球小小地杵在屏幕中间很突兀
    byte cyclopsScalePct = 140; // 相对双眼时单眼尺寸的百分比（100 = 不放大）
    int cyclopsOffsetX = 0;     // 独眼整体水平微调（像素，眼球/遮罩/瞳孔一起走）
    int cyclopsOffsetY = 0;     // 独眼整体垂直微调（像素）
    int cyclopsBaseW = -1;      // 进入独眼前保存的原始尺寸（<0 表示尚未保存）
    int cyclopsBaseH = -1;

    // ★ 2026-10-22 屏蔽原库的"每表情硬编码几何变形"。
    //   原库对 thinking/silly/surprised/shocked/sleepy/embarrassed/loving/winking
    //   在 drawEyes() 里直接改宽高和坐标，会把上层（自定义表）设进来的尺寸整个盖掉：
    //   实测 setWidth(35,35)+setHeight(34,34) 之后，THINKING 右眼渲染成 21 高、
    //   SILLY 右眼 28x26、HAPPY 只剩 24 高 —— 上层怎么调都对不上。
    //   打开这个开关后只保留"叠加动画"（抖动/脉动/汗泪），几何完全由上层表决定。
    bool maskBuiltinFx = 0;

    // ★ 2026-10-22 眼球"基础形状"：原来只能是矩形（靠四角圆角+斜率变圆变方），
    //   现在可以直接选椭圆 / 正圆 / 三角 / 菱形。
    //   0=矩形(圆角) 1=椭圆 2=正圆 3=三角尖朝上 4=三角尖朝下 5=菱形
    byte eyeBaseShape = 0;
    byte eyeBaseShapeR = 0;

    // ★ 2026-10-22 眼球整体位置偏移（像素）。
    //   左眼用 eyeOffsetX/Y；eyeSplit 打开时右眼用 eyeOffsetXR/YR，否则跟着左眼一起走。
    //   用途："说话"这类要在屏幕下方留出嘴巴的位置，就把眼球整体往上挪几像素。
    int eyeOffsetX = 0;
    int eyeOffsetY = 0;
    int eyeOffsetXR = 0;
    int eyeOffsetYR = 0;

    // ★ 2026-10-22 嘴巴（说话/唱歌/吃东西）：完全独立于眼睛，位置相对屏幕中心。
    //   shape: 0=关 1=矩形 2=椭圆 3=上半圆(D形·弧朝上) 4=下半圆(弧朝下)
    //          5=三角尖朝上 6=三角尖朝下 7=正圆
    byte mouthShape = 0;
    byte mouthWidth = 40;
    byte mouthHeight = 16;
    int mouthOffsetX = 0;
    int mouthOffsetY = 20;
    byte mouthRadiusPct = 0;
    bool mouthPulse = 0;
    byte mouthPulseAmpPct = 25;
    int mouthPulsePeriodMs = 300;
    byte mouthPulseMode = 0;   // 0=宽高一起 1=只变高 2=只变宽

    // ★ 2026-10-22 嘴巴挖空：用背景色叠一个更小的形状，椭圆套椭圆 = 圆环
    byte mouthHoleShape = 0;    // 0=无 1=矩形 2=椭圆 3=上半圆 4=下半圆 5=三角尖上 6=三角尖下 7=正圆
    byte mouthHoleWidth = 0;
    byte mouthHoleHeight = 0;
    int mouthHoleX = 0;
    int mouthHoleY = 0;
    byte mouthHoleRadiusPct = 0;
    bool eyeL_open = 0; // 左眼是否打开
    bool eyeR_open = 0; // 右眼是否打开

    //---- 8~20 新增情绪标志 ----
    bool laughing = 0;    // 8: 大笑
    bool funny = 0;       // 9: 搞笑
    bool sad = 0;         // 10: 悲伤
    bool crying = 0;      // 11: 大哭
    bool embarrassed = 0; // 12: 尴尬害羞
    bool shocked = 0;     // 13: 震惊
    bool thinking = 0;    // 14: 思考
    bool winking = 0;     // 15: 眨眼调皮
    bool cool = 0;        // 16: 耍酷
    bool delicious = 0;   // 17: 馋嘴
    bool kissy = 0;       // 18: 飞吻
    bool silly = 0;       // 19: 搞怪
    bool confusedEmo = 0; // 20: 迷茫

    //============================================================================
    //  3. 左眼几何参数
    //============================================================================

    //---- 左眼尺寸 ----
    int eyeLwidthDefault = 36;               // 默认宽度
    int eyeLheightDefault = 36;              // 默认高度
    int eyeLwidthCurrent = eyeLwidthDefault; // 当前宽度（动画过渡用）
    int eyeLheightCurrent = 1;               // 当前高度（初始化为闭合状态）
    int eyeLwidthNext = eyeLwidthDefault;    // 目标宽度（动画过渡用）
    int eyeLheightNext = eyeLheightDefault;  // 目标高度（动画过渡用）
    int eyeLheightOffset = 0;                // 高度偏移量（好奇模式看向左右时外眼角变大用）

    //---- 左眼圆角半径 ----
    byte eyeLborderRadiusDefault = 8;                       // 默认圆角半径
    byte eyeLborderRadiusCurrent = eyeLborderRadiusDefault; // 当前圆角半径
    byte eyeLborderRadiusNext = eyeLborderRadiusDefault;    // 目标圆角半径

    //---- 左眼坐标 ----
    int eyeLxDefault; // 默认 X 坐标
    int eyeLyDefault; // 默认 Y 坐标
    int eyeLx;        // 当前 X 坐标
    int eyeLy;        // 当前 Y 坐标
    int eyeLxNext;    // 目标 X 坐标（动画过渡用）
    int eyeLyNext;    // 目标 Y 坐标（动画过渡用）

    //============================================================================
    //  4. 右眼几何参数
    //============================================================================

    //---- 右眼尺寸 ----
    int eyeRwidthDefault = eyeLwidthDefault;   // 默认宽度（与左眼相同）
    int eyeRheightDefault = eyeLheightDefault; // 默认高度（与左眼相同）
    int eyeRwidthCurrent = eyeRwidthDefault;   // 当前宽度（动画过渡用）
    int eyeRheightCurrent = 1;                 // 当前高度（初始化为闭合状态）
    int eyeRwidthNext = eyeRwidthDefault;      // 目标宽度（动画过渡用）
    int eyeRheightNext = eyeRheightDefault;    // 目标高度（动画过渡用）
    int eyeRheightOffset = 0;                  // 高度偏移量（好奇模式看向左右时外眼角变大用）

    //---- 右眼圆角半径 ----
    byte eyeRborderRadiusDefault = 8;                       // 默认圆角半径
    byte eyeRborderRadiusCurrent = eyeRborderRadiusDefault; // 当前圆角半径
    byte eyeRborderRadiusNext = eyeRborderRadiusDefault;    // 目标圆角半径

    //---- 右眼坐标 ----
    int eyeRxDefault; // 默认 X 坐标
    int eyeRyDefault; // 默认 Y 坐标
    int eyeRx;        // 当前 X 坐标
    int eyeRy;        // 当前 Y 坐标
    int eyeRxNext;    // 目标 X 坐标（动画过渡用）
    int eyeRyNext;    // 目标 Y 坐标（动画过渡用）

    //============================================================================
    //  5. 双眼共享参数
    //============================================================================

    //---- 眼皮参数 ----
    byte eyelidsHeightMax = eyeLheightDefault / 2;                  // 上眼皮最大高度（眼高的一半）
    byte eyelidsTiredHeight = 0;                                    // 疲惫眼皮当前高度
    byte eyelidsTiredHeightNext = eyelidsTiredHeight;               // 疲惫眼皮目标高度
    byte eyelidsAngryHeight = 0;                                    // 生气眼皮当前高度
    byte eyelidsAngryHeightNext = eyelidsAngryHeight;               // 生气眼皮目标高度
    byte eyelidsHappyBottomOffsetMax = (eyeLheightDefault / 2) + 3; // 开心下眼皮最大偏移量
    byte eyelidsHappyBottomOffset = 0;                              // 开心下眼皮当前偏移量
    byte eyelidsHappyBottomOffsetNext = 0;                          // 开心下眼皮目标偏移量

    //---- 表情特效参数 ----
    byte eyeSurprisedEnlargement = 0;     // 惊讶放大当前值
    byte eyeSurprisedEnlargementNext = 0; // 惊讶放大目标值
    byte eyeSleepyReduction = 0;          // 困倦缩小当前值
    byte eyeSleepyReductionNext = 0;      // 困倦缩小目标值
    byte eyeEvilSlant = 0;                // 邪恶斜视当前值
    byte eyeEvilSlantNext = 0;            // 邪恶斜视目标值
    byte eyelidsEvilHeight = 0;           // 邪恶遮罩眼皮当前高度
    byte eyelidsEvilHeightNext = 0;       // 邪恶遮罩眼皮目标高度
    byte eyeLovingOffset = 0;             // 爱慕心形当前偏移量
    byte eyeLovingOffsetNext = 0;         // 爱慕心形目标偏移量

    //---- 8~20 新增通用表情参数 ----
    byte eyeLidExtraHeight = 0; // 额外上眼皮遮罩高度
    byte eyeLidExtraHeightNext = 0;
    byte eyeLidExtraShape = SHAPE_TRIANGLE; // 上眼皮遮罩形状（SHAPE_TRIANGLE / SHAPE_ROUNDRECT）
    byte eyeLidExtraShapeNext = SHAPE_TRIANGLE;
    byte eyeLidExtraEyes = 3; // 上眼皮遮罩目标眼：3=双眼, 1=仅左眼, 2=仅右眼
    byte eyeLidExtraEyesNext = 3;
    byte eyeBottomLidExtra = 0; // 额外下眼皮遮罩高度
    byte eyeBottomLidExtraNext = 0;
    byte eyeBottomLidShape = SHAPE_ROUNDRECT; // 下眼皮遮罩形状（SHAPE_TRIANGLE / SHAPE_ROUNDRECT）
    byte eyeBottomLidShapeNext = SHAPE_ROUNDRECT;
    byte eyeBottomLidEyes = 3; // 下眼皮遮罩目标眼：3=双眼, 1=仅左眼, 2=仅右眼
    byte eyeBottomLidEyesNext = 3;
    byte eyePupilSizeMod = 0; // 瞳孔大小调节（0=正常 正=缩小）
    byte eyePupilSizeModNext = 0;
    int eyePupilOffX_L = 0; // 左眼瞳孔水平偏移
    int eyePupilOffX_LNext = 0;
    int eyePupilOffY_L = 0; // 左眼瞳孔垂直偏移
    int eyePupilOffY_LNext = 0;
    int eyePupilOffX_R = 0; // 右眼瞳孔水平偏移
    int eyePupilOffX_RNext = 0;
    int eyePupilOffY_R = 0; // 右眼瞳孔垂直偏移
    int eyePupilOffY_RNext = 0;

    //---- ★ 2026-10-21 瞳孔手动微调（默认 0/0 = 与改动前完全一致）----
    //  原库把瞳孔基础大小写死成 12、偏移只由各表情分支赋值，没法从外部调。
    //  这里全部用【相对眼睛】的百分比，并在绘制时把瞳孔钳制在眼球内部，
    //  保证：眼大瞳孔跟着大、瞳孔永远飘不出眼球。
    byte pupilSizePct = 0; // 瞳孔大小 = 眼睛短边 × pct%（0 = 用原库的 12px）
    int pupilOffXPct = 0;  // 附加水平偏移 = 眼宽 × pct%（±50 ≈ 半个眼宽）
    int pupilOffYPct = 0;  // 附加垂直偏移 = 眼高 × pct%

    //---- ★ 2026-10-21 可组合眼型（默认全 0 = 完全走原绘制路径，行为不变）----
    //  原库眼型只有"一个统一圆角"；这里把参考实现 caiyudog 的做法参数化：
    //  主体 = 上下不同圆角 + 上/下边缘斜率，眼皮遮罩可用三角/圆角，瞳孔可椭圆/方形。
    bool eyeShapeCustom = false;  // 总开关：false 时下面所有参数都不参与绘制
    byte eyeRadiusTopPct = 0;     // 上圆角 = 眼宽 × pct%（0 = 用统一圆角）
    byte eyeRadiusBottomPct = 0;  // 下圆角
    int eyeSlopeTopPct = 0;       // 上边缘斜率 = 眼宽 × pct%（正=右边更低；±40 内）
    int eyeSlopeBottomPct = 0;    // 下边缘斜率
    byte pupilWPct = 0;           // 瞳孔宽 = 眼宽 × pct%（0 = 用 pupilSizePct / 默认）
    byte pupilHPct = 0;           // 瞳孔高 = 眼高 × pct%
    byte pupilShape = 0;          // 0=圆角矩形 1=椭圆 2=方形 3=三角↑ 4=三角↓ 5=上半圆 6=下半圆 7=心形
    byte pupilRadiusPct = 0;      // 形状 0 时的圆角 = 瞳孔宽 × pct%（0 = 沿用原库）
    bool pupilSplit = true;       // false = 右瞳孔复用左瞳孔的像素尺寸、形状和偏移
    bool pupilPulse = false;      // 瞳孔自己的尺寸跳动（与眼球整体脉动独立）
    byte pupilPulseAmpPct = 25;   // 幅度 = 瞳孔 × pct%
    int pupilPulsePeriodMs = 900; // 周期 ms
    byte pupilPulseMode = 0;      // 0=宽高 1=只高 2=只宽
    // 瞳孔两点往返：A/B 是相对眼球中心的偏移（眼宽 / 眼高 %），到点可停顿
    bool pupilMoveEnabled = false;
    int pupilPathX1Pct = 0;
    int pupilPathY1Pct = 0;
    int pupilPathX2Pct = 0;
    int pupilPathY2Pct = 0;
    unsigned short pupilPathTravelMs = 600;  // 单程移动用时
    unsigned short pupilPathHoldAMs = 600;   // A 点停顿
    unsigned short pupilPathHoldBMs = 600;   // B 点停顿
    // 右眼用自己的两点（配合 eyeSplit + pupilSplit），左右眼各走各的
    bool pupilPathRSplit = false;
    int pupilPathRX1Pct = 0;
    int pupilPathRY1Pct = 0;
    int pupilPathRX2Pct = 0;
    int pupilPathRY2Pct = 0;
    unsigned short pupilPathRTravelMs = 600;
    unsigned short pupilPathRHoldAMs = 600;
    unsigned short pupilPathRHoldBMs = 600;
    int pathCalcX = 0;      // calcPupilPath() 的结果暂存
    int pathCalcY = 0;
    double pathCalcS = 0;
    // 同步模式（右瞳孔复用左瞳孔）下两眼共用的最终瞳孔尺寸：左眼算完存这里，右眼直接照抄
    int pupilSyncW = 0;
    int pupilSyncH = 0;
    //---- ★ 2026-10-21 自由遮罩（上/下各一套，可换形状 + 任意平移缩放）----
    //  原库的遮罩是"跟着表情写死的"：位置固定、只能靠表情内部常量微调。
    //  这里改成通用遮罩：形状(三角/矩形/椭圆) + 宽 + 高 + 中心X偏移 + 中心Y偏移，
    //  全部按眼睛尺寸的百分比算，所以眼大遮罩跟着大。
    //  mode：255 = 不接管（按表情自带）；0 = 屏蔽表情自带且不加；
    //        1 = 三角  2 = 矩形  3 = 椭圆（接管 = 表情自带的同类遮罩不再绘制）
    byte lidTopMode = 255;
    byte lidTopWPct = 100;   // 宽 = 眼宽 × pct%
    byte lidTopHPct = 0;     // 高 = 眼高 × pct%
    int lidTopDxPct = 0;     // 中心 X 偏移 = 眼宽 × pct%（正=向右）
    int lidTopDyPct = -50;   // 中心 Y 偏移 = 眼高 × pct%（-50 = 中心贴着眼顶）
    byte lidBottomMode = 255;
    byte lidBottomWPct = 100;
    byte lidBottomHPct = 0;
    int lidBottomDxPct = 0;
    int lidBottomDyPct = 50; // +50 = 中心贴着眼底
    // ★ 2026-10-21 遮罩圆角：原来矩形是死直角、三角是尖角，现在都能圆
    //   单位：占遮罩"短边"的百分比（0 = 直角；100 = 半圆/胶囊）
    byte lidTopRadiusPct = 0;
    byte lidBottomRadiusPct = 0;

    // ★ 2026-10-21 右眼单独一套遮罩：lidSplit=false 时左右共用上面那套；
    //   true 时右眼改用下面这套（做"一只眼这样、另一只眼那样"的不对称表情）
    bool lidSplit = false;
    byte lidTopModeR = 255;
    byte lidTopWPctR = 100;
    byte lidTopHPctR = 0;
    int lidTopDxPctR = 0;
    int lidTopDyPctR = -50;
    byte lidBottomModeR = 255;
    byte lidBottomWPctR = 100;
    byte lidBottomHPctR = 0;
    int lidBottomDxPctR = 0;
    int lidBottomDyPctR = 50;
    byte lidTopRadiusPctR = 0;
    byte lidBottomRadiusPctR = 0;
    int roundCornerX = 0;   // cornerCenter() 的输出（避免返回结构体/数组，转译器不支持）
    int roundCornerY = 0;

    // ★ 2026-10-21 眼球本体也支持左右分开编辑（眼型 + 心形）；瞳孔由 pupilSplit 独立控制
    //   eyeSplit=false 时右眼完全用左边那套（默认，外观不变）；
    //   true 时右眼改用下面这套 R 参数，可以做出真正不对称的一对眼睛。
    bool eyeSplit = false;
    byte eyeRadiusTopPctR = 0;     // 右眼上圆角
    byte eyeRadiusBottomPctR = 0;  // 右眼下圆角
    int eyeSlopeTopPctR = 0;       // 右眼上斜率
    int eyeSlopeBottomPctR = 0;    // 右眼下斜率
    bool heartEyesR = false;       // 右眼是否画成心形
    byte heartLobePctR = 25;
    byte heartGapPctR = 25;
    byte heartLobeYPctR = 25;
    byte heartTipPctR = 50;
    byte pupilSizePctR = 0;        // 右眼瞳孔大小（0 = 用左边那套）
    signed char pupilOffXPctR = 0; // 右眼瞳孔偏移（眼宽 %）
    signed char pupilOffYPctR = 0; // 右眼瞳孔偏移（眼高 %）
    byte pupilShapeR = 0;          // 右眼瞳孔形状
    byte pupilWPctR = 0;
    byte pupilHPctR = 0;
    byte pupilRadiusPctR = 0;

    //---- ★ 2026-10-21 心形眼 / 睡觉 Z ----
    bool heartEyes = false;       // true = 眼球主体画成心形（爱慕/飞吻）
    byte heartLobePct = 25;       // 瓣半径 = 眼宽 × pct%
    byte heartGapPct = 25;        // 瓣中心到眼中心距离 = 眼宽 × pct%（= 瓣半径时两瓣相切）
    byte heartLobeYPct = 25;      // 瓣中心上移 = 眼高 × pct%
    byte heartTipPct = 50;        // 尖端下移 = 眼高 × pct%
    bool sleepMarks = true;       // SLEEPY 表情时飘出 3 个 Z（可关）
    bool lovingDeco = false;      // LOVING 时眼睛上方那个小爱心装饰（默认关：太小只剩几个点）

    //---- ★ 2026-10-21 尺寸脉动（"眼球跳动/呼吸"：不是眨眼，是整只眼忽大忽小）----
    //  参考 caiyudog 的 EyeVariation：用三角波让眼高/眼宽周期变化，中心保持不动。
    bool sizePulse = false;        // 总开关
    byte sizePulseAmpPct = 20;     // 幅度 = 眼高 × pct%（相对基准尺寸上下各一半）
    int sizePulsePeriodMs = 1200;  // 一个完整来回的周期
    byte sizePulseMode = 0;        // 0=宽高一起 1=只变高（上下呼吸） 2=只变宽

    //---- 双眼间距 ----
    int spaceBetweenDefault = 10;                  // 默认双眼间距
    int spaceBetweenCurrent = spaceBetweenDefault; // 当前双眼间距（动画过渡用）
    int spaceBetweenNext = 10;                     // 目标双眼间距

    //============================================================================
    //  6. 宏观动画参数
    //============================================================================

    //---- 水平抖动/颤抖动画 ----
    bool hFlicker = 0;          // 是否开启水平抖动
    bool hFlickerAlternate = 0; // 水平抖动方向交替标志
    byte hFlickerAmplitude = 2; // 水平抖动幅度（像素）

    //---- 垂直抖动/颤抖动画 ----
    bool vFlicker = 0;           // 是否开启垂直抖动
    bool vFlickerAlternate = 0;  // 垂直抖动方向交替标志
    byte vFlickerAmplitude = 10; // 垂直抖动幅度（像素）

    //---- 自动眨眼动画 ----
    bool autoblinker = 0;           // 激活自动眨眼
    int blinkInterval = 1;          // 眨眼基本间隔（整秒数）
    int blinkIntervalVariation = 4; // 眨眼间隔变化范围（整秒数），会在给定范围内生成随机数加到基本间隔上，设为 0 则无变化
    unsigned long blinktimer = 0;   // 用于控制眨眼时机的定时器

    //---- 空闲模式动画 ----
    bool idle = 0;                        // 是否开启空闲模式
    int idleInterval = 1;                 // 眼睛重新定位的基本间隔（整秒数）
    int idleIntervalVariation = 3;        // 间隔变化范围（整秒数），会在给定范围内生成随机数加到基本间隔上，设为 0 则无变化
    unsigned long idleAnimationTimer = 0; // 用于控制眼睛重定位时机的定时器

    //---- 困惑动画 ----
    bool confused = 0;                        // 是否触发困惑动画
    unsigned long confusedAnimationTimer = 0; // 困惑动画定时器
    int confusedAnimationDuration = 500;      // 困惑动画持续时间（毫秒）
    bool confusedToggle = 1;                  // 困惑动画触发开关

    //---- 大笑动画 ----
    bool laugh = 0;                        // 是否触发大笑动画
    unsigned long laughAnimationTimer = 0; // 大笑动画定时器
    int laughAnimationDuration = 500;      // 大笑动画持续时间（毫秒）
    bool laughToggle = 1;                  // 大笑动画触发开关

    //============================================================================
    //  7. 汗珠参数
    //============================================================================

    bool sweat = 0;             // 是否显示汗珠
    byte sweatBorderradius = 3; // 汗珠圆角半径

    // 汗滴 1
    int sweat1XPosInitial = 2; // 初始 X 位置
    int sweat1XPos;            // 当前 X 位置
    float sweat1YPos = 2;      // 当前 Y 位置（浮点，支持平滑运动）
    int sweat1YPosMax;         // 最大 Y 位置（垂直运动终点）
    float sweat1Height = 2;    // 当前高度（浮点，支持平滑缩放）
    float sweat1Width = 1;     // 当前宽度（浮点，支持平滑缩放）

    // 汗滴 2
    int sweat2XPosInitial = 2;
    int sweat2XPos;
    float sweat2YPos = 2;
    int sweat2YPosMax;
    float sweat2Height = 2;
    float sweat2Width = 1;

    // 汗滴 3
    int sweat3XPosInitial = 2;
    int sweat3XPos;
    float sweat3YPos = 2;
    int sweat3YPosMax;
    float sweat3Height = 2;
    float sweat3Width = 1;

    //============================================================================
    //  7b. 泪滴参数
    //============================================================================

    bool tear = 0;              // 是否显示泪滴
    byte tearBorderradius = 3;  // 泪滴圆角半径

    // 左眼泪滴（跟随左眼：X 每帧按眼球位置重算，Y = 眼球底边 + 下落偏移）
    float tearL_X = 0;          // 左眼泪滴 X 位置（由 drawEyes 根据左眼位置算）
    float tearL_Y = 0;          // 左眼泪滴当前 Y 位置
    int tearL_YMax;             // 左眼泪滴最大 Y 位置（绝对坐标）
    float tearL_StartY = 0;     // 左眼泪滴起始 Y 位置（落下的起点）
    float tearL_Height = 2;     // 左眼泪滴高度
    float tearL_Width = 1;      // 左眼泪滴宽度
    float tearL_Fall = -1;      // 下落到眼球底边以下的像素数（-1 = 需要重新生成）
    float tearL_FallMax = 0;    // 本次下落的最大偏移

    // 右眼泪滴（跟随右眼，语义同上）
    float tearR_X = 0;          // 右眼泪滴 X 位置（由 drawEyes 根据右眼位置算）
    float tearR_Y = 0;          // 右眼泪滴当前 Y 位置
    int tearR_YMax;             // 右眼泪滴最大 Y 位置（绝对坐标）
    float tearR_StartY = 0;     // 右眼泪滴起始 Y 位置（落下的起点）
    float tearR_Height = 2;     // 右眼泪滴高度
    float tearR_Width = 1;      // 右眼泪滴宽度
    float tearR_Fall = -1;      // 下落到眼球底边以下的像素数（-1 = 需要重新生成）
    float tearR_FallMax = 0;    // 本次下落的最大偏移

    //============================================================================
    //  8. 构造函数与通用方法
    //============================================================================

    /**
     * @brief 构造函数：初始化 RoboEyes 实例
     * @param disp 引用到 Adafruit 显示对象
     */
    RoboEyes(AdafruitDisplay &disp)
    {
        display = &disp;                                                                                  // 保存显示对象指针
        screenWidth = 128;                                                                                // 初始化屏幕宽度为 128 像素
        screenHeight = 64;                                                                                // 初始化屏幕高度为 64 像素
        frameInterval = 20;                                                                               // 帧间隔 20 毫秒（50 帧/秒）
        fpsTimer = 0;                                                                                     // 帧率计时器归零
        tired = 0;                                                                                        // 初始化表情状态：非疲惫
        angry = 0;                                                                                        // 非生气
        happy = 0;                                                                                        // 非开心
        curious = 0;                                                                                      // 非好奇
        surprised = 0;                                                                                    // 非惊讶
        sleepy = 0;                                                                                       // 非困倦
        evil = 0;                                                                                         // 非邪恶
        loving = 0;                                                                                       // 非爱慕
        laughing = 0;                                                                                     // 非大笑
        funny = 0;                                                                                        // 非搞笑
        sad = 0;                                                                                          // 非悲伤
        crying = 0;                                                                                       // 非大哭
        embarrassed = 0;                                                                                  // 非尴尬
        shocked = 0;                                                                                      // 非震惊
        thinking = 0;                                                                                     // 非思考
        winking = 0;                                                                                      // 非眨眼
        cool = 0;                                                                                         // 非耍酷
        delicious = 0;                                                                                    // 非馋嘴
        kissy = 0;                                                                                        // 非飞吻
        silly = 0;                                                                                        // 非搞怪
        confusedEmo = 0;                                                                                  // 非迷茫
        cyclops = 0;                                                                                      // 非独眼模式
        eyeL_open = 0;                                                                                    // 左眼初始为闭合
        eyeR_open = 0;                                                                                    // 右眼初始为闭合
        eyeLwidthDefault = 36;                                                                            // 左眼默认宽度 36
        eyeLheightDefault = 36;                                                                           // 左眼默认高度 36
        eyeLwidthCurrent = 36;                                                                            // 左眼当前宽度 36
        eyeLheightCurrent = 1;                                                                            // 左眼当前高度为 1（闭合状态）
        eyeLwidthNext = 36;                                                                               // 左眼目标宽度 36
        eyeLheightNext = 36;                                                                              // 左眼目标高度 36
        eyeLheightOffset = 0;                                                                             // 左眼高度偏移归零
        eyeLborderRadiusDefault = 8;                                                                      // 左眼默认圆角半径 8
        eyeLborderRadiusCurrent = 8;                                                                      // 左眼当前圆角半径 8
        eyeLborderRadiusNext = 8;                                                                         // 左眼目标圆角半径 8
        eyeRwidthDefault = 36;                                                                            // 右眼默认宽度 36
        eyeRheightDefault = 36;                                                                           // 右眼默认高度 36
        eyeRwidthCurrent = 36;                                                                            // 右眼当前宽度 36
        eyeRheightCurrent = 1;                                                                            // 右眼当前高度为 1（闭合状态）
        eyeRwidthNext = 36;                                                                               // 右眼目标宽度 36
        eyeRheightNext = 36;                                                                              // 右眼目标高度 36
        eyeRheightOffset = 0;                                                                             // 右眼高度偏移归零
        eyeRborderRadiusDefault = 8;                                                                      // 右眼默认圆角半径 8
        eyeRborderRadiusCurrent = 8;                                                                      // 右眼当前圆角半径 8
        eyeRborderRadiusNext = 8;                                                                         // 右眼目标圆角半径 8
        spaceBetweenDefault = 10;                                                                         // 默认双眼间距 10
        spaceBetweenCurrent = 10;                                                                         // 当前双眼间距 10
        eyeLxDefault = ((screenWidth) - (eyeLwidthDefault + spaceBetweenDefault + eyeRwidthDefault)) / 2; // 左眼默认 X：居中
        eyeLyDefault = ((screenHeight - eyeLheightDefault) / 2);                                          // 左眼默认 Y：垂直居中
        eyeLx = eyeLxDefault;                                                                             // 左眼当前 X 设为默认
        eyeLy = eyeLyDefault;                                                                             // 左眼当前 Y 设为默认
        eyeLxNext = eyeLxDefault;                                                                         // 左眼目标 X 设为默认
        eyeLyNext = eyeLyDefault;                                                                         // 左眼目标 Y 设为默认
        eyeRxDefault = eyeLx + eyeLwidthCurrent + spaceBetweenDefault;                                    // 右眼默认 X：左眼 X + 左眼宽 + 间距
        eyeRyDefault = eyeLy + (eyeLheightDefault - eyeRheightDefault) / 2;                                // 右眼按自己的高度对齐左眼的中心线
        eyeRx = eyeRxDefault;                                                                             // 右眼当前 X 设为默认
        eyeRy = eyeRyDefault;                                                                             // 右眼当前 Y 设为默认
        eyeRxNext = eyeRxDefault;                                                                         // 右眼目标 X 设为默认
        eyeRyNext = eyeRyDefault;                                                                         // 右眼目标 Y 设为默认
        eyelidsHeightMax = 18;                                                                            // 上眼皮最大高度 18
        eyelidsTiredHeight = 0;                                                                           // 疲惫眼皮高度归零
        eyelidsTiredHeightNext = 0;                                                                       // 疲惫眼皮目标高度归零
        eyelidsAngryHeight = 0;                                                                           // 生气眼皮高度归零
        eyelidsAngryHeightNext = 0;                                                                       // 生气眼皮目标高度归零
        eyelidsHappyBottomOffsetMax = 21;                                                                 // 开心下眼皮最大偏移 21
        eyelidsHappyBottomOffset = 0;                                                                     // 开心下眼皮当前偏移归零
        eyelidsHappyBottomOffsetNext = 0;                                                                 // 开心下眼皮目标偏移归零
        eyeSurprisedEnlargement = 0;                                                                      // 惊讶放大值归零
        eyeSurprisedEnlargementNext = 0;                                                                  // 惊讶放大目标值归零
        eyeSleepyReduction = 0;                                                                           // 困倦缩小值归零
        eyeSleepyReductionNext = 0;                                                                       // 困倦缩小目标值归零
        eyeEvilSlant = 0;                                                                                 // 邪恶斜视值归零
        eyeEvilSlantNext = 0;                                                                             // 邪恶斜视目标值归零
        eyelidsEvilHeight = 0;                                                                            // 邪恶遮罩眼皮高度归零
        eyelidsEvilHeightNext = 0;                                                                        // 邪恶遮罩眼皮目标高度归零
        eyeLovingOffset = 0;                                                                              // 爱慕心形偏移归零
        eyeLovingOffsetNext = 0;                                                                          // 爱慕心形目标偏移归零
        eyeLidExtraHeight = 0;                                                                            // 额外上眼皮归零
        eyeLidExtraHeightNext = 0;
        eyeLidExtraShape = SHAPE_TRIANGLE; // 上眼皮默认三角形
        eyeLidExtraShapeNext = SHAPE_TRIANGLE;
        eyeLidExtraEyes = 3; // 上眼皮默认双眼
        eyeLidExtraEyesNext = 3;
        eyeBottomLidExtra = 0; // 额外下眼皮归零
        eyeBottomLidExtraNext = 0;
        eyeBottomLidShape = SHAPE_ROUNDRECT; // 下眼皮默认圆角矩形
        eyeBottomLidShapeNext = SHAPE_ROUNDRECT;
        eyeBottomLidEyes = 3; // 下眼皮默认双眼
        eyeBottomLidEyesNext = 3;
        eyePupilSizeMod = 0; // 瞳孔尺寸调节归零
        eyePupilSizeModNext = 0;
        eyePupilOffX_L = 0; // 左瞳孔偏移归零
        eyePupilOffX_LNext = 0;
        eyePupilOffY_L = 0;
        eyePupilOffY_LNext = 0;
        eyePupilOffX_R = 0; // 右瞳孔偏移归零
        eyePupilOffX_RNext = 0;
        eyePupilOffY_R = 0;
        eyePupilOffY_RNext = 0;
        spaceBetweenNext = 10;           // 目标双眼间距 10
        hFlicker = 0;                    // 水平抖动关闭
        hFlickerAlternate = 0;           // 水平抖动交替标志归零
        hFlickerAmplitude = 2;           // 水平抖动幅度 2
        vFlicker = 0;                    // 垂直抖动关闭
        vFlickerAlternate = 0;           // 垂直抖动交替标志归零
        vFlickerAmplitude = 10;          // 垂直抖动幅度 10
        autoblinker = 0;                 // 自动眨眼关闭
        blinkInterval = 1;               // 眨眼基本间隔 1 秒
        blinkIntervalVariation = 4;      // 眨眼间隔变化范围 4 秒
        blinktimer = 0;                  // 眨眼定时器归零
        idle = 0;                        // 空闲模式关闭
        idleInterval = 1;                // 空闲移动基本间隔 1 秒
        idleIntervalVariation = 3;       // 空闲移动间隔变化范围 3 秒
        idleAnimationTimer = 0;          // 空闲动画定时器归零
        confused = 0;                    // 困惑动画未触发
        confusedAnimationTimer = 0;      // 困惑动画定时器归零
        confusedAnimationDuration = 500; // 困惑动画持续 500 毫秒
        confusedToggle = 1;              // 困惑动画触发开关复位
        laugh = 0;                       // 大笑动画未触发
        laughAnimationTimer = 0;         // 大笑动画定时器归零
        laughAnimationDuration = 500;    // 大笑动画持续 500 毫秒
        laughToggle = 1;                 // 大笑动画触发开关复位
        sweat = 0;                       // 汗珠关闭
        sweatBorderradius = 3;           // 汗珠圆角半径 3
        sweat1XPosInitial = 2;           // 汗滴 1 初始 X 位置 2
        sweat1XPos = 2;                  // 汗滴 1 当前 X 位置 2
        sweat1YPos = 2;                  // 汗滴 1 当前 Y 位置 2
        sweat1YPosMax = 0;               // 汗滴 1 最大 Y 位置 0
        sweat1Height = 2;                // 汗滴 1 高度 2
        sweat1Width = 1;                 // 汗滴 1 宽度 1
        sweat2XPosInitial = 2;           // 汗滴 2 初始 X 位置 2
        sweat2XPos = 2;                  // 汗滴 2 当前 X 位置 2
        sweat2YPos = 2;                  // 汗滴 2 当前 Y 位置 2
        sweat2YPosMax = 0;               // 汗滴 2 最大 Y 位置 0
        sweat2Height = 2;                // 汗滴 2 高度 2
        sweat2Width = 1;                 // 汗滴 2 宽度 1
        sweat3XPosInitial = 2;           // 汗滴 3 初始 X 位置 2
        sweat3XPos = 2;                  // 汗滴 3 当前 X 位置 2
        sweat3YPos = 2;                  // 汗滴 3 当前 Y 位置 2
        sweat3YPosMax = 0;               // 汗滴 3 最大 Y 位置 0
        sweat3Height = 2;                // 汗滴 3 高度 2
        sweat3Width = 1;                 // 汗滴 3 宽度 1
        tear = 0;                        // 泪滴关闭
        tearBorderradius = 3;            // 泪滴圆角半径 3
        tearL_X = 0;                     // 左眼泪滴 X 归零（由 drawEyes 计算）
        tearL_Y = 0;                     // 左眼泪滴 Y 归零
        tearL_YMax = 0;                  // 左眼泪滴最大 Y 归零
        tearL_Height = 2;                // 左眼泪滴高度 2
        tearL_Width = 1;                 // 左眼泪滴宽度 1
        tearR_X = 0;                     // 右眼泪滴 X 归零（由 drawEyes 计算）
        tearR_Y = 0;                     // 右眼泪滴 Y 归零
        tearR_YMax = 0;                  // 右眼泪滴最大 Y 归零
        tearR_Height = 2;                // 右眼泪滴高度 2
        tearR_Width = 1;                 // 右眼泪滴宽度 1
    };

    /**
     * @brief 启动 RoboEyes，设置屏幕尺寸和目标帧率
     * @param width  屏幕宽度（像素）
     * @param height 屏幕高度（像素）
     * @param frameRate 目标帧率（帧/秒）
     */
    void begin(int width, int height, byte frameRate)
    {
        screenWidth = width;     // 设置 OLED 屏幕宽度
        screenHeight = height;   // 设置 OLED 屏幕高度
        display->clearDisplay(); // 清空显示缓冲区
        display->display();      // 显示空白屏幕
        eyeLheightCurrent = 1;   // 初始化为闭眼状态
        eyeRheightCurrent = 1;   // 初始化为闭眼状态
        setFramerate(frameRate); // 根据指定的帧率计算帧间隔
    }

    /**
     * @brief 更新函数：限制绘图在目标帧率下执行
     * 应在主循环中每帧调用一次
     */
    void update()
    {
        // 限制绘图更新不超过设定的最大帧率
        if (millis() - fpsTimer >= frameInterval)
        {
            drawEyes();          // 执行实际的绘制
            fpsTimer = millis(); // 刷新帧计时器
        }
    }

    //============================================================================
    //  9. 设置方法 (Setters)
    //============================================================================

    /**
     * @brief 根据帧率计算帧间隔
     * @param fps 目标帧率（帧/秒）
     */
    void setFramerate(byte fps)
    {
        frameInterval = 1000 / fps; // 帧间隔（毫秒）= 1000 / 帧率
    }

    /**
     * @brief 设置显示颜色
     * @param background 背景色和覆盖层颜色（单色屏用 0，SSD1322 灰度屏用 0x00）
     * @param main 绘制颜色（单色屏用 1，SSD1322 灰度屏用 0x0F 表示最大亮度）
     */
    void setDisplayColors(uint8_t background, uint8_t main)
    {
        BGCOLOR = background; // 背景色和覆盖层
        MAINCOLOR = main;     // 绘制颜色
    }

    /**
     * @brief 设置左眼和右眼的宽度
     * @param leftEye  左眼宽度
     * @param rightEye 右眼宽度
     */
    void setWidth(byte leftEye, byte rightEye)
    {
        eyeLwidthNext = leftEye;     // 左眼目标宽度
        eyeRwidthNext = rightEye;    // 右眼目标宽度
        eyeLwidthDefault = leftEye;  // 左眼默认宽度
        eyeRwidthDefault = rightEye; // 右眼默认宽度
        cyclopsBaseW = -1;           // 改了原始宽度 → 独眼放大的基准要重新采样
    }

    /**
     * @brief 设置左眼和右眼的高度
     * @param leftEye  左眼高度
     * @param rightEye 右眼高度
     */
    void setHeight(byte leftEye, byte rightEye)
    {
        eyeLheightNext = leftEye;     // 左眼目标高度
        eyeRheightNext = rightEye;    // 右眼目标高度
        eyeLheightDefault = leftEye;  // 左眼默认高度
        eyeRheightDefault = rightEye; // 右眼默认高度
        cyclopsBaseH = -1;            // 改了原始高度 → 独眼放大的基准要重新采样
        // ★ 2026-10-21 高度变了要重新垂直居中：
        //   原来只改高度不改 Y，矮的那只调高后底边不动、中心往下跑，两只眼就不在同一条中心轴上了。
        if (screenHeight > 8)
        {
            eyeLyDefault = (screenHeight - eyeLheightDefault) / 2;
            eyeLy = eyeLyDefault;
            eyeLyNext = eyeLyDefault;
            eyeRyDefault = eyeLyDefault + (eyeLheightDefault - eyeRheightDefault) / 2;
            eyeRy = eyeRyDefault;
            eyeRyNext = eyeRyDefault;
        }
    }

    /**
     * @brief 设置左眼和右眼的圆角半径
     * @param leftEye  左眼圆角半径
     * @param rightEye 右眼圆角半径
     */
    void setBorderradius(byte leftEye, byte rightEye)
    {
        eyeLborderRadiusNext = leftEye;     // 左眼目标圆角半径
        eyeRborderRadiusNext = rightEye;    // 右眼目标圆角半径
        eyeLborderRadiusDefault = leftEye;  // 左眼默认圆角半径
        eyeRborderRadiusDefault = rightEye; // 右眼默认圆角半径
    }

    /**
     * @brief 设置双眼间距（可以为负值使眼睛重叠）
     * @param space 间距值（像素）
     */
    void setSpacebetween(int space)
    {
        spaceBetweenNext = space;    // 目标间距
        spaceBetweenDefault = space; // 默认间距
    }

    /**
     * @brief 设置情绪表情模式
     * @param mood 情绪类型，使用预定义的宏常量：
     *             DEFAULT=默认, TIRED=疲惫, ANGRY=生气, HAPPY=开心,
     *             SURPRISED=惊讶, SLEEPY=困倦, EVIL=邪恶, LOVING=爱慕,
     *             LAUGHING=大笑, FUNNY=搞笑, SAD=悲伤, CRYING=大哭,
     *             EMBARRASSED=尴尬, SHOCKED=震惊, THINKING=思考,
     *             WINKING=眨眼, COOL=耍酷, DELICIOUS=馋嘴,
     *             KISSY=飞吻, SILLY=搞怪, CONFUSED=迷茫
     */
    void setMood(unsigned char mood)
    {
        heartEyes = false;   // 每次换表情先关掉心形眼；适配器的 ApplyMoodEyeStyle() 再按表情表打开
        switch (mood)
        {
        case TIRED: // 疲惫模式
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
            // ★ 2026-10-21 不再强制心形眼：是否画心由表情表（heart 字段）/ 网页「心形眼」开关决定。
            //   原来在这里写死 heartEyes=1，用户把 heart 设成 0 也关不掉，
            //   而且在眼睛上方还会留下两瓣顶部的孤立像素（就是那两个"小点点"）。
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
            tear = 1;   // CRYING 表情自动开启泪滴，关闭汗滴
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
            sweat = 1;   // EMBARRASSED 自动开启汗滴，关闭泪滴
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
        default: // 默认模式（关闭所有特殊表情）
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

    /**
     * @brief 设置预设的眼睛位置
     * @param position 使用预定义的位置常量：
     *                 N=上中, NE=右上, E=右中, SE=右下, S=下中,
     *                 SW=左下, W=左中, NW=左上, DEFAULT=正中间
     */
    void setPosition(unsigned char position)
    {
        switch (position)
        {
        case N:                                      // 北，上方居中
            eyeLxNext = getScreenConstraint_X() / 2; // 水平居中
            eyeLyNext = 0;                           // 顶部对齐
            break;
        case NE:                                 // 东北，右上
            eyeLxNext = getScreenConstraint_X(); // 最右侧
            eyeLyNext = 0;                       // 顶部对齐
            break;
        case E:                                      // 东，右中
            eyeLxNext = getScreenConstraint_X();     // 最右侧
            eyeLyNext = getScreenConstraint_Y() / 2; // 垂直居中
            break;
        case SE:                                 // 东南，右下
            eyeLxNext = getScreenConstraint_X(); // 最右侧
            eyeLyNext = getScreenConstraint_Y(); // 最底部
            break;
        case S:                                      // 南，下方居中
            eyeLxNext = getScreenConstraint_X() / 2; // 水平居中
            eyeLyNext = getScreenConstraint_Y();     // 最底部
            break;
        case SW:                                 // 西南，左下
            eyeLxNext = 0;                       // 最左侧
            eyeLyNext = getScreenConstraint_Y(); // 最底部
            break;
        case W:                                      // 西，左中
            eyeLxNext = 0;                           // 最左侧
            eyeLyNext = getScreenConstraint_Y() / 2; // 垂直居中
            break;
        case NW:           // 西北，左上
            eyeLxNext = 0; // 最左侧
            eyeLyNext = 0; // 顶部对齐
            break;
        default:                                     // 正中间（默认位置）
            eyeLxNext = getScreenConstraint_X() / 2; // 水平居中
            eyeLyNext = getScreenConstraint_Y() / 2; // 垂直居中
            break;
        }
    }

    //---- 自动眨眼设置 ----

    /**
     * @brief 设置自动眨眼（完整参数）
     * @param active     是否激活自动眨眼
     * @param interval   眨眼基本间隔（整秒数）
     * @param variation  眨眼间隔变化范围（整秒数），随机值加到基本间隔上
     */
    void setAutoblinker(bool active, int interval, int variation)
    {
        autoblinker = active;               // 开启或关闭自动眨眼
        blinkInterval = interval;           // 设置眨眼基本间隔
        blinkIntervalVariation = variation; // 设置间隔变化范围
    }
    /**
     * @brief 设置自动眨眼（仅开关）
     * @param active 是否激活自动眨眼
     */
    void setAutoblinker(bool active)
    {
        autoblinker = active; // 开启或关闭自动眨眼
    }

    //---- 空闲模式设置 ----

    /**
     * @brief 设置空闲模式 - 眼睛自动随机移动（完整参数）
     * @param active     是否激活空闲模式
     * @param interval   眼睛重定位的基本间隔（整秒数）
     * @param variation  间隔变化范围（整秒数），随机值加到基本间隔上
     */
    void setIdleMode(bool active, int interval, int variation)
    {
        idle = active;                     // 开启或关闭空闲模式
        idleInterval = interval;           // 设置基本间隔
        idleIntervalVariation = variation; // 设置变化范围
    }
    /**
     * @brief 设置空闲模式 - 眼睛自动随机移动（仅开关）
     * @param active 是否激活空闲模式
     */
    void setIdleMode(bool active)
    {
        idle = active;
    }

    //---- 特殊模式设置 ----

    /**
     * @brief 设置好奇模式 - 当眼睛看向左右时，外侧眼睛会变大
     * @param curiousBit true 开启好奇模式，false 关闭
     */
    void setCuriosity(bool curiousBit)
    {
        curious = curiousBit;
    }

    /**
     * @brief 设置独眼放大比例 - 独眼模式下把这只眼睛放大到双眼时单眼尺寸的多少百分比
     * @param pct 100~300（100 = 不放大，默认 140）
     */
    void setCyclopsScale(byte pct)
    {
        cyclopsScalePct = (pct < 100) ? 100 : ((pct > 300) ? 300 : pct);
        applyCyclopsScale(cyclops);
    }

    /**
     * @brief 独眼整体微调 - 把这只眼睛（连同遮罩/瞳孔/特效）平移几个像素
     * @param dx 水平像素偏移（负=左）
     * @param dy 垂直像素偏移（负=上）
     */
    void setCyclopsOffset(int dx, int dy)
    {
        if (dx < -32) dx = -32;
        if (dx > 32) dx = 32;
        if (dy < -32) dy = -32;
        if (dy > 32) dy = 32;
        cyclopsOffsetX = dx;
        cyclopsOffsetY = dy;
    }

    /**
     * @brief 设置独眼模式 - 只显示一只眼睛
     * @param cyclopsBit true 开启独眼模式，false 关闭
     */
    /**
     * @brief 屏蔽/恢复原库的每表情硬编码几何变形
     * @param on true = 宽高和位置完全由上层设定（忽略 thinking/silly/surprised 等特效）
     *           false = 保持原库行为
     */
    void setMaskBuiltinFx(bool on)
    {
        maskBuiltinFx = on;
    }

    /**
     * @brief 眼球整体位置偏移（双眼）
     * @param dx 水平偏移像素（正=向右）
     * @param dy 垂直偏移像素（正=向下）
     */
    /**
     * @brief 眼球基础形状
     * @param shape 0=矩形(圆角) 1=椭圆 2=正圆 3=三角尖朝上 4=三角尖朝下 5=菱形
     */
    void setEyeBaseShape(byte shape)
    {
        eyeBaseShape = (shape > 5) ? 0 : shape;
    }

    void setEyeBaseShapeR(byte shape)
    {
        eyeBaseShapeR = (shape > 5) ? 0 : shape;
    }

    void setEyeOffset(int dx, int dy)
    {
        eyeOffsetX = dx;
        eyeOffsetY = dy;
    }

    /**
     * @brief 右眼单独的位置偏移（只在 eyeSplit 打开时生效）
     */
    void setEyeOffsetR(int dx, int dy)
    {
        eyeOffsetXR = dx;
        eyeOffsetYR = dy;
    }

    /**
     * @brief 设置嘴巴
     * @param shape  0=关 1=矩形 2=椭圆 3=上半圆 4=下半圆 5=三角尖朝上 6=三角尖朝下 7=正圆
     * @param w      宽（像素）
     * @param h      高（像素）
     * @param dx     相对屏幕中心的水平偏移（像素）
     * @param dy     相对屏幕中心的垂直偏移（像素，正=向下）
     * @param radius 圆角百分比（0~100，按短边算；椭圆/圆不参与）
     */
    void setMouth(byte shape, byte w, byte h, int dx, int dy, byte radius)
    {
        mouthShape = shape;
        mouthWidth = (w < 2) ? 2 : w;
        mouthHeight = (h < 2) ? 2 : h;
        mouthOffsetX = dx;
        mouthOffsetY = dy;
        mouthRadiusPct = (radius > 100) ? 100 : radius;
    }

    /**
     * @brief 嘴巴尺寸跳动（说话时嘴巴一张一合）
     * @param on     是否开启
     * @param ampPct 幅度（相对嘴高的百分比）
     * @param period 周期毫秒
     */
    /**
     * @brief 嘴巴挖空（把嘴中间掏成背景色）
     * @param shape  0=无 1=矩形 2=椭圆 3=上半圆 4=下半圆 5=三角尖朝上 6=三角尖朝下 7=正圆
     * @param w,h    挖孔宽高（像素）
     * @param dx,dy  相对嘴中心的偏移（像素）
     * @param radius 挖孔圆角百分比
     */
    void setMouthHole(byte shape, byte w, byte h, int dx, int dy, byte radius)
    {
        mouthHoleShape = shape;
        mouthHoleWidth = w;
        mouthHoleHeight = h;
        mouthHoleX = dx;
        mouthHoleY = dy;
        mouthHoleRadiusPct = (radius > 100) ? 100 : radius;
    }

    void setMouthPulse(bool on, byte ampPct, int period, byte mode)
    {
        mouthPulse = on;
        mouthPulseAmpPct = (ampPct > 100) ? 100 : ampPct;
        mouthPulsePeriodMs = (period < 120) ? 120 : period;
        mouthPulseMode = (mode > 2) ? 0 : mode;
    }

    /**
     * @brief 关闭嘴巴
     */
    void clearMouth()
    {
        mouthShape = 0;
    }

    void setCyclops(bool cyclopsBit)
    {
        cyclops = cyclopsBit;
        // ★ 独眼模式：间距归零，并且默认位置按"只有一只眼"重算 → 单眼居中
        //   （原来仍按双眼布局算，单眼会一直贴在左侧，看起来像"少了一只眼睛"而不是独眼）
        // ★ 单眼居中时按 cyclopsScalePct 放大：只有一只眼睛时它应该"撑起来"，
        //   否则小小的一个球杵在 128x64 的屏幕中间很突兀。
        applyCyclopsScale(cyclopsBit);
        if (cyclopsBit) {
            spaceBetweenNext = 0;
            eyeLxDefault = (screenWidth - eyeLwidthDefault) / 2;
        } else {
            spaceBetweenNext = spaceBetweenDefault;
            eyeLxDefault = (screenWidth - (eyeLwidthDefault + spaceBetweenDefault + eyeRwidthDefault)) / 2;
        }
        eyeLxNext = eyeLxDefault;
    }

    /**
     * @brief 应用/撤销独眼放大。幂等：反复调用 setCyclops(true) 不会一次又一次放大。
     */
    void applyCyclopsScale(bool on)
    {
        if (on) {
            if (cyclopsBaseW < 0) {
                cyclopsBaseW = eyeLwidthDefault;
                cyclopsBaseH = eyeLheightDefault;
            }
            if (cyclopsBaseW < 4 || cyclopsBaseH < 4) return; // 屏幕尺寸还没设置好，等下一帧
            int w = cyclopsBaseW * cyclopsScalePct / 100;
            int maxW = screenWidth - 6;
            if (maxW < 8) return;
            if (w > maxW) w = maxW;
            int h = cyclopsBaseH * w / cyclopsBaseW; // 保持宽高比
            int maxH = screenHeight - 6;
            if (maxH > 8 && h > maxH) {
                h = maxH;
                w = cyclopsBaseW * h / cyclopsBaseH;
            }
            eyeLwidthDefault = w;
            eyeLheightDefault = h;
            eyeRwidthDefault = w;
            eyeRheightDefault = h;
            eyeLwidthCurrent = w;
            eyeLheightCurrent = h;
            eyeLwidthNext = w;
            eyeLheightNext = h;
            eyeLyDefault = (screenHeight - h) / 2;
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
            eyeLyDefault = (screenHeight - eyeLheightDefault) / 2;
            eyeLy = eyeLyDefault;
            eyeLyNext = eyeLyDefault;
        }
    }

    //---- 抖动动画设置 ----

    /**
     * @brief 设置水平抖动（完整参数）- 让眼睛左右交替位移
     * @param flickerBit 开启或关闭水平抖动
     * @param Amplitude  抖动幅度（像素）
     */
    void setHFlicker(bool flickerBit, byte Amplitude)
    {
        hFlicker = flickerBit;         // 开启或关闭水平抖动
        hFlickerAmplitude = Amplitude; // 设置抖动幅度
    }
    /**
     * @brief 设置水平抖动（仅开关）
     * @param flickerBit 开启或关闭水平抖动
     */
    void setHFlicker(bool flickerBit)
    {
        hFlicker = flickerBit;
    }

    /**
     * @brief 设置垂直抖动（完整参数）- 让眼睛上下交替位移
     * @param flickerBit 开启或关闭垂直抖动
     * @param Amplitude  抖动幅度（像素）
     */
    void setVFlicker(bool flickerBit, byte Amplitude)
    {
        vFlicker = flickerBit;         // 开启或关闭垂直抖动
        vFlickerAmplitude = Amplitude; // 设置抖动幅度
    }
    /**
     * @brief 设置垂直抖动（仅开关）
     * @param flickerBit 开启或关闭垂直抖动
     */
    void setVFlicker(bool flickerBit)
    {
        vFlicker = flickerBit;
    }

    //---- 汗珠设置 ----

    /**
     * @brief 设置汗珠动画的开关
     * @param sweatBit true 显示汗珠，false 隐藏
     */
    void setSweat(bool sweatBit)
    {
        sweat = sweatBit;
    }

    //---- 泪滴设置 ----

    /**
     * @brief 设置泪滴动画的开关（哭泣效果）
     * @param tearBit true 显示泪滴，false 隐藏
     */
    void setTear(bool tearBit)
    {
        tear = tearBit;
    }

    //---- ★ 2026-10-21 瞳孔手动微调（全部相对眼睛，不会飘出眼球）----

    /**
     * @brief 设置瞳孔大小（占"眼睛短边"的百分比）
     * @param pct 10~90 常用；传 0 = 恢复库默认（12px 固定）
     */
    void setPupilSizePercent(byte pct)
    {
        pupilSizePct = pct;
    }

    /**
     * @brief 设置瞳孔附加偏移（相对眼睛宽/高的百分比，叠加在各表情自带偏移之上）
     * @param dx_pct 水平偏移百分比（相对眼宽，正=向右；±50 ≈ 半个眼宽）
     * @param dy_pct 垂直偏移百分比（相对眼高，正=向下）
     * @note 绘制时会自动钳制，瞳孔不会超出眼球
     */
    void setPupilOffsetPercent(int dx_pct, int dy_pct)
    {
        pupilOffXPct = dx_pct;
        pupilOffYPct = dy_pct;
    }

    //---- ★ 2026-10-21 可组合眼型 ----

    /**
     * @brief 开启/关闭"可组合眼型"，并设置主体形状
     * @param enable          true 时才用下面的参数；false = 完全走原库统一圆角
     * @param radiusTopPct    上圆角（占眼宽 %；纵向按眼高同比例缩放 → 椭圆弧。0 = 用统一圆角）
     * @param radiusBottomPct 下圆角（同上，可与上圆角不同）
     * @param slopeTopPct     上边缘斜率（占眼宽 %，正 = 右边更低；建议 ±40 内）
     * @param slopeBottomPct  下边缘斜率（正 = 右边更高）
     * @note 四角是真正的椭圆弧（rx = 眼宽×%、ry = 眼高×%），宽扁眼会得到浅弧，
     *       这是"圆形/杏仁眼"的来源；斜率在同一条边界上倾斜，不会削掉圆角。
     */
    void setCustomEyeShape(bool enable, byte radiusTopPct, byte radiusBottomPct, int slopeTopPct, int slopeBottomPct)
    {
        eyeShapeCustom = enable;
        eyeRadiusTopPct = radiusTopPct;
        eyeRadiusBottomPct = radiusBottomPct;
        eyeSlopeTopPct = slopeTopPct;
        eyeSlopeBottomPct = slopeBottomPct;
    }

    /**
     * @brief 左右眼球分开编辑的总开关
     * @param on false = 右眼完全用左眼那套（默认）；true = 右眼用 setXxxR() 那一套
     */
    void setEyeSplit(bool on)
    {
        eyeSplit = on;
    }

    /**
     * @brief 右瞳孔是否单独编辑；关闭时按左瞳孔的像素几何绘制
     */
    void setPupilSplit(bool on)
    {
        pupilSplit = on;
    }

    /**
     * @brief 让瞳孔在两个位置之间往返；到每个位置可以停顿，移动快慢单独可调
     * @param x1Pct,y1Pct 位置 A 相对眼球中心的偏移（眼宽 / 眼高 %）
     * @param x2Pct,y2Pct 位置 B 相对眼球中心的偏移
     * @param travelMs 单程移动用时 ms
     * @param holdAMs  到达 A 后的停顿 ms
     * @param holdBMs  到达 B 后的停顿 ms
     */
    void setPupilPath(bool enabled, int x1Pct, int y1Pct, int x2Pct, int y2Pct, unsigned short travelMs, unsigned short holdAMs, unsigned short holdBMs)
    {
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

    /**
     * @brief 位置偏移百分比钳制（-100..100，越界的点在绘制时本来也会被拉回眼眶）
     */
    int pupilPathClamp(int pct)
    {
        if (pct < -100) return -100;
        if (pct > 100) return 100;
        return pct;
    }

    /**
     * @brief 右眼自己的两点移动（配合 setEyeSplit + setPupilSplit；不开启时右眼跟随左眼）
     */
    void setPupilPathR(bool enabled, int x1Pct, int y1Pct, int x2Pct, int y2Pct, unsigned short travelMs, unsigned short holdAMs, unsigned short holdBMs)
    {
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

    /**
     * @brief 算两点路径在当前时刻的偏移，结果写入 pathCalcX / pathCalcY / pathCalcS
     */
    void calcPupilPath(int x1Pct, int y1Pct, int x2Pct, int y2Pct, unsigned short travelMs, unsigned short holdAMs, unsigned short holdBMs, int refW, int refH)
    {
        int travel = travelMs;
        if (travel < 60) travel = 60;
        int holdA = holdAMs;
        int holdB = holdBMs;
        int cycle = holdA + holdB + travel + travel;
        int t = (int)(millis() % cycle);
        double s = 0;
        if (t < holdA)
            s = 0;
        else if (t < holdA + travel)
            s = 1.0 * (t - holdA) / travel;
        else if (t < holdA + travel + holdB)
            s = 1;
        else
        {
            int back = t - (holdA + travel + holdB);
            if (back > travel) back = travel;
            s = 1.0 - 1.0 * back / travel;
        }
        s = s * s * (3.0 - 2.0 * s);  // 两端减速、中段更快
        pathCalcS = s;
        double xPct = x1Pct + (x2Pct - x1Pct) * s;
        double yPct = y1Pct + (y2Pct - y1Pct) * s;
        pathCalcX = (int)(xPct * refW / 100);
        pathCalcY = (int)(yPct * refH / 100);
    }

    /**
     * @brief 右眼单独的眼型（配合 setEyeSplit(true)）
     */
    void setCustomEyeShapeR(byte radiusTopPct, byte radiusBottomPct, int slopeTopPct, int slopeBottomPct)
    {
        eyeRadiusTopPctR = radiusTopPct;
        eyeRadiusBottomPctR = radiusBottomPct;
        eyeSlopeTopPctR = slopeTopPct;
        eyeSlopeBottomPctR = slopeBottomPct;
    }

    /**
     * @brief 设置瞳孔形状与宽高（宽高按眼睛百分比，自动钳制在眼内）
     * @param shape 0=圆角矩形（原库） 1=椭圆 2=方形
     * @param wPct  宽（占眼宽 %，0 = 沿用 pupilSizePct/默认圆形）
     * @param hPct  高（占眼高 %，0 同上）
     */
    void setPupilShape(byte shape, byte wPct, byte hPct)
    {
        pupilShape = shape;
        pupilWPct = wPct;
        pupilHPct = hPct;
    }

    /**
     * @brief 右眼单独的瞳孔形状/大小（需 setEyeSplit(true) 和 setPupilSplit(true)）
     */
    void setPupilShapeR(byte shape, byte wPct, byte hPct, byte radiusPct)
    {
        pupilShapeR = shape;
        pupilWPctR = wPct;
        pupilHPctR = hPct;
        pupilRadiusPctR = radiusPct;
    }

    void setPupilSizePercentR(byte pct)
    {
        pupilSizePctR = pct;
    }

    void setPupilOffsetPercentR(signed char dx, signed char dy)
    {
        pupilOffXPctR = dx;
        pupilOffYPctR = dy;
    }

    /**
     * @brief 右眼单独的心形参数（配合 setEyeSplit(true)）
     */
    void setHeartShapeR(byte lobePct, byte gapPct, byte lobeYPct, byte tipPct)
    {
        heartLobePctR = lobePct;
        heartGapPctR = gapPct;
        heartLobeYPctR = lobeYPct;
        heartTipPctR = tipPct;
    }

    /**
     * @brief 右眼是否画成心形（配合 setEyeSplit(true)）
     */
    void setHeartEyesR(bool on)
    {
        heartEyesR = on;
    }

    /**
     * @brief 瞳孔圆角（只有 shape=0 圆角矩形 时生效）
     * @param radiusPct 圆角 = 瞳孔宽 × pct%（0 = 沿用原库；50 ≈ 胶囊形）
     */
    void setPupilRadius(byte radiusPct)
    {
        pupilRadiusPct = radiusPct;
    }

    /**
     * @brief 瞳孔自己的尺寸跳动（和眼球整体脉动完全独立，两个可以同时开）
     * @param enable   true = 开
     * @param ampPct   幅度 = 瞳孔 × pct%
     * @param periodMs 周期 ms
     * @param mode     0=宽高 1=只高 2=只宽
     */
    void setPupilPulse(bool enable, byte ampPct, int periodMs, byte mode)
    {
        pupilPulse = enable;
        if (ampPct > 80) ampPct = 80;
        if (periodMs < 200) periodMs = 200;
        if (periodMs > 8000) periodMs = 8000;
        if (mode > 2) mode = 0;
        pupilPulseAmpPct = ampPct;
        pupilPulsePeriodMs = periodMs;
        pupilPulseMode = mode;
    }

    /**
     * @brief 手动指定上下眼皮遮罩（旧接口，只给高度，宽度满眼、位置贴边）
     * @param topMode       255=不接管（按表情）；0=屏蔽自带且不加；1=三角；2=矩形
     * @param topHeightPct  上遮罩高度（占眼高 %）
     * @note 需要自由摆位/换形状请用 setTopLid() / setBottomLid()
     */
    void setManualLid(byte topMode, byte topHeightPct, byte bottomMode, byte bottomHeightPct)
    {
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

    /**
     * @brief 自由遮罩：形状 + 宽高 + 任意平移（上遮罩）
     * @param mode  255=不接管（按表情自带） 0=屏蔽自带且不加 1=三角 2=矩形 3=椭圆
     * @param wPct  宽 = 眼宽 × wPct%（100 = 跟眼睛一样宽）
     * @param hPct  高 = 眼高 × hPct%
     * @param dxPct 中心 X 相对眼睛中心的偏移 = 眼宽 × dxPct%（正=向右，±50 = 半个眼宽）
     * @param dyPct 中心 Y 相对眼睛中心的偏移 = 眼高 × dyPct%（-50 = 贴眼顶，+50 = 贴眼底）
     * @note mode 不是 255 时，表情自带的"上遮罩"不再绘制，完全由这里接管。
     */
    void setTopLid(byte mode, byte wPct, byte hPct, int dxPct, int dyPct)
    {
        lidTopMode = mode;
        lidTopWPct = wPct;
        lidTopHPct = hPct;
        lidTopDxPct = dxPct;
        lidTopDyPct = dyPct;
    }

    /**
     * @brief 自由遮罩（下遮罩），参数语义同 setTopLid()；三角的尖端朝上
     */
    void setBottomLid(byte mode, byte wPct, byte hPct, int dxPct, int dyPct)
    {
        lidBottomMode = mode;
        lidBottomWPct = wPct;
        lidBottomHPct = hPct;
        lidBottomDxPct = dxPct;
        lidBottomDyPct = dyPct;
    }

    /**
     * @brief 自由遮罩的圆角（矩形 = 圆角矩形；三角 = 圆角三角；椭圆本来无角，忽略）
     * @param topPct 上遮罩圆角，占遮罩短边的 %（0 = 直角，100 ≈ 胶囊/半圆）
     * @param botPct 下遮罩圆角
     */
    void setLidRadius(byte topPct, byte botPct)
    {
        lidTopRadiusPct = topPct > 100 ? 100 : topPct;
        lidBottomRadiusPct = botPct > 100 ? 100 : botPct;
    }

    /**
     * @brief 右眼专用遮罩圆角（参数语义同 setLidRadius）
     */
    void setLidRadiusR(byte topPct, byte botPct)
    {
        lidTopRadiusPctR = topPct > 100 ? 100 : topPct;
        lidBottomRadiusPctR = botPct > 100 ? 100 : botPct;
    }

    /**
     * @brief 右眼独立遮罩开关
     * @param split false = 左右眼共用 setTopLid/setBottomLid 那套（默认）
     *              true  = 右眼改用 setTopLidR/setBottomLidR 那套（左右不对称）
     */
    void setLidSplit(bool split)
    {
        lidSplit = split;
    }

    /**
     * @brief 右眼专用上遮罩（参数语义同 setTopLid）
     */
    void setTopLidR(byte mode, byte wPct, byte hPct, int dxPct, int dyPct)
    {
        lidTopModeR = mode;
        lidTopWPctR = wPct;
        lidTopHPctR = hPct;
        lidTopDxPctR = dxPct;
        lidTopDyPctR = dyPct;
    }

    /**
     * @brief 右眼专用下遮罩（参数语义同 setBottomLid）
     */
    void setBottomLidR(byte mode, byte wPct, byte hPct, int dxPct, int dyPct)
    {
        lidBottomModeR = mode;
        lidBottomWPctR = wPct;
        lidBottomHPctR = hPct;
        lidBottomDxPctR = dxPct;
        lidBottomDyPctR = dyPct;
    }

    /**
     * @brief 尺寸脉动：整只眼忽大忽小（呼吸/跳动感），不是眨眼
     * @param enable   true = 开
     * @param ampPct   幅度 = 眼高 × pct%（20 表示相对基准上下各变化 10%）
     * @param periodMs 一个完整来回的周期（毫秒，400~4000 比较自然）
     * @param mode     0=宽高一起变（跳动感） 1=只变高（睁大/眯小） 2=只变宽
     * @note 变化以眼睛中心为基准，所以不会上下漂移；与眨眼、漂移、遮罩都兼容。
     */
    void setSizePulse(bool enable, byte ampPct, int periodMs, byte mode)
    {
        sizePulse = enable;
        if (ampPct > 80) ampPct = 80;
        if (periodMs < 200) periodMs = 200;
        if (periodMs > 8000) periodMs = 8000;
        if (mode > 2) mode = 0;
        sizePulseAmpPct = ampPct;
        sizePulsePeriodMs = periodMs;
        sizePulseMode = mode;
    }

    /**
     * @brief 尺寸脉动开关（沿用当前幅度/周期/模式）
     */
    void setSizePulse(bool enable)
    {
        sizePulse = enable;
    }

    /**
     * @brief 心形眼：眼球主体画成心形（两瓣椭圆 + 三角尖）
     * @param enable true = 开
     * @note 心形是否显示瞳孔由 pupilSizePct 决定：0（默认）= 实心心、无瞳孔；
     *       拉大就会出现瞳孔洞。
     */
    void setHeartEyes(bool enable)
    {
        heartEyes = enable;
    }

    /**
     * @brief 微调心形：瓣半径 / 瓣间距 / 瓣高度 / 尖长度（全部是眼睛尺寸的百分比）
     * @param lobePct   瓣半径 = 眼宽 × pct%（默认 25 ≈ 1/4 眼宽）
     * @param gapPct    瓣中心到眼中心距离 = 眼宽 × pct%（默认 25，= lobePct 时两瓣相切；调小两瓣重叠）
     * @param lobeYPct  瓣中心相对眼中心上移 = 眼高 × pct%（默认 25）
     * @param tipPct    尖端相对眼中心下移 = 眼高 × pct%（默认 50）
     * @note 三角底边会自动等于"瓣中心 ±(gap + lobe)"，所以永远和圆弧外缘对齐，不会出台阶。
     */
    void setHeartShape(byte lobePct, byte gapPct, byte lobeYPct, byte tipPct)
    {
        heartLobePct = lobePct;
        heartGapPct = gapPct;
        heartLobeYPct = lobeYPct;
        heartTipPct = tipPct;
    }

    /**
     * @brief 睡觉 Z：SLEEPY 表情时在屏幕右上角依次飘出 3 个 "Z"
     * @param enable true = 开（默认开；关掉就恢复原来的纯闭眼）
     */
    void setSleepMarks(bool enable)
    {
        sleepMarks = enable;
    }

    /**
     * @brief 爱慕表情眼睛上方的小爱心装饰（128x64 上只有几个像素，默认关掉）
     */
    void setLovingDeco(bool enable)
    {
        lovingDeco = enable;
    }

    //============================================================================
    //  10. 获取方法 (Getters)
    //============================================================================

    /**
     * @brief 获取左眼的最大 X 坐标约束
     * @return 屏幕上左眼能移动到的最大 X 值（考虑双眼宽度和间距）
     */
    int getScreenConstraint_X()
    {
        // ★ 2026-10-22 独眼模式必须只减自己这一只的宽度。
        //   drawEyes() 开头虽然把 eyeRwidthCurrent / spaceBetweenCurrent 归零，
        //   但紧随其后的平滑过渡 (cur+next)/2 又把它们算成了非零值，
        //   要到函数末尾才再次归零 —— 而 idle 漂移、好奇判断都在这中间读这个约束，
        //   于是独眼往右永远差一截（实测右沿 106/127，差 21px），左边却能贴边。
        if (cyclops)
        {
            int c = screenWidth - eyeLwidthCurrent;
            return (c < 0) ? 0 : c;
        }
        return screenWidth - eyeLwidthCurrent - spaceBetweenCurrent - eyeRwidthCurrent;
    }

    /**
     * @brief 获取眼睛的最大 Y 坐标约束
     * @return 屏幕上眼睛能移动到的最大 Y 值（使用默认高度，因为眨眼和好奇模式会改变高度）
     */
    int getScreenConstraint_Y()
    {
        return screenHeight - eyeLheightDefault;
    }

    //============================================================================
    //  11. 基础动画方法
    //============================================================================

    //---- 双眼同时控制 ----

    /**
     * @brief 闭合双眼
     */
    void close()
    {
        eyeLheightNext = 1; // 左眼目标高度设为 1（闭合）
        eyeRheightNext = 1; // 右眼目标高度设为 1（闭合）
        eyeL_open = 0;      // 标记左眼为闭合状态
        eyeR_open = 0;      // 标记右眼为闭合状态
    }

    /**
     * @brief 睁开双眼
     */
    void open()
    {
        eyeL_open = 1; // 标记左眼为打开状态（drawEyes() 会自动处理睁眼动画）
        eyeR_open = 1; // 标记右眼为打开状态
    }

    /**
     * @brief 触发眨眼动画（闭眼后立即睁眼）
     */
    void blink()
    {
        close(); // 先闭眼
        open();  // 再睁眼
    }

    //---- 单眼分别控制 ----

    /**
     * @brief 闭合指定的一只或两只眼睛
     * @param left  是否闭合左眼
     * @param right 是否闭合右眼
     */
    void close(bool left, bool right)
    {
        if (left)
        {
            eyeLheightNext = 1; // 左眼目标高度设为 1（闭合）
            eyeL_open = 0;      // 标记左眼为闭合状态
        }
        if (right)
        {
            eyeRheightNext = 1; // 右眼目标高度设为 1（闭合）
            eyeR_open = 0;      // 标记右眼为闭合状态
        }
    }

    /**
     * @brief 睁开指定的一只或两只眼睛
     * @param left  是否睁开左眼
     * @param right 是否睁开右眼
     */
    void open(bool left, bool right)
    {
        if (left)
        {
            eyeL_open = 1; // 标记左眼为打开状态
        }
        if (right)
        {
            eyeR_open = 1; // 标记右眼为打开状态
        }
    }

    /**
     * @brief 触发指定眼睛的眨眼动画
     * @param left  左眼是否眨眼
     * @param right 右眼是否眨眼
     */
    void blink(bool left, bool right)
    {
        close(left, right); // 先闭眼
        open(left, right);  // 再睁眼
    }

    //============================================================================
    //  12. 宏观动画触发方法
    //============================================================================

    /**
     * @brief 播放困惑动画 - 一次性动画，眼睛左右摇晃（持续 confusedAnimationDuration 毫秒，默认 500ms）
     */
    void anim_confused()
    {
        confused = 1; // 触发困惑动画
    }

    /**
     * @brief 播放大笑动画 - 一次性动画，眼睛上下抖动（持续 laughAnimationDuration 毫秒，默认 500ms）
     */
    void anim_laugh()
    {
        laugh = 1; // 触发大笑动画
    }

    //============================================================================
    //  13. 预计算与绘制
    //============================================================================

    /**
     * @brief 圆角三角形：内缩三角 + 三个角圆（两者并集正好等于圆角三角）
     * @param r 圆角半径（像素；0 = 直接画尖角三角）
     * @note 角圆圆心 = 两条边各向内平移 r 后的交点 = 顶点沿角平分线内移 r/sin(θ/2)
     */
    void fillRoundTriangle(int x1, int y1, int x2, int y2, int x3, int y3, int r, uint16_t color)
    {
        if (r <= 0)
        {
            display->fillTriangle(x1, y1, x2, y2, x3, y3, color);
            return;
        }
        bool ok = cornerCenter(x1, y1, x2, y2, x3, y3, r);
        int c0x = roundCornerX, c0y = roundCornerY;
        if (ok) ok = cornerCenter(x2, y2, x3, y3, x1, y1, r);
        int c1x = roundCornerX, c1y = roundCornerY;
        if (ok) ok = cornerCenter(x3, y3, x1, y1, x2, y2, r);
        int c2x = roundCornerX, c2y = roundCornerY;
        if (!ok)
        {
            display->fillTriangle(x1, y1, x2, y2, x3, y3, color);
            return;
        }
        display->fillTriangle(c0x, c0y, c1x, c1y, c2x, c2y, color);
        display->fillEllipse(c0x, c0y, r, r, color);
        display->fillEllipse(c1x, c1y, r, r, color);
        display->fillEllipse(c2x, c2y, r, r, color);
    }

    /**
     * @brief 算一个顶点处的内切圆圆心，结果写进 roundCornerX/roundCornerY
     * @return false = 退化（点重合或三线共线），调用方回退成尖角三角
     */
    bool cornerCenter(int ax, int ay, int bx, int by, int cx, int cy, int r)
    {
        double ux = bx - ax, uy = by - ay;
        double vx = cx - ax, vy = cy - ay;
        double lu = sqrt(ux * ux + uy * uy);
        double lv = sqrt(vx * vx + vy * vy);
        if (lu < 1e-6 || lv < 1e-6)
            return false;
        ux /= lu;
        uy /= lu;
        vx /= lv;
        vy /= lv;
        double cosT = ux * vx + uy * vy;
        if (cosT > 0.999 || cosT < -0.999)
            return false;
        double sinHalf = sqrt((1.0 - cosT) / 2.0);
        if (sinHalf < 1e-4)
            return false;
        double px2 = ux + vx, py2 = uy + vy;
        double lp = sqrt(px2 * px2 + py2 * py2);
        if (lp < 1e-6)
            return false;
        px2 /= lp;
        py2 /= lp;
        roundCornerX = (int)(ax + px2 * (r / sinHalf) + 0.5);
        roundCornerY = (int)(ay + py2 * (r / sinHalf) + 0.5);
        return true;
    }

    /**
     * @brief 逐行填充椭圆（瞳孔用；横纵半径独立）
     */
    void fillPupilEllipseRows(int x0, int y0, int w, int h)
    {
        if (w < 1 || h < 1) return;
        for (int dy = 0; dy < h; dy++)
        {
            double ny = (2.0 * (dy + 0.5) / h) - 1.0;
            double k = 1.0 - ny * ny;
            if (k < 0) k = 0;
            int halfW = (int)(0.5 * w * sqrt(k));
            if (halfW < 1) halfW = 1;
            display->fillRoundRect(x0 + w / 2 - halfW, y0 + dy, halfW * 2, 1, 0, BGCOLOR);
        }
    }

    void fillPupilHalfEllipseRows(int x0, int y0, int w, int h, bool upper)
    {
        if (w < 1 || h < 1) return;
        for (int dy = 0; dy < h; dy++)
        {
            if (upper ? (dy > (h - 1) / 2) : (dy < h / 2)) continue;
            double ny = (2.0 * (dy + 0.5) / h) - 1.0;
            double k = 1.0 - ny * ny;
            if (k < 0) k = 0;
            int halfW = (int)(0.5 * w * sqrt(k));
            if (halfW < 1) halfW = 1;
            display->fillRoundRect(x0 + w / 2 - halfW, y0 + dy, halfW * 2, 1, 0, BGCOLOR);
        }
    }

    /**
     * @brief 核心绘制函数：完成所有动画过渡的预计算并绘制眼睛
     * 包含表情过渡、动画效果、以及最终的屏幕输出
     */
    void drawEyes()
    {

        //// 预计算 - 眼睛尺寸和动画插值 ////

        // ★ 独眼模式：必须在所有位置计算前归零，否则 getScreenConstraint_X() 读到旧间距
        if (cyclops)
        {
            eyeRwidthCurrent = 0;
            eyeRheightCurrent = 0;
            spaceBetweenCurrent = 0;
            // 单眼居中基准（幂等）：双眼公式在独眼时会算到偏左
            applyCyclopsScale(true);
            eyeLxDefault = (screenWidth - eyeLwidthDefault) / 2;
        }

        // 好奇模式下，当眼睛看向左右两侧时，外侧眼睛的垂直尺寸会变大
        if (curious)
        {
            // 左眼看向左侧时，左眼高度增加 8 像素
            if (eyeLxNext <= 10)
            {
                eyeLheightOffset = 8;
            }
            // 独眼模式下，左眼看向右侧时高度也增加
            else if (eyeLxNext >= (getScreenConstraint_X() - 10) && cyclops)
            {
                eyeLheightOffset = 8;
            }
            else
            {
                eyeLheightOffset = 0;
            } // 左眼高度偏移归零
            // 右眼看向右侧时，右眼高度增加 8 像素
            if (eyeRxNext >= screenWidth - eyeRwidthCurrent - 10)
            {
                eyeRheightOffset = 8;
            }
            else
            {
                eyeRheightOffset = 0;
            } // 右眼高度偏移归零
        }
        else
        {
            eyeLheightOffset = 0; // 非好奇模式，左眼高度偏移归零
            eyeRheightOffset = 0; // 非好奇模式，右眼高度偏移归零
        }

        // 左眼高度平滑过渡（当前值、目标值、偏移量的平均值）
        eyeLheightCurrent = (eyeLheightCurrent + eyeLheightNext + eyeLheightOffset) / 2;
        // ★ 2026-10-22 闭眼时保持垂直居中的补偿量。
        //   原来写的是 eyeLy += (...)/2 —— 直接改成员变量，每帧都加一次、还不交替，
        //   于是每眨一次眼眼睛就永久往下挪一点，眨几次后整只眼睛掉到屏幕下半区
        //   （这就是"好多表情预览着好好的，跑一会儿全偏了"的根因）。
        //   现在只算补偿量，在计算 drawEyeLy/drawEyeRy 时加上。
        int eyeVCenterFix = (eyeLheightDefault - eyeLheightCurrent) / 2;
        eyeLy -= eyeLheightOffset / 2;                          // 补偿好奇模式的偏移
        // 右眼高度平滑过渡
        eyeRheightCurrent = (eyeRheightCurrent + eyeRheightNext + eyeRheightOffset) / 2;
        // ★ 2026-10-22 这里原来还有一句 eyeRy += (eyeRheightDefault - eyeRheightCurrent)/2;
        //   和左眼那句一样是逐帧累积的 bug，会让右眼越眨越往下掉（左眼修好了、右眼还在掉就是它）。
        //   闭眼居中已经在 drawEyeRy 里用补偿量算过了，这里不能再动成员 eyeRy。
        eyeRy -= eyeRheightOffset / 2;                        // 补偿好奇模式的偏移

        // 闭眼后重新睁开
        if (eyeL_open)
        {
            // 当左眼高度降至仅剩偏移量时，开始睁眼
            if (eyeLheightCurrent <= 1 + eyeLheightOffset)
            {
                eyeLheightNext = eyeLheightDefault;
            }
        }
        if (eyeR_open)
        {
            // 当右眼高度降至仅剩偏移量时，开始睁眼
            if (eyeRheightCurrent <= 1 + eyeRheightOffset)
            {
                eyeRheightNext = eyeRheightDefault;
            }
        }

        // 左眼宽度平滑过渡
        eyeLwidthCurrent = (eyeLwidthCurrent + eyeLwidthNext) / 2;
        // 右眼宽度平滑过渡
        eyeRwidthCurrent = (eyeRwidthCurrent + eyeRwidthNext) / 2;

        // 双眼间距平滑过渡
        spaceBetweenCurrent = (spaceBetweenCurrent + spaceBetweenNext) / 2;

        // 左眼坐标平滑过渡
        eyeLx = (eyeLx + eyeLxNext) / 2;
        eyeLy = (eyeLy + eyeLyNext) / 2;
        // 右眼坐标：右眼的 X 位置取决于左眼位置加上间距；
        // Y 要按"自己的高度"跟左眼保持同一条水平中心线（高度不同时不能直接等于左眼顶部）
        eyeRxNext = eyeLxNext + eyeLwidthCurrent + spaceBetweenCurrent;
        eyeRyNext = eyeLyNext + (eyeLheightDefault - eyeRheightDefault) / 2;
        eyeRx = (eyeRx + eyeRxNext) / 2;
        eyeRy = (eyeRy + eyeRyNext) / 2;

        // 左眼圆角半径平滑过渡
        eyeLborderRadiusCurrent = (eyeLborderRadiusCurrent + eyeLborderRadiusNext) / 2;
        // 右眼圆角半径平滑过渡
        eyeRborderRadiusCurrent = (eyeRborderRadiusCurrent + eyeRborderRadiusNext) / 2;

        //// 应用宏观动画 ////

        // 自动眨眼
        if (autoblinker)
        {
            // 到达设定的眨眼时间间隔
            if (millis() >= blinktimer)
            {
                blink();                                                                                  // 执行眨眼
                blinktimer = millis() + (blinkInterval * 1000) + (random(blinkIntervalVariation) * 1000); // 计算下一次眨眼时间
            }
        }

        // 大笑动画 - 在 laughAnimationDuration 毫秒内（默认 500ms）眼睛上下抖动
        if (laugh)
        {
            if (laughToggle)
            {
                setVFlicker(1, 5);              // 开启垂直抖动，幅度 5
                laughAnimationTimer = millis(); // 记录动画开始时间
                laughToggle = 0;                // 防止重复触发
            }
            else if (millis() >= laughAnimationTimer + laughAnimationDuration)
            {
                setVFlicker(0, 0); // 关闭垂直抖动
                laughToggle = 1;   // 复位触发开关
                laugh = 0;         // 动画结束
            }
        }

        // 困惑动画 - 在 confusedAnimationDuration 毫秒内（默认 500ms）眼睛左右抖动
        if (confused)
        {
            if (confusedToggle)
            {
                setHFlicker(1, 20);                // 开启水平抖动，幅度 20
                confusedAnimationTimer = millis(); // 记录动画开始时间
                confusedToggle = 0;                // 防止重复触发
            }
            else if (millis() >= confusedAnimationTimer + confusedAnimationDuration)
            {
                setHFlicker(0, 0);  // 关闭水平抖动
                confusedToggle = 1; // 复位触发开关
                confused = 0;       // 动画结束
            }
        }

        // 空闲模式 - 眼睛随机移动到屏幕的各个位置
        if (idle)
        {
            if (millis() >= idleAnimationTimer)
            {
                eyeLxNext = random(getScreenConstraint_X());                                                    // 随机 X 位置
                eyeLyNext = random(getScreenConstraint_Y());                                                    // 随机 Y 位置
                idleAnimationTimer = millis() + (idleInterval * 1000) + (random(idleIntervalVariation) * 1000); // 计算下一次移动时间
            }
        }

        // 水平抖动偏移量
        if (hFlicker)
        {
            if (hFlickerAlternate)
            {
                eyeLx += hFlickerAmplitude; // 左眼向右偏移
                eyeRx += hFlickerAmplitude; // 右眼向右偏移
            }
            else
            {
                eyeLx -= hFlickerAmplitude; // 左眼向左偏移
                eyeRx -= hFlickerAmplitude; // 右眼向左偏移
            }
            hFlickerAlternate = !hFlickerAlternate; // 交替抖动方向
        }

        // 垂直抖动偏移量
        if (vFlicker)
        {
            if (vFlickerAlternate)
            {
                eyeLy += vFlickerAmplitude; // 左眼向下偏移
                eyeRy += vFlickerAmplitude; // 右眼向下偏移
            }
            else
            {
                eyeLy -= vFlickerAmplitude; // 左眼向上偏移
                eyeRy -= vFlickerAmplitude; // 右眼向上偏移
            }
            vFlickerAlternate = !vFlickerAlternate; // 交替抖动方向
        }

        // 独眼模式：将第二只眼睛的尺寸和间距设为 0
        if (cyclops)
        {
            eyeRwidthCurrent = 0;    // 右眼宽度归零
            eyeRheightCurrent = 0;   // 右眼高度归零
            spaceBetweenCurrent = 0; // 双眼间距归零
        }

        //// 实际绘制 ////

        //==============================
        // 1. 情绪特效目标值设定
        //==============================

        //---- 原有 7 种情绪（独立触发，可叠加） ----
        // 疲惫：上眼皮降至眼高一半
        if (tired)
        {
            eyelidsTiredHeightNext = eyeLheightCurrent / 2;
            eyelidsAngryHeightNext = 0;
        }
        else
        {
            eyelidsTiredHeightNext = 0;
        }
        // 生气：上眼皮降至眼高一半
        if (angry)
        {
            eyelidsAngryHeightNext = eyeLheightCurrent / 2;
            eyelidsTiredHeightNext = 0;
        }
        else
        {
            eyelidsAngryHeightNext = 0;
        }
        // 开心：下眼皮上升
        if (happy)
        {
            eyelidsHappyBottomOffsetNext = eyeLheightCurrent / 2;
        }
        else
        {
            eyelidsHappyBottomOffsetNext = 0;
        }
        // 惊讶：眼睛放大 4 像素
        if (surprised)
        {
            eyeSurprisedEnlargementNext = 4;
        }
        else
        {
            eyeSurprisedEnlargementNext = 0;
        }
        // 困倦：眼高减少三分之一
        if (sleepy)
        {
            eyeSleepyReductionNext = eyeLheightCurrent / 3;
        }
        else
        {
            eyeSleepyReductionNext = 0;
        }
        // 邪恶：斜视 3 像素 + 上眼皮遮罩
        if (evil)
        {
            eyeEvilSlantNext = 3;
            eyelidsEvilHeightNext = eyeLheightCurrent / 2;
        }
        else
        {
            eyeEvilSlantNext = 0;
            eyelidsEvilHeightNext = 0;
        }
        // 爱慕：心形偏移 2 像素
        if (loving)
        {
            eyeLovingOffsetNext = 2;
        }
        else
        {
            eyeLovingOffsetNext = 0;
        }

        //---- 8~20 额外情绪：上眼皮/下眼皮遮罩（互斥，共享同一组变量） ----
        eyeLidExtraHeightNext = 0;
        eyeLidExtraShapeNext = SHAPE_TRIANGLE; // 上眼皮默认三角形
        eyeLidExtraEyesNext = 3;               // 上眼皮默认双眼
        eyeBottomLidExtraNext = 0;
        eyeBottomLidShapeNext = SHAPE_ROUNDRECT; // 下眼皮默认圆角矩形
        eyeBottomLidEyesNext = 3;                // 下眼皮默认双眼
        if (laughing)
        {
            eyeLidExtraHeightNext = eyeLheightCurrent / 5;
            eyeBottomLidExtraNext = eyeLheightCurrent / 6;
        }
        else if (funny)
        {
            eyeLidExtraHeightNext = eyeLheightCurrent / 3;
            eyeLidExtraEyesNext = 1; // 仅左眼
        }
        else if (sad)
        {
            eyeLidExtraHeightNext = eyeLheightCurrent / 2;
        }
        else if (crying)
        {
            eyeLidExtraHeightNext = eyeLheightCurrent * 2 / 3;
        }
        else if (embarrassed)
        {
            eyeLidExtraHeightNext = eyeLheightCurrent / 4;
            eyeBottomLidExtraNext = eyeLheightCurrent / 4;
        }
        else if (thinking)
        {
            eyeLidExtraHeightNext = eyeLheightCurrent / 3;
            eyeLidExtraShapeNext = SHAPE_TRIANGLE;
            eyeLidExtraEyesNext = 3; // 双眼对称三角形遮罩：内侧窄、外侧宽
        }
        else if (winking)
        {
            // 去除上眼皮遮罩，改用下眼皮矩形遮罩
            eyeBottomLidExtraNext = eyeLheightCurrent / 6;  // 下眼皮矩形遮罩（不要太多）
            eyeBottomLidShapeNext = SHAPE_ROUNDRECT;
            eyeBottomLidEyesNext = 3; // 双眼
        }
        else if (cool)
        {
            eyeLidExtraHeightNext = eyeLheightCurrent / 3;
            eyeLidExtraShapeNext = SHAPE_ROUNDRECT;
        }
        else if (delicious)
        {
            eyeBottomLidExtraNext = eyeLheightCurrent / 3;
            eyeLidExtraHeightNext = eyeLheightCurrent / 6;
        }
        else if (kissy)
        {
            eyeBottomLidExtraNext = eyeLheightCurrent / 3;
            eyeLidExtraHeightNext = eyeLheightCurrent / 4;
        }
        else if (silly)
        {
            // 搞笑：去掉上眼皮遮罩，用大小眼效果替代
        }
        // 震惊/迷茫：不用上眼皮遮罩（保持默认零值）

        //---- 所有表情：瞳孔参数 ----
        // 先全部重置为默认值
        eyePupilSizeModNext = 0;
        eyePupilOffX_LNext = 0;
        eyePupilOffY_LNext = 0;
        eyePupilOffX_RNext = 0;
        eyePupilOffY_RNext = 0;

        // 表情 0~7 的瞳孔偏移参数（独立触发，可被下方 8~20 覆盖）
        // 疲惫：眼皮沉重，瞳孔略向下
        if (tired)
        {
            eyePupilOffY_LNext = 3;
            eyePupilOffY_RNext = 3;
        }
        // 生气：怒视，瞳孔略向下
        if (angry)
        {
            eyePupilOffY_LNext = 2;
            eyePupilOffY_RNext = 2;
        }
        // 开心：眉开眼笑，瞳孔略向上
        if (happy)
        {
            eyePupilOffY_LNext = -2;
            eyePupilOffY_RNext = -2;
        }
        // 惊讶：瞳孔由 eyeSurprisedEnlargement 处理放大，不做偏移
        // 困倦：昏昏欲睡，瞳孔明显向下
        if (sleepy)
        {
            eyePupilOffY_LNext = 5;
            eyePupilOffY_RNext = 5;
        }
        // 邪恶：眯眼内斜视，瞳孔向内
        if (evil)
        {
            eyePupilOffX_LNext = -3;
            eyePupilOffX_RNext = 3;
            eyePupilSizeModNext = 2;
        }
        // 爱慕：花痴仰望，瞳孔向上
        if (loving)
        {
            eyePupilOffY_LNext = -3;
            eyePupilOffY_RNext = -3;
            eyePupilSizeModNext = 2;
        }

        // 表情 8~20 的瞳孔参数（互斥，覆盖上面 0~7 的设置）
        if (laughing)
        {
            // 大笑：瞳孔保持正常（默认零值）
        }
        else if (funny)
        {
            // 搞笑：瞳孔保持正常（默认零值）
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
            eyePupilOffX_LNext = 3;   // 瞳孔向右偏移
            eyePupilOffY_LNext = 4;   // 瞳孔向下偏移
            eyePupilOffX_RNext = 3;   // 瞳孔向右偏移
            eyePupilOffY_RNext = 4;   // 瞳孔向下偏移
        }
        else if (shocked)
        {
            // 震惊的瞳孔由下方 shocked 专用代码处理，无需 eyePupilSizeMod
        }
        else if (thinking)
        {
            eyePupilSizeModNext = 2;
            eyePupilOffX_LNext = 3;
            eyePupilOffY_LNext = -5;  // 左眼瞳孔上移更多
            eyePupilOffX_RNext = 3;
            eyePupilOffY_RNext = 3;   // 右眼瞳孔下移
        }
        else if (winking)
        {
            // 单眼眨眼：瞳孔保持正常（默认零值）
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
            eyePupilOffX_LNext = 3;   // 左眼瞳孔向右（向中间靠拢）
            eyePupilOffX_RNext = -3;  // 右眼瞳孔向左（向中间靠拢）
        }
        else if (confusedEmo)
        {
            eyePupilSizeModNext = 2;
            eyePupilOffX_LNext = 3;
            eyePupilOffX_RNext = -3;
        }
        // 其余 8~20 表情（laughing/funny/winking）瞳孔保持正常零值

        //==============================
        // 2. 平滑过渡计算（合并所有参数）
        //==============================
        eyeSurprisedEnlargement = (eyeSurprisedEnlargement + eyeSurprisedEnlargementNext) / 2;
        eyeSleepyReduction = (eyeSleepyReduction + eyeSleepyReductionNext) / 2;
        eyeEvilSlant = (eyeEvilSlant + eyeEvilSlantNext) / 2;
        eyeLovingOffset = (eyeLovingOffset + eyeLovingOffsetNext) / 2;
        eyelidsTiredHeight = (eyelidsTiredHeight + eyelidsTiredHeightNext) / 2;
        eyelidsAngryHeight = (eyelidsAngryHeight + eyelidsAngryHeightNext) / 2;
        eyelidsHappyBottomOffset = (eyelidsHappyBottomOffset + eyelidsHappyBottomOffsetNext) / 2;
        eyeLidExtraHeight = (eyeLidExtraHeight + eyeLidExtraHeightNext) / 2;
        eyeBottomLidExtra = (eyeBottomLidExtra + eyeBottomLidExtraNext) / 2;
        eyeLidExtraShape = eyeLidExtraShapeNext;   // 形状直接跟随目标值（不做均值，防止0-1之间卡住）
        eyeBottomLidShape = eyeBottomLidShapeNext; // 形状直接跟随目标值
        eyeLidExtraEyes = eyeLidExtraEyesNext;     // 遮罩目标眼直接跟随
        eyeBottomLidEyes = eyeBottomLidEyesNext;   // 遮罩目标眼直接跟随
        eyePupilSizeMod = (eyePupilSizeMod + eyePupilSizeModNext) / 2;
        eyePupilOffX_L = (eyePupilOffX_L + eyePupilOffX_LNext) / 2;
        eyePupilOffY_L = (eyePupilOffY_L + eyePupilOffY_LNext) / 2;
        eyePupilOffX_R = (eyePupilOffX_R + eyePupilOffX_RNext) / 2;
        eyePupilOffY_R = (eyePupilOffY_R + eyePupilOffY_RNext) / 2;
        eyelidsEvilHeight = (eyelidsEvilHeight + eyelidsEvilHeightNext) / 2;

        // 将表情特效应用到眼睛的绘制尺寸上（使用临时变量，不破坏动画插值状态）
        int drawEyeLx = eyeLx;
        int drawEyeLy = eyeLy + eyeVCenterFix;   // 眨眼压扁时保持垂直居中（补偿量，不改成员 eyeLy）
        int drawEyeRx = eyeRx;
        // ★ 2026-10-22 眨眼时两眼必须"以同一条中心线对称闭合"：
        //   eyeRy 已经按 (hL_default - hR_default)/2 对齐过中心线，所以这里各自用**自己**的默认高度补偿，
        //   闭合瞬间两个 drawEyeLy / drawEyeRy 算出来完全相同 → 两眼从上下两边一起往中间收。
        int drawEyeRy = eyeRy + (eyeRheightDefault - eyeRheightCurrent) / 2;
        int drawEyeLwidth = eyeLwidthCurrent;
        int drawEyeLheight = eyeLheightCurrent;
        int drawEyeRwidth = eyeRwidthCurrent;
        int drawEyeRheight = eyeRheightCurrent;

        // 惊讶：眼睛整体放大（宽高各增加 eyeSurprisedEnlargement 像素）
        if (!maskBuiltinFx && surprised && eyeSurprisedEnlargement > 0)
        {
            drawEyeLwidth += eyeSurprisedEnlargement;
            drawEyeRwidth += eyeSurprisedEnlargement;
            drawEyeLheight += eyeSurprisedEnlargement;
            drawEyeRheight += eyeSurprisedEnlargement;
            drawEyeLx -= eyeSurprisedEnlargement / 2;
            drawEyeRx -= eyeSurprisedEnlargement / 2;
            drawEyeLy -= eyeSurprisedEnlargement / 2;
            drawEyeRy -= eyeSurprisedEnlargement / 2;
        }
        // 震惊：超级放大，大圆角使眼球接近圆形
        if (!maskBuiltinFx && shocked)
        {
            int shockEnlarge = 6;
            drawEyeLwidth += shockEnlarge;
            drawEyeRwidth += shockEnlarge;
            drawEyeLheight += shockEnlarge;
            drawEyeRheight += shockEnlarge;
            drawEyeLx -= shockEnlarge / 2;
            drawEyeRx -= shockEnlarge / 2;
            drawEyeLy -= shockEnlarge / 2;
            drawEyeRy -= shockEnlarge / 2;
            eyeLborderRadiusCurrent = drawEyeLheight / 2;
            eyeRborderRadiusCurrent = drawEyeRheight / 2;
        }

        // 困倦：眼睛高度缩小（眼高减少 eyeSleepyReduction 像素）
        if (!maskBuiltinFx && sleepy && eyeSleepyReduction > 0)
        {
            drawEyeLheight -= eyeSleepyReduction;
            drawEyeRheight -= eyeSleepyReduction;
            drawEyeLy += eyeSleepyReduction / 2;
            drawEyeRy += eyeSleepyReduction / 2;
        }
        // 思考：右眼高度压低1/3（左眼高度正常）
        if (!maskBuiltinFx && thinking)
        {
            int rEyeReduction = drawEyeRheight / 3;
            drawEyeRheight -= rEyeReduction;
            drawEyeRy += rEyeReduction / 2;
        }
        // 搞笑：左眼放大、右眼缩小（大小眼效果）
        if (!maskBuiltinFx && silly)
        {
            int lEnlarge = drawEyeLwidth / 4;   // 左眼放大1/4
            drawEyeLwidth += lEnlarge;
            drawEyeLx -= lEnlarge / 2;
            drawEyeLheight += lEnlarge;
            drawEyeLy -= lEnlarge / 2;
            int rShrink = drawEyeRwidth / 5;    // 右眼缩小1/5
            drawEyeRwidth -= rShrink;
            drawEyeRx += rShrink / 2;
            drawEyeRheight -= rShrink;
            drawEyeRy += rShrink / 2;
        }
        // 尴尬：左右眼球高度都压低1/3
        if (!maskBuiltinFx && embarrassed)
        {
            int lReduction = drawEyeLheight / 3;
            drawEyeLheight -= lReduction;
            drawEyeLy += lReduction / 2;
            int rReduction = drawEyeRheight / 3;
            drawEyeRheight -= rReduction;
            drawEyeRy += rReduction / 2;
        }
        // 爱慕：眼球高度缩小1/3（即保留2/3），加下眼皮矩形遮罩
        if (!maskBuiltinFx && loving)
        {
            drawEyeLheight = drawEyeLheight * 2 / 3;
            drawEyeRheight = drawEyeRheight * 2 / 3;
            drawEyeLy += drawEyeLheight / 2;
            drawEyeRy += drawEyeRheight / 2;
        }
        // 眨眼调皮：左眼高度改为原来的2/3（右眼保持正常）
        if (!maskBuiltinFx && winking)
        {
            int lReduction = drawEyeLheight / 3;
            drawEyeLheight -= lReduction;
            drawEyeLy += lReduction / 2;
        }

        // ★ 2026-10-21 尺寸脉动：整只眼忽大忽小（呼吸/跳动），中心不动
        //   用 smoothstep 曲线（两端速度为 0）代替线性三角波，折返处不再突兀，
        //   视觉上和 caiyudog 的 EyeVariation 一样顺滑。
        if (sizePulse)
        {
            int period = sizePulsePeriodMs;
            if (period < 200) period = 200;
            int phase = (int)(millis() % period);
            double tp = 1.0 * phase / period;                            // 0..1
            double tri = (tp < 0.5) ? (tp * 2.0) : (2.0 - tp * 2.0);     // 0→1→0
            double smooth = tri * tri * (3.0 - 2.0 * tri);               // smoothstep
            int ampPx = drawEyeLheight * sizePulseAmpPct / 100;
            int delta = (int)(smooth * ampPx - ampPx / 2.0 + 0.5);       // -amp/2 .. +amp/2
            int dh = (sizePulseMode == 2) ? 0 : delta;
            int dw = (sizePulseMode == 1) ? 0 : delta;
            drawEyeLheight += dh;
            drawEyeRheight += dh;
            drawEyeLy -= dh / 2;
            drawEyeRy -= dh / 2;
            drawEyeLwidth += dw;
            drawEyeRwidth += dw;
            drawEyeLx -= dw / 2;
            drawEyeRx -= dw / 2;
        }

        // ★ 2026-10-21 独眼模式根治：
        //   上面这些表情特效会"凭空"给右眼加回宽度（惊讶 +8、震惊 +6…），
        //   而右眼的绘制虽然到处包了 if(!cyclops)，但任何一处漏写、或用 ±1 扩张的遮罩，
        //   都会在右眼位置留下一条竖线。这里在特效全部算完之后统一兜底：
        //   把右眼的几何彻底无效化并推到屏幕外，无论哪条分支漏了都画不出来。
        if (cyclops)
        {
            drawEyeRwidth = 0;
            drawEyeRheight = 0;
            drawEyeRx = screenWidth + 64;
            drawEyeRy = screenHeight + 64;
            // 独眼整体微调：眼球、上下遮罩、瞳孔、汗珠泪滴都基于这两个变量，所以一起平移
            drawEyeLx += cyclopsOffsetX;
            drawEyeLy += cyclopsOffsetY;
        }

        // ★ 2026-10-22 眼球整体位置偏移（cyclops 与普通表情都适用，叠加在 cyclops 微调之上）
        drawEyeLx += eyeOffsetX;
        drawEyeLy += eyeOffsetY;
        if (!cyclops)
        {
            drawEyeRx += eyeSplit ? eyeOffsetXR : eyeOffsetX;
            drawEyeRy += eyeSplit ? eyeOffsetYR : eyeOffsetY;
        }

        // ★ 2026-10-21 独眼微调（不是垂直居中补偿，那个在 drawEyeRy 里已经算过了）

        display->clearDisplay(); // 清空显示缓冲区，从空白屏幕开始

        // ★ 2026-10-21 眼型组合器 v2：主体 = 椭圆四角 + 上下独立圆角 + 上/下边缘斜率。
        //   圆角横向按眼宽、纵向按眼高缩放，所以同一个百分比能画出真正的椭圆弧
        //   （宽扁眼 → 浅弧；方眼 → 圆弧），这是"圆形/杏仁眼"表达力的来源。
        //   未开启 eyeShapeCustom（或参数全 0）时仍走原来的单个 fillRoundRect，逐像素不变。
        auto fillEyeBody = [&](int ex, int ey, int ew, int eh, int rNormal, bool right)
        {
            // ★ 2026-10-21 左右眼球分开编辑：右眼可以用自己的一套眼型/心形参数
            //   eyeSplit 关闭时 right 分支完全不走，逐像素仍是原来的外观。
            bool useR = eyeSplit && right;
            bool hEyes = useR ? heartEyesR : heartEyes;
            byte hLobe = useR ? heartLobePctR : heartLobePct;
            byte hGap = useR ? heartGapPctR : heartGapPct;
            byte hLobeY = useR ? heartLobeYPctR : heartLobeYPct;
            byte hTip = useR ? heartTipPctR : heartTipPct;
            byte rTopPct = useR ? eyeRadiusTopPctR : eyeRadiusTopPct;
            byte rBotPct = useR ? eyeRadiusBottomPctR : eyeRadiusBottomPct;
            // 斜率可以是负数（对称模式右眼就是负的），绝不能声明成 byte
            int sTopPct = useR ? eyeSlopeTopPctR : eyeSlopeTopPct;
            int sBotPct = useR ? eyeSlopeBottomPctR : eyeSlopeBottomPct;

            // ★ 2026-10-22 基础形状优先：选了椭圆/圆/三角/菱形就直接画完返回，
            //   圆角和斜率是"矩形细化"参数，对这些形状无意义。
            byte baseShape = useR ? eyeBaseShapeR : eyeBaseShape;
            if (baseShape >= 1)
            {
                int bcx = ex + ew / 2;
                int bcy = ey + eh / 2;
                if (baseShape == 1) // 椭圆
                {
                    display->fillEllipse(bcx, bcy, ew / 2, eh / 2, MAINCOLOR);
                }
                else if (baseShape == 2) // 正圆（取短边）
                {
                    int br = (ew < eh) ? (ew / 2) : (eh / 2);
                    display->fillEllipse(bcx, bcy, br, br, MAINCOLOR);
                }
                else if (baseShape == 3) // 三角·尖朝上
                {
                    // 用尖三角：圆角版的三个角内缩太多，30x28 的三角会被削成一小块
                    display->fillTriangle(ex, ey + eh, ex + ew, ey + eh, bcx, ey, MAINCOLOR);
                }
                else if (baseShape == 4) // 三角·尖朝下
                {
                    display->fillTriangle(ex, ey, ex + ew, ey, bcx, ey + eh, MAINCOLOR);
                }
                else // baseShape == 5  菱形
                {
                    display->fillTriangle(bcx, ey, ex, bcy, bcx, ey + eh, MAINCOLOR);
                    display->fillTriangle(bcx, ey, ex + ew, bcy, bcx, ey + eh, MAINCOLOR);
                }
                return;
            }

            // 心形眼：两瓣椭圆 + 一个三角，**三角底边自动等于两瓣外缘**，所以永远对齐无台阶
            //   heartLobePct  = 瓣半径（眼宽 %）
            //   heartGapPct   = 瓣中心到眼中心距离（眼宽 %，默认 = 瓣半径 → 两瓣相切）
            //   heartLobeYPct = 瓣中心相对眼中心的上移量（眼高 %）
            //   heartTipPct   = 尖端相对眼中心的下移量（眼高 %）
            if (hEyes)
            {
                int cx = ex + ew / 2;
                int cy = ey + eh / 2;
                int r = ew * hLobe / 100;
                int g = ew * hGap / 100;
                int lobeY = cy - eh * hLobeY / 100;
                int tipY = cy + eh * hTip / 100;
                if (eh < 6 || r < 2)
                {
                    display->fillRoundRect(ex, ey, ew, eh, rNormal, MAINCOLOR);
                    return;
                }
                // 两瓣必须重叠：圆心距 >= 半径时两圆只是相切甚至分离，
                // 光栅化后中间会留下一条 1px 裂缝（看着像心被劈开）。
                if (g < 0) g = 0;
                if (g >= r) g = r - 1;
                display->fillEllipse(cx - g, lobeY, r, r, MAINCOLOR);
                display->fillEllipse(cx + g, lobeY, r, r, MAINCOLOR);
                // 底边 = 瓣中心 ±(g + r)，正好落在两瓣最外侧；+1 覆盖椭圆光栅化的一像素误差
                int halfBase = g + r + 1;
                display->fillTriangle(cx - halfBase, lobeY, cx + halfBase, lobeY, cx, tipY, MAINCOLOR);
                return;
            }
            if (!eyeShapeCustom || (rTopPct == 0 && rBotPct == 0 && sTopPct == 0 && sBotPct == 0))
            {
                display->fillRoundRect(ex, ey, ew, eh, rNormal, MAINCOLOR);
                return;
            }
            int rtx = (rTopPct > 0) ? (ew * rTopPct / 100) : rNormal;
            int rty = (rTopPct > 0) ? (eh * rTopPct / 100) : rNormal;
            int rbx = (rBotPct > 0) ? (ew * rBotPct / 100) : rNormal;
            int rby = (rBotPct > 0) ? (eh * rBotPct / 100) : rNormal;
            display->fillEyeBody(ex, ey, ew, eh, rtx, rty, rbx, rby,
                                 ew * sTopPct / 100, ew * sBotPct / 100, MAINCOLOR);
        };

        // 绘制基本的眼睛（圆角矩形；开启组合器后按上面的形状合成）
        pupilSyncW = 0;
        pupilSyncH = 0;
        fillEyeBody(drawEyeLx, drawEyeLy, drawEyeLwidth, drawEyeLheight, eyeLborderRadiusCurrent, false); // 左眼
        if (!cyclops)
        {
            fillEyeBody(drawEyeRx, drawEyeRy, drawEyeRwidth, drawEyeRheight, eyeRborderRadiusCurrent, true); // 右眼
        }

        //==============================
        // 瞳孔绘制（基本瞳孔 + 8~20 调整）
        //==============================
        // 基础瞳孔大小（★ 2026-10-21：pupilSizePct>0 时按"眼睛短边×百分比"，默认仍为 12px）
        // ★ 2026-10-21 左右分开：右眼瞳孔大小/偏移完全独立。
        //   之前 right 分支里写的是 "eyeSplit && xxxR != 0" —— 只要右眼设 0 就会回落到左眼的值，
        //   于是"改左眼瞳孔，右眼也跟着动"。现在只要 eyeSplit 开着就无条件用右眼那套。
        auto calcPupilSize = [&](int shortSide, byte sizePct, bool isRight)
        {
            int sz = (sizePct > 0) ? (shortSide * sizePct / 100) : 12;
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
            // 眨眼时瞳孔跟着眼皮一起收（闭眼线上不留缺口）
            int cap = shortSide / 2;
            if (sz > cap)
                sz = cap;
            // 心形眼默认实心
            bool useR = isRight && eyeSplit && pupilSplit;
            bool hrt = useR ? heartEyesR : heartEyes;
            byte pct = useR ? pupilSizePctR : pupilSizePct;
            if (hrt && pct == 0)
                sz = 0;
            return sz;
        };
        int eyeShortSide = (drawEyeLwidth < drawEyeLheight) ? drawEyeLwidth : drawEyeLheight;
        int eyeShortSideR = (drawEyeRwidth < drawEyeRheight) ? drawEyeRwidth : drawEyeRheight;
        int basePupilSize = calcPupilSize(eyeShortSide, pupilSizePct, false);
        int basePupilSizeR = (eyeSplit && pupilSplit) ? calcPupilSize(eyeShortSideR, pupilSizePctR, true) : basePupilSize;
        if (!pupilSplit && eyeShortSideR > 3 && basePupilSizeR > eyeShortSideR - 2)
            basePupilSizeR = eyeShortSideR - 2;

        // 瞳孔附加偏移：按眼睛尺寸换算成像素（眼大偏得多、眼小偏得少）
        int pupilAddX = drawEyeLwidth * pupilOffXPct / 100;
        int pupilAddY = drawEyeLheight * pupilOffYPct / 100;
        // 右眼分开编辑时按右眼尺寸换算；同步时复用左眼的实际像素偏移。
        int pupilAddRX = (eyeSplit && pupilSplit) ? (drawEyeRwidth * pupilOffXPctR / 100) : pupilAddX;
        int pupilAddRY = (eyeSplit && pupilSplit) ? (drawEyeRheight * pupilOffYPctR / 100) : pupilAddY;
        int pupilMoveX = 0;
        int pupilMoveY = 0;
        double pupilPathS = 0;                                   // 左眼当前在 A→B 上的插值位置
        double pupilPathSR = 0;                                  // 右眼（未分开时与左眼相同）
        int pathLAx = 0, pathLAy = 0, pathLBx = 0, pathLBy = 0;  // 左眼 A/B 端点像素偏移
        int pathRAx = 0, pathRAy = 0, pathRBx = 0, pathRBy = 0;  // 右眼
        if (pupilMoveEnabled)
        {
            calcPupilPath(pupilPathX1Pct, pupilPathY1Pct, pupilPathX2Pct, pupilPathY2Pct,
                          pupilPathTravelMs, pupilPathHoldAMs, pupilPathHoldBMs, drawEyeLwidth, drawEyeLheight);
            pupilMoveX = pathCalcX;
            pupilMoveY = pathCalcY;
            pupilPathS = pathCalcS;
            pathLAx = (int)(pupilPathX1Pct * drawEyeLwidth / 100);
            pathLAy = (int)(pupilPathY1Pct * drawEyeLheight / 100);
            pathLBx = (int)(pupilPathX2Pct * drawEyeLwidth / 100);
            pathLBy = (int)(pupilPathY2Pct * drawEyeLheight / 100);
            pupilAddX = pupilMoveX;
            pupilAddY = pupilMoveY;
            if (pupilPathRSplit && eyeSplit && pupilSplit)
            {
                // 右眼走自己那条路径（位置 / 用时 / 停顿都能不同）
                calcPupilPath(pupilPathRX1Pct, pupilPathRY1Pct, pupilPathRX2Pct, pupilPathRY2Pct,
                              pupilPathRTravelMs, pupilPathRHoldAMs, pupilPathRHoldBMs, drawEyeRwidth, drawEyeRheight);
                pupilAddRX = pathCalcX;
                pupilAddRY = pathCalcY;
                pupilPathSR = pathCalcS;
                pathRAx = (int)(pupilPathRX1Pct * drawEyeRwidth / 100);
                pathRAy = (int)(pupilPathRY1Pct * drawEyeRheight / 100);
                pathRBx = (int)(pupilPathRX2Pct * drawEyeRwidth / 100);
                pathRBy = (int)(pupilPathRY2Pct * drawEyeRheight / 100);
            }
            else
            {
                // 右眼跟随左眼：同一套百分比，按右眼尺寸换算像素
                pathRAx = (int)(pupilPathX1Pct * drawEyeRwidth / 100);
                pathRAy = (int)(pupilPathY1Pct * drawEyeRheight / 100);
                pathRBx = (int)(pupilPathX2Pct * drawEyeRwidth / 100);
                pathRBy = (int)(pupilPathY2Pct * drawEyeRheight / 100);
                pupilPathSR = pupilPathS;
                if (eyeSplit && pupilSplit)
                {
                    int spanRX = pathRBx - pathRAx;
                    int spanRY = pathRBy - pathRAy;
                    pupilAddRX = pathRAx + (int)(spanRX * pupilPathS);
                    pupilAddRY = pathRAy + (int)(spanRY * pupilPathS);
                }
                else
                {
                    pupilAddRX = pupilMoveX;
                    pupilAddRY = pupilMoveY;
                }
            }
        }

        // 计算瞳孔位置（以眼睛中心为基准 + 表情自带偏移 + 手动附加偏移），随后钳制在眼球内
        int pupilLX = drawEyeLx + drawEyeLwidth / 2 - basePupilSize / 2 + eyePupilOffX_L + pupilAddX;
        int pupilLY = drawEyeLy + drawEyeLheight / 2 - basePupilSize / 2 + eyePupilOffY_L + pupilAddY;
        int pupilRX = drawEyeRx + drawEyeRwidth / 2 - basePupilSizeR / 2
                    + ((pupilSplit && eyeSplit) ? eyePupilOffX_R : eyePupilOffX_L) + pupilAddRX;
        int pupilRY = drawEyeRy + drawEyeRheight / 2 - basePupilSizeR / 2
                    + ((pupilSplit && eyeSplit) ? eyePupilOffY_R : eyePupilOffY_L) + pupilAddRY;

        // 钳制：像素级保证瞳孔整块落在眼球内部（留 1px 边，避免贴边糊死）
        auto clampPupilPos = [](int v, int eye_start, int eye_size, int pupil_size)
        {
            int lo = eye_start + 1;
            int hi = eye_start + eye_size - pupil_size - 1;
            if (hi < lo)
                return eye_start + (eye_size - pupil_size) / 2; // 放不下就居中
            if (v < lo)
                return lo;
            if (v > hi)
                return hi;
            return v;
        };
        auto pupilFitsEye = [&](int px, int py, int pw, int ph, int ex, int ey, int ew, int eh, bool right)
        {
            bool useR = right && eyeSplit;
            byte baseShape = useR ? eyeBaseShapeR : eyeBaseShape;
            bool heart = useR ? heartEyesR : heartEyes;
            auto insideEllipse = [](double x, double y, double cx, double cy, double rx, double ry)
            {
                if (rx <= 0 || ry <= 0) return false;
                double dx = (x - cx) / rx;
                double dy = (y - cy) / ry;
                return dx * dx + dy * dy <= 1.0;
            };
            auto insideTriangle = [](double px0, double py0, double ax, double ay, double bx, double by, double cx, double cy)
            {
                double d1 = (px0 - bx) * (ay - by) - (ax - bx) * (py0 - by);
                double d2 = (px0 - cx) * (by - cy) - (bx - cx) * (py0 - cy);
                double d3 = (px0 - ax) * (cy - ay) - (cx - ax) * (py0 - ay);
                bool neg = d1 < 0 || d2 < 0 || d3 < 0;
                bool pos = d1 > 0 || d2 > 0 || d3 > 0;
                return !(neg && pos);
            };
            int roundRadius = useR ? eyeRborderRadiusCurrent : eyeLborderRadiusCurrent;
            byte rTopPct = useR ? eyeRadiusTopPctR : eyeRadiusTopPct;
            byte rBotPct = useR ? eyeRadiusBottomPctR : eyeRadiusBottomPct;
            int sTopPct = useR ? eyeSlopeTopPctR : eyeSlopeTopPct;
            int sBotPct = useR ? eyeSlopeBottomPctR : eyeSlopeBottomPct;
            int heartLobe = useR ? heartLobePctR : heartLobePct;
            int heartGap = useR ? heartGapPctR : heartGapPct;
            int heartLobeY = useR ? heartLobeYPctR : heartLobeYPct;
            int heartTip = useR ? heartTipPctR : heartTipPct;
            int cx = ex + ew / 2;
            int cy = ey + eh / 2;
            if (baseShape == 1 || baseShape == 2)
            {
                int rx = (baseShape == 2) ? ((ew < eh) ? ew / 2 : eh / 2) : ew / 2;
                int ry = (baseShape == 2) ? rx : eh / 2;
                for (int yy = py; yy < py + ph; yy++)
                    for (int xx = px; xx < px + pw; xx++)
                        if (!insideEllipse(xx, yy, cx, cy, rx, ry)) return false;
                return true;
            }
            if (baseShape == 3 || baseShape == 4 || baseShape == 5)
            {
                for (int yy = py; yy < py + ph; yy++)
                    for (int xx = px; xx < px + pw; xx++)
                    {
                        bool inside = false;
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
                int r = ew * heartLobe / 100;
                int g = ew * heartGap / 100;
                int lobeY = cy - eh * heartLobeY / 100;
                int tipY = cy + eh * heartTip / 100;
                if (eh < 6 || r < 2) heart = false;
                else if (g >= r) g = r - 1;
                for (int yy = py; yy < py + ph; yy++)
                    for (int xx = px; xx < px + pw; xx++)
                    {
                        bool inside = !heart ||
                            insideEllipse(xx, yy, cx - g, lobeY, r, r) ||
                            insideEllipse(xx, yy, cx + g, lobeY, r, r) ||
                            insideTriangle(xx, yy, cx - (g + r + 1), lobeY,
                                           cx + (g + r + 1), lobeY, cx, tipY);
                        if (!inside) return false;
                    }
                return true;
            }
            bool custom = eyeShapeCustom && (rTopPct || rBotPct || sTopPct || sBotPct);
            int rtx = custom ? ((rTopPct > 0) ? ew * rTopPct / 100 : roundRadius) : roundRadius;
            int rty = custom ? ((rTopPct > 0) ? eh * rTopPct / 100 : roundRadius) : roundRadius;
            int rbx = custom ? ((rBotPct > 0) ? ew * rBotPct / 100 : roundRadius) : roundRadius;
            int rby = custom ? ((rBotPct > 0) ? eh * rBotPct / 100 : roundRadius) : roundRadius;
            if (rtx > ew / 2) rtx = ew / 2;
            if (rbx > ew / 2) rbx = ew / 2;
            if (rty > eh / 2) rty = eh / 2;
            if (rby > eh / 2) rby = eh / 2;
            if (custom && rty + rby > eh)
            {
                rty = rty * eh / (rty + rby);
                rby = rby * eh / (rty + rby > 0 ? (rty + rby) : 1);
            }
            int span = (ew > 1) ? ew - 1 : 1;
            int topSlope = ew * ((sTopPct >= 0) ? sTopPct : -sTopPct) / 100;
            int bottomSlope = ew * ((sBotPct >= 0) ? sBotPct : -sBotPct) / 100;
            for (int yy = py; yy < py + ph; yy++)
                for (int xx = px; xx < px + pw; xx++)
                {
                    int u = xx - ex;
                    int v = yy - ey;
                    int vt = 0, vb = eh - 1;
                    if (custom)
                    {
                        if (sTopPct > 0) vt = topSlope * u / span;
                        else if (sTopPct < 0) vt = topSlope * (span - u) / span;
                        if (sBotPct > 0) vb = eh - 1 - bottomSlope * u / span;
                        else if (sBotPct < 0) vb = eh - 1 + bottomSlope * (span - u) / span;
                    }
                    if (u < 0 || u >= ew || v < vt || v > vb) return false;
                    if (custom)
                    {
                        double q = 0;
                        if (rty > 0 && rtx > 0 && (v - vt) < rty)
                        {
                            int du = (u < rtx) ? (rtx - u) : ((u >= ew - rtx) ? (u - (ew - 1 - rtx)) : -1);
                            if (du >= 0)
                            {
                                int dv = rty - (v - vt);
                                q = (double)du * du / (rtx * rtx) + (double)dv * dv / (rty * rty);
                                if (q > 1.0) return false;
                            }
                        }
                        if (rby > 0 && rbx > 0 && (vb - v) < rby)
                        {
                            int du = (u < rbx) ? (rbx - u) : ((u >= ew - rbx) ? (u - (ew - 1 - rbx)) : -1);
                            if (du >= 0)
                            {
                                int dv = rby - (vb - v);
                                q = (double)du * du / (rbx * rbx) + (double)dv * dv / (rby * rby);
                                if (q > 1.0) return false;
                            }
                        }
                    }
                    else if (roundRadius > 0)
                    {
                        int r = roundRadius;
                        if (r > ew / 2) r = ew / 2;
                        if (r > eh / 2) r = eh / 2;
                        int dx = (u < r) ? (r - u) : ((u >= ew - r) ? (u - (ew - 1 - r)) : 0);
                        int dy = (v < r) ? (r - v) : ((v >= eh - r) ? (v - (eh - 1 - r)) : 0);
                        if (dx > 0 && dy > 0 && dx * dx + dy * dy > r * r) return false;
                    }
                }
            return true;
        };
        if (!cyclops)
        {
            pupilRX = clampPupilPos(pupilRX, drawEyeRx, drawEyeRwidth, basePupilSizeR);
            pupilRY = clampPupilPos(pupilRY, drawEyeRy, drawEyeRheight, basePupilSizeR);
        }
        pupilLX = clampPupilPos(pupilLX, drawEyeLx, drawEyeLwidth, basePupilSize);
        pupilLY = clampPupilPos(pupilLY, drawEyeLy, drawEyeLheight, basePupilSize);

        // ★ 2026-10-21 瞳孔形状：0=圆角矩形(原库) 1=椭圆 2=方形；宽/高可按眼睛百分比单独设
        auto fillPupilShape = [&](int px, int py, int sz, int rad, int ex, int ey, int ew, int eh, bool right)
        {
            // ★ 2026-10-21 左右眼球分开编辑：右眼可以用自己的一套瞳孔参数
            bool useR = eyeSplit && pupilSplit && right;
            byte pShape = useR ? pupilShapeR : pupilShape;
            byte pWPct = useR ? pupilWPctR : pupilWPct;
            byte pHPct = useR ? pupilHPctR : pupilHPct;
            byte pRadPct = useR ? pupilRadiusPctR : pupilRadiusPct;

            int pw = sz;
            int ph = sz;
            int sizeRefW = (right && !pupilSplit) ? drawEyeLwidth : ew;
            int sizeRefH = (right && !pupilSplit) ? drawEyeLheight : eh;
            // 瞳孔宽高/形状不再依赖「自定义眼型」总开关，单独就能生效
            if (pWPct > 0) pw = sizeRefW * pWPct / 100;
            if (pHPct > 0) ph = sizeRefH * pHPct / 100;
            // ★ 2026-10-21 瞳孔自己的尺寸跳动（和眼球整体脉动完全独立，各有各的相位/周期）
            if (pupilPulse)
            {
                int pperiod = pupilPulsePeriodMs;
                if (pperiod < 200) pperiod = 200;
                int pphase = (int)(millis() % pperiod);
                double ptp = 1.0 * pphase / pperiod;
                double ptri = (ptp < 0.5) ? (ptp * 2.0) : (2.0 - ptp * 2.0);
                double psmooth = ptri * ptri * (3.0 - 2.0 * ptri);
                int pampW = pw * pupilPulseAmpPct / 100;
                int pampH = ph * pupilPulseAmpPct / 100;
                int pdw = (pupilPulseMode == 1) ? 0 : (int)(psmooth * pampW - pampW / 2.0 + 0.5);
                int pdh = (pupilPulseMode == 2) ? 0 : (int)(psmooth * pampH - pampH / 2.0 + 0.5);
                pw += pdw;
                ph += pdh;
            }
            if (right && !pupilSplit)
            {
                int maxW = (ew > 2) ? (ew - 2) : 1;
                int maxH = (eh > 2) ? (eh - 2) : 1;
                if (pw > maxW) pw = maxW;
                if (ph > maxH) ph = maxH;
            }
            if (pw < 1) pw = 1;
            if (ph < 1) ph = 1;
            // 眨眼/闭眼时眼睛被压成一条细线（眼高 < 14），此时瞳孔必须一起闭上，
            // 否则会在闭眼线上挖出缺口 —— 视觉上就是"瞳孔露出来了"。
            // 正常表情眼高都 >= 20，所以这个阈值只在眨眼动画里生效。
            if (ew < 9 || eh < 14) return;
            if (pw < 2 || ph < 2) return;
            // 以原方形瞳孔中心为基准重算，再钳制进眼球
            int px2 = px + sz / 2 - pw / 2;
            int py2 = py + sz / 2 - ph / 2;
            px2 = clampPupilPos(px2, ex, ew, pw);
            py2 = clampPupilPos(py2, ey, eh, ph);
            if (pupilMoveEnabled)
            {
                // 眼球形状凸，只要两个端点都能容纳，中间的插值位置就必然在眼眶内。
                // 为了忠实于用户设的两点，先按端点缩小瞳孔（最多缩到 60%）；
                // 缩到下限仍放不下时，才把端点沿「眼球中心 → 端点」方向拉回眼眶内。
                bool useRPath = eyeSplit && pupilSplit && right;
                int lmOffX = useRPath ? eyePupilOffX_R : eyePupilOffX_L;
                int lmOffY = useRPath ? eyePupilOffY_R : eyePupilOffY_L;
                int lmAx = useRPath ? pathRAx : pathLAx;
                int lmAy = useRPath ? pathRAy : pathLAy;
                int lmBx = useRPath ? pathRBx : pathLBx;
                int lmBy = useRPath ? pathRBy : pathLBy;
                // ★ 同步模式（右瞳孔复用左瞳孔）下两眼必须一样大：
                //   左眼按自己眼型算出最终尺寸后存起来，右眼直接照抄，
                //   否则右眼会按自己的镜像眼型再收缩一遍，出现"左小右大"。
                bool syncSize = eyeSplit && !pupilSplit;
                bool reuseSize = syncSize && right && pupilSyncW > 0;
                if (reuseSize)
                {
                    pw = pupilSyncW;
                    ph = pupilSyncH;
                }
                int centerX = ex + ew / 2 - pw / 2;
                int centerY = ey + eh / 2 - ph / 2;
                if (!reuseSize)
                {
                    while (pw > 3 && ph > 3 && !pupilFitsEye(centerX, centerY, pw, ph, ex, ey, ew, eh, right))
                    {
                        pw--;
                        ph--;
                        centerX = ex + ew / 2 - pw / 2;
                        centerY = ey + eh / 2 - ph / 2;
                    }
                    if (pw <= 3 || ph <= 3) return;
                    if (!pupilFitsEye(centerX, centerY, pw, ph, ex, ey, ew, eh, right)) return;
                    int minW = pw * 75 / 100;
                    if (minW < 3) minW = 3;
                    int fitTry = 0;
                    while (pw > minW && ph > minW && fitTry < 80)
                    {
                        centerX = ex + ew / 2 - pw / 2;
                        centerY = ey + eh / 2 - ph / 2;
                        int testAx = centerX + lmOffX + lmAx;
                        int testAy = centerY + lmOffY + lmAy;
                        int testBx = centerX + lmOffX + lmBx;
                        int testBy = centerY + lmOffY + lmBy;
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
                    // 照抄左眼尺寸；只有连居中都放不下（极端眼型）才为右眼缩一点
                    int reuseTry = 0;
                    while (pw > 3 && ph > 3 && reuseTry < 48 &&
                           !pupilFitsEye(centerX, centerY, pw, ph, ex, ey, ew, eh, right))
                    {
                        pw--;
                        ph--;
                        centerX = ex + ew / 2 - pw / 2;
                        centerY = ey + eh / 2 - ph / 2;
                        reuseTry++;
                    }
                    if (pw <= 3 || ph <= 3) return;
                }
                centerX = ex + ew / 2 - pw / 2;
                centerY = ey + eh / 2 - ph / 2;
                if (!pupilFitsEye(centerX, centerY, pw, ph, ex, ey, ew, eh, right)) return;
                if (syncSize && !right)
                {
                    pupilSyncW = pw;
                    pupilSyncH = ph;
                }
                int endAx = centerX + lmOffX + lmAx;
                int endAy = centerY + lmOffY + lmAy;
                int endBx = centerX + lmOffX + lmBx;
                int endBy = centerY + lmOffY + lmBy;
                if (!pupilFitsEye(endAx, endAy, pw, ph, ex, ey, ew, eh, right))
                {
                    double lo = 0, hi = 1;
                    for (int i = 0; i < 10; i++)
                    {
                        double t = (lo + hi) / 2.0;
                        int testX = centerX + (int)((endAx - centerX) * t);
                        int testY = centerY + (int)((endAy - centerY) * t);
                        if (pupilFitsEye(testX, testY, pw, ph, ex, ey, ew, eh, right)) lo = t;
                        else hi = t;
                    }
                    endAx = centerX + (int)((endAx - centerX) * lo);
                    endAy = centerY + (int)((endAy - centerY) * lo);
                }
                if (!pupilFitsEye(endBx, endBy, pw, ph, ex, ey, ew, eh, right))
                {
                    double lo = 0, hi = 1;
                    for (int i = 0; i < 10; i++)
                    {
                        double t = (lo + hi) / 2.0;
                        int testX = centerX + (int)((endBx - centerX) * t);
                        int testY = centerY + (int)((endBy - centerY) * t);
                        if (pupilFitsEye(testX, testY, pw, ph, ex, ey, ew, eh, right)) lo = t;
                        else hi = t;
                    }
                    endBx = centerX + (int)((endBx - centerX) * lo);
                    endBy = centerY + (int)((endBy - centerY) * lo);
                }
                int spanX = endBx - endAx;
                int spanY = endBy - endAy;
                double adjX = (spanX >= 0) ? 0.5 : -0.5;
                double adjY = (spanY >= 0) ? 0.5 : -0.5;
                double pathSThis = useRPath ? pupilPathSR : pupilPathS;
                px2 = endAx + (int)(spanX * pathSThis + adjX);
                py2 = endAy + (int)(spanY * pathSThis + adjY);
                if (!pupilFitsEye(px2, py2, pw, ph, ex, ey, ew, eh, right))
                {
                    px2 = centerX;
                    py2 = centerY;
                }
            }

            // 圆角半径：任何有棱角的形状（圆角矩形/方形/三角）都能用，占瞳孔宽 %
            //   注意：pShape==0 且没设百分比时沿用原库 rad（不钳制），保持和原库逐像素一致
            int rr = 0;
            if (pRadPct > 0)
                rr = pw * pRadPct / 100;
            else if (pShape == 0)
                rr = rad;

            int shape = pShape;

            switch (shape)
            {
            case 1: // 椭圆
                fillPupilEllipseRows(px2, py2, pw, ph);
                break;
            case 3: // 三角：尖朝上
            {
                int r3 = (pRadPct > 0) ? (pw * pRadPct / 100) : 0;
                fillRoundTriangle(px2 + pw / 2, py2, px2 + pw - 1, py2 + ph - 1, px2, py2 + ph - 1, r3, BGCOLOR);
                break;
            }
            case 4: // 三角：尖朝下
            {
                int r4 = (pRadPct > 0) ? (pw * pRadPct / 100) : 0;
                fillRoundTriangle(px2 + pw / 2, py2 + ph - 1, px2, py2, px2 + pw - 1, py2, r4, BGCOLOR);
                break;
            }
            case 5: // 扇形：上半圆
                fillPupilHalfEllipseRows(px2, py2, pw, ph, true);
                break;
            case 6: // 扇形：下半圆
                fillPupilHalfEllipseRows(px2, py2, pw, ph, false);
                break;
            case 7: // 心形
            {
                int r = pw / 4;
                if (r < 2 || ph < 6)
                {
                    display->fillRoundRect(px2, py2, pw, ph, rr, BGCOLOR);
                    break;
                }
                int cxh = px2 + pw / 2;
                int lobeY = py2 + ph / 4;
                display->fillEllipse(cxh - r, lobeY, r, r, BGCOLOR);
                display->fillEllipse(cxh + r, lobeY, r, r, BGCOLOR);
                display->fillTriangle(cxh - (2 * r + 1), lobeY, cxh + (2 * r + 1), lobeY,
                                      cxh, py2 + ph - 1, BGCOLOR);
                break;
            }
            default: // 0=圆角矩形 2=方形
                display->fillRoundRect(px2, py2, pw, ph, rr, BGCOLOR);
                break;
            }
        };

        // 绘制瞳孔（左眼始终绘制，右眼仅在非独眼模式绘制）
        auto drawPupilL = [&](int sz, int r)
        {
            fillPupilShape(pupilLX, pupilLY, sz, r, drawEyeLx, drawEyeLy, drawEyeLwidth, drawEyeLheight, false);
        };
        auto drawPupilR = [&](int sz, int r)
        {
            if (!cyclops)
                fillPupilShape(pupilRX, pupilRY, sz, r, drawEyeRx, drawEyeRy, drawEyeRwidth, drawEyeRheight, true);
        };

        // 如果是震惊（shocked），瞳孔极小
        if (shocked)
        {
            int tinyPupil = 6;
            drawPupilL(tinyPupil, tinyPupil / 2);
            drawPupilR(tinyPupil, tinyPupil / 2);
        }
        // 如果是惊讶，用大空洞
        else if (surprised && eyeSurprisedEnlargement > 0)
        {
            drawPupilL(basePupilSize, basePupilSize / 2);
            drawPupilR(basePupilSizeR, basePupilSizeR / 2);
        }
        else
        {
            // 正常瞳孔。左右眼各用各的尺寸（分开编辑时两眼可以一大一小）
            if (basePupilSize > 0)
            {
                int radius = basePupilSize / 2;
                if (radius < 1)
                    radius = 1;
                drawPupilL(basePupilSize, radius);
            }
            if (basePupilSizeR > 0)
            {
                int radiusR = basePupilSizeR / 2;
                if (radiusR < 1)
                    radiusR = 1;
                drawPupilR(basePupilSizeR, radiusR);
            }
        }

        // 绘制疲惫的上眼皮（圆角矩形遮罩，从上向下遮盖）
        if (eyelidsTiredHeight > 0 && lidTopMode == 255 && (!lidSplit || lidTopModeR == 255))
        {
            if (!cyclops)
            {
                // 左眼矩形上遮罩
                display->fillRoundRect(
                    drawEyeLx - 1,
                    drawEyeLy - 1,
                    drawEyeLwidth + 2,
                    eyelidsTiredHeight + 2,
                    eyeLborderRadiusCurrent,
                    BGCOLOR);
                // 右眼矩形上遮罩
                display->fillRoundRect(
                    drawEyeRx - 1,
                    drawEyeRy - 1,
                    drawEyeRwidth + 2,
                    eyelidsTiredHeight + 2,
                    eyeRborderRadiusCurrent,
                    BGCOLOR);
            }
            else
            {
                // 独眼模式矩形遮罩
                display->fillRoundRect(
                    drawEyeLx - 1,
                    drawEyeLy - 1,
                    drawEyeLwidth + 2,
                    eyelidsTiredHeight + 2,
                    eyeLborderRadiusCurrent,
                    BGCOLOR);
            }
        }
        // 绘制生气的上眼皮（三角形，方向相反）
        if (eyelidsAngryHeight > 0 && lidTopMode == 255 && (!lidSplit || lidTopModeR == 255))
        {
            if (!cyclops)
            {
                // 原有双眼逻辑不动，保留原版
                display->fillTriangle(drawEyeLx, drawEyeLy - 1, drawEyeLx + drawEyeLwidth, drawEyeLy - 1, drawEyeLx + drawEyeLwidth, drawEyeLy + eyelidsAngryHeight - 1, BGCOLOR);
                display->fillTriangle(drawEyeRx - 1, drawEyeRy - 1, drawEyeRx + drawEyeRwidth - 1, drawEyeRy - 1, drawEyeRx - 1, drawEyeRy + eyelidsAngryHeight - 1, BGCOLOR);
            }
            else
            {
                // ========== 修改点：左右两个对称三角，中线贴合 ==========
                // 左三角：左顶 → 中点顶 → 中点下尖
                display->fillTriangle(
                    drawEyeLx - 1,
                    drawEyeLy - 2,
                    drawEyeLx + drawEyeLwidth / 2 - 1,
                    drawEyeLy - 2,
                    drawEyeLx + drawEyeLwidth / 2 - 1,
                    drawEyeLy + eyelidsAngryHeight - 2,
                    BGCOLOR);
                // 右对称三角：右顶 → 中点顶 → 中点下尖（和左三角中线完全贴合拼接）
                display->fillTriangle(
                    drawEyeLx + drawEyeLwidth - 1,
                    drawEyeLy - 2,
                    drawEyeLx + drawEyeLwidth / 2 - 1,
                    drawEyeLy - 2,
                    drawEyeLx + drawEyeLwidth / 2 - 1,
                    drawEyeLy + eyelidsAngryHeight - 2,
                    BGCOLOR);
            }
        }
        // 绘制开心的下眼皮（圆角矩形覆盖下半部分）
        if (eyelidsHappyBottomOffset > 0 && lidBottomMode == 255 && (!lidSplit || lidBottomModeR == 255))
        {
            if (!cyclops)
            {
                display->fillRoundRect(drawEyeLx - 1, (drawEyeLy + drawEyeLheight) - eyelidsHappyBottomOffset + 1,
                                       drawEyeLwidth + 2, drawEyeLheight, eyeLborderRadiusCurrent, BGCOLOR);
                display->fillRoundRect(drawEyeRx - 1, (drawEyeRy + drawEyeRheight) - eyelidsHappyBottomOffset + 1,
                                       drawEyeRwidth + 2, drawEyeRheight, eyeRborderRadiusCurrent, BGCOLOR);
            }
            else
            {
                display->fillRoundRect(drawEyeLx - 1, (drawEyeLy + drawEyeLheight) - eyelidsHappyBottomOffset + 1,
                                       drawEyeLwidth + 2, drawEyeLheight, eyeLborderRadiusCurrent, BGCOLOR);
            }
        }

        //==============================
        // 8~20 新增情绪：额外上眼皮遮罩（三角形/圆角矩形，由 shape/eyes 类型决定）
        //==============================
        if (eyeLidExtraHeight > 0 && lidTopMode == 255 && (!lidSplit || lidTopModeR == 255))
        {
            if (!cyclops)
            {
                if (eyeLidExtraEyes == 3 || eyeLidExtraEyes == 1)
                {
                    if (eyeLidExtraShape == SHAPE_TRIANGLE)
                    {
                        // thinking 左眼三角形反一下，使内侧遮罩多、外侧遮罩少
                        if (thinking)
                            display->fillTriangle(drawEyeLx - 2, drawEyeLy - 1,
                                                   drawEyeLx + drawEyeLwidth - 1, drawEyeLy - 1,
                                                   drawEyeLx + drawEyeLwidth, drawEyeLy + eyeLidExtraHeight - 1, BGCOLOR);
                        else
                            display->fillTriangle(drawEyeLx - 2, drawEyeLy - 1,
                                                   drawEyeLx + drawEyeLwidth - 1, drawEyeLy - 1,
                                                   drawEyeLx - 2, drawEyeLy + eyeLidExtraHeight - 1, BGCOLOR);
                    }
                    else
                        display->fillRoundRect(drawEyeLx - 2, drawEyeLy - 1, drawEyeLwidth + 4, eyeLidExtraHeight + 2, eyeLborderRadiusCurrent, BGCOLOR);
                }
                if (eyeLidExtraEyes == 3 || eyeLidExtraEyes == 2)
                {
                    if (eyeLidExtraShape == SHAPE_TRIANGLE)
                    {
                        // kissy/thinking 右眼三角形反一下，让内眼角变窄（外眼角保持不变）
                        if (kissy || thinking)
                            display->fillTriangle(drawEyeRx - 1, drawEyeRy - 1,
                                                  drawEyeRx + drawEyeRwidth + 1, drawEyeRy - 1,
                                                  drawEyeRx , drawEyeRy + eyeLidExtraHeight - 1, BGCOLOR);
                        else
                            display->fillTriangle(drawEyeRx - 1, drawEyeRy - 1,
                                                  drawEyeRx + drawEyeRwidth + 1, drawEyeRy - 1,
                                                  drawEyeRx + drawEyeRwidth , drawEyeRy + eyeLidExtraHeight - 1, BGCOLOR);
                    }
                    else
                        display->fillRoundRect(drawEyeRx - 2, drawEyeRy - 1, drawEyeRwidth + 4, eyeLidExtraHeight + 2, eyeRborderRadiusCurrent, BGCOLOR);
                }
            }
            else
            {
                // 独眼模式：仅左眼
                if (eyeLidExtraEyes == 3 || eyeLidExtraEyes == 1)
                {
                    if (eyeLidExtraShape == SHAPE_TRIANGLE)
                        // ★ 三角形遮罩向外扩 2px（和矩形分支的 -2/+4 对齐）：
                        //   顶点正好落在眼角时，光栅化在 x=ex 这一列只画顶点，中间整列会漏白，
                        //   独眼放大后眼角不再被圆角盖住，就会露出"多出来的一条竖线"。
                        display->fillTriangle(drawEyeLx - 2, drawEyeLy - 1,
                                              drawEyeLx + drawEyeLwidth + 2, drawEyeLy - 1,
                                              drawEyeLx - 2, drawEyeLy + eyeLidExtraHeight - 1, BGCOLOR);
                    else
                        display->fillRoundRect(drawEyeLx - 2, drawEyeLy - 1, drawEyeLwidth + 4, eyeLidExtraHeight + 2, eyeLborderRadiusCurrent, BGCOLOR);
                }
            }
        }

        //==============================
        // 8~20 新增情绪：额外下眼皮遮罩（圆角矩形/三角形，由 shape/eyes 类型决定）
        //==============================
        if (eyeBottomLidExtra > 0 && lidBottomMode == 255 && (!lidSplit || lidBottomModeR == 255))
        {
            if (!cyclops)
            {
                if (eyeBottomLidEyes == 3 || eyeBottomLidEyes == 1)
                {
                    if (eyeBottomLidShape == SHAPE_TRIANGLE)
                        display->fillTriangle(drawEyeLx, drawEyeLy + drawEyeLheight + 1,
                                              drawEyeLx + drawEyeLwidth, drawEyeLy + drawEyeLheight + 1,
                                              drawEyeLx, drawEyeLy + drawEyeLheight - eyeBottomLidExtra + 1, BGCOLOR);
                    else
                        display->fillRoundRect(drawEyeLx - 1, (drawEyeLy + drawEyeLheight) - eyeBottomLidExtra + 1,
                                               drawEyeLwidth + 2, eyeBottomLidExtra + 2, eyeLborderRadiusCurrent, BGCOLOR);
                }
                if (eyeBottomLidEyes == 3 || eyeBottomLidEyes == 2)
                {
                    if (eyeBottomLidShape == SHAPE_TRIANGLE)
                        display->fillTriangle(drawEyeRx - 1, drawEyeRy + drawEyeRheight + 1,
                                              drawEyeRx + drawEyeRwidth - 1, drawEyeRy + drawEyeRheight + 1,
                                              drawEyeRx + drawEyeRwidth - 1, drawEyeRy + drawEyeRheight - eyeBottomLidExtra + 1, BGCOLOR);
                    else
                        display->fillRoundRect(drawEyeRx - 1, (drawEyeRy + drawEyeRheight) - eyeBottomLidExtra + 1,
                                               drawEyeRwidth + 2, eyeBottomLidExtra + 2, eyeRborderRadiusCurrent, BGCOLOR);
                }
            }
            else
            {
                // 独眼模式：仅左眼
                if (eyeBottomLidEyes == 3 || eyeBottomLidEyes == 1)
                {
                    if (eyeBottomLidShape == SHAPE_TRIANGLE)
                        display->fillTriangle(drawEyeLx - 2, drawEyeLy + drawEyeLheight + 1,
                                              drawEyeLx + drawEyeLwidth + 2, drawEyeLy + drawEyeLheight + 1,
                                              drawEyeLx - 2, drawEyeLy + drawEyeLheight - eyeBottomLidExtra + 1, BGCOLOR);
                    else
                        display->fillRoundRect(drawEyeLx - 2, (drawEyeLy + drawEyeLheight) - eyeBottomLidExtra + 1,
                                               drawEyeLwidth + 4, eyeBottomLidExtra + 2, eyeLborderRadiusCurrent, BGCOLOR);
                }
            }
        }

        // ★ 2026-10-21 自由遮罩：形状(三角/矩形/椭圆) + 宽高 + 任意平移。
        //   mode != 255 时会**接管**该侧遮罩（表情自带的同类遮罩已经不再绘制），
        //   所以每个表情的上下遮罩都能单独摆位置、改大小、换形状。
        auto drawLidMask = [&](int ex, int ey, int ew, int eh, byte mode, byte wPct, byte hPct, int dxPct, int dyPct, byte radPct, bool isTop)
        {
            if (mode < 1 || mode > 9)
                return;
            int w = ew * wPct / 100;
            int h = eh * hPct / 100;
            if (w < 1) w = 1;
            if (h < 1) h = 1;
            int cx = ex + ew / 2 + ew * dxPct / 100;
            int cy = ey + eh / 2 + eh * dyPct / 100;
            // 圆角半径按遮罩短边算，最多到短边的一半（再大就是胶囊/椭圆了）
            int shortSide = (w < h) ? w : h;
            int rr = shortSide * radPct / 100;
            if (rr > shortSide / 2) rr = shortSide / 2;
            if (mode == 2) // 矩形（可圆角）
            {
                display->fillRoundRect(cx - w / 2, cy - h / 2, w, h, rr, BGCOLOR);
                if (rr > 0)
                {
                    // 圆角只保留在"朝眼睛"的那条边上：
                    // 外侧那半边补回直角，否则遮罩外侧两角会漏出眼睛的角（屏幕上多两个白点）
                    if (isTop)
                        display->fillRoundRect(cx - w / 2, cy - h / 2, w, h / 2 + 1, 0, BGCOLOR);
                    else
                        display->fillRoundRect(cx - w / 2, cy, w, h / 2 + 1, 0, BGCOLOR);
                }
            }
            else if (mode == 3) // 椭圆（本来无角，圆角参数不参与）
            {
                display->fillEllipse(cx, cy, w / 2, h / 2, BGCOLOR);
            }
            else if (mode == 1) // 三角：上遮罩尖朝下，下遮罩尖朝上（可圆角）
            {
                if (isTop)
                    fillRoundTriangle(cx - w / 2, cy - h / 2, cx + w / 2, cy - h / 2, cx, cy + h / 2, rr, BGCOLOR);
                else
                    fillRoundTriangle(cx - w / 2, cy + h / 2, cx + w / 2, cy + h / 2, cx, cy - h / 2, rr, BGCOLOR);
            }
            // ★ 2026-10-22 三角遮罩扩展：原来只有"尖朝下/尖朝上"一种，做不出侧向造型。
            //   顶点顺序统一保持顺时针（和 mode 1 一致），fillRoundTriangle 的内缩三角
            //   按绕向算重心，顺序乱了会把圆角翻到外侧。
            else if (mode == 4) // 三角·尖朝左 ◀
            {
                fillRoundTriangle(cx + w / 2, cy - h / 2, cx + w / 2, cy + h / 2, cx - w / 2, cy, rr, BGCOLOR);
            }
            else if (mode == 5) // 三角·尖朝右 ▶
            {
                fillRoundTriangle(cx - w / 2, cy - h / 2, cx + w / 2, cy, cx - w / 2, cy + h / 2, rr, BGCOLOR);
            }
            else if (mode == 6) // 直角三角·直角在左上 ◤
            {
                fillRoundTriangle(cx - w / 2, cy - h / 2, cx + w / 2, cy - h / 2, cx - w / 2, cy + h / 2, rr, BGCOLOR);
            }
            else if (mode == 7) // 直角三角·直角在右上 ◥
            {
                fillRoundTriangle(cx - w / 2, cy - h / 2, cx + w / 2, cy - h / 2, cx + w / 2, cy + h / 2, rr, BGCOLOR);
            }
            else if (mode == 8) // 直角三角·直角在左下 ◣
            {
                fillRoundTriangle(cx - w / 2, cy + h / 2, cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2, rr, BGCOLOR);
            }
            else // mode == 9  直角三角·直角在右下 ◢
            {
                fillRoundTriangle(cx + w / 2, cy + h / 2, cx + w / 2, cy - h / 2, cx - w / 2, cy + h / 2, rr, BGCOLOR);
            }
        };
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

        // 添加汗珠
        if (sweat)
        {
            // 汗滴 1 -> 左侧区域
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
            if (sweat1YPos <= sweat1YPosMax / 2)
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
            display->fillRoundRect(sweat1XPos, sweat1YPos, sweat1Width, sweat1Height, sweatBorderradius, MAINCOLOR);

            // 汗滴 2 -> 中间区域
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
            if (sweat2YPos <= sweat2YPosMax / 2)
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
            display->fillRoundRect(sweat2XPos, sweat2YPos, sweat2Width, sweat2Height, sweatBorderradius, MAINCOLOR);

            // 汗滴 3 -> 右侧区域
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
            if (sweat3YPos <= sweat3YPosMax / 2)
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
            display->fillRoundRect(sweat3XPos, sweat3YPos, sweat3Width, sweat3Height, sweatBorderradius, MAINCOLOR);
        }

        // 添加泪滴（完全跟随眼球：X 每帧按眼球位置重算，Y = 眼球底边 + 下落偏移）
        if (tear)
        {
            // 左眼泪滴
            tearL_X = drawEyeLx + drawEyeLwidth / 2 - tearL_Width / 2; // 左眼水平居中
            if (tearL_Fall < 0 || tearL_Fall > tearL_FallMax)
            {
                tearL_Fall = 0;
                tearL_FallMax = random(12) + 10;                    // 下落 10~22 像素
                tearL_Width = 2;
                tearL_Height = 3;
            }
            else
            {
                tearL_Fall += 0.5;
            }
            // 前半程放大，后半程缩小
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
            // 起点始终是"当前眼球底边" → 眼球上下漂移时泪滴跟着走
            tearL_Y = drawEyeLy + drawEyeLheight + 1 + tearL_Fall;
            tearL_StartY = drawEyeLy + drawEyeLheight + 1;
            tearL_YMax = (int)(tearL_StartY + tearL_FallMax);
            // 确保泪滴至少 1 像素宽高，否则 fillRoundRect 传 int 参数截断为 0 就画不出来
            if (tearL_Width < 1) tearL_Width = 1;
            if (tearL_Height < 1) tearL_Height = 1;
            display->fillRoundRect(tearL_X, tearL_Y, tearL_Width, tearL_Height, tearBorderradius, MAINCOLOR);

            // 右眼泪滴（非独眼模式）
            if (!cyclops)
            {
                tearR_X = drawEyeRx + drawEyeRwidth / 2 - tearR_Width / 2; // 右眼水平居中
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
                tearR_YMax = (int)(tearR_StartY + tearR_FallMax);
                if (tearR_Width < 1) tearR_Width = 1;
                if (tearR_Height < 1) tearR_Height = 1;
                display->fillRoundRect(tearR_X, tearR_Y, tearR_Width, tearR_Height, tearBorderradius, MAINCOLOR);
            }
        }

        // 惊讶/困倦：保留的原有瞳孔效果（有重叠时瞳孔已在上面的统一逻辑处理了，这里跳过原有重复绘制）
        // 注意：原有的惊讶瞳孔绘制已移到上面的统一瞳孔逻辑中，避免重复

        // 困倦：绘制半闭合的眼皮（用户接管遮罩时跳过）
        if (sleepy && eyeSleepyReduction > 0 && lidTopMode == 255 && lidBottomMode == 255 && !lidSplit)
        {
            if (!cyclops)
            {
                display->fillTriangle(drawEyeLx, drawEyeLy + drawEyeLheight / 2, drawEyeLx + drawEyeLwidth, drawEyeLy + drawEyeLheight / 2,
                                      drawEyeLx, drawEyeLy + drawEyeLheight / 2 + eyeSleepyReduction, BGCOLOR);
                display->fillTriangle(drawEyeRx - 1, drawEyeRy + drawEyeRheight / 2, drawEyeRx + drawEyeRwidth - 1, drawEyeRy + drawEyeRheight / 2,
                                      drawEyeRx + drawEyeRwidth - 1, drawEyeRy + drawEyeRheight / 2 + eyeSleepyReduction, BGCOLOR);
            }
            else
            {
                display->fillTriangle(drawEyeLx, drawEyeLy + drawEyeLheight / 2, drawEyeLx + drawEyeLwidth, drawEyeLy + drawEyeLheight / 2,
                                      drawEyeLx + drawEyeLwidth / 2, drawEyeLy + drawEyeLheight / 2 + eyeSleepyReduction, BGCOLOR);
            }
        }

        // 绘制邪恶上眼皮（圆角矩形遮罩，同疲惫样式，双眼矩形向中间收缩4像素）
        if (eyelidsEvilHeight > 0 && lidTopMode == 255 && (!lidSplit || lidTopModeR == 255))
        {
            if (!cyclops)
            {
                display->fillRoundRect(
                    drawEyeLx + 4,
                    drawEyeLy - 2,
                    drawEyeLwidth,
                    eyelidsEvilHeight,
                    eyeLborderRadiusCurrent,
                    BGCOLOR);
                display->fillRoundRect(
                    drawEyeRx - 4,
                    drawEyeRy - 2,
                    drawEyeRwidth,
                    eyelidsEvilHeight,
                    eyeRborderRadiusCurrent,
                    BGCOLOR);
            }
            else
            {
                display->fillRoundRect(
                    drawEyeLx + 4,
                    drawEyeLy - 2,
                    drawEyeLwidth -8,
                    eyelidsEvilHeight,
                    eyeLborderRadiusCurrent,
                    BGCOLOR);
            }
        }

        // 爱慕：在眼睛上方绘制心形，并在下方绘制矩形下眼皮遮罩
        // （开了心形眼时眼球本身就是心，这个小装饰就不需要了）
        if (loving && eyeLovingOffset > 0 && !heartEyes)
        {
            // ★ 2026-10-21 眼睛上方那个"小爱心"装饰默认关掉（lovingDeco）：
            //   它在 128x64 上就是几个孤零零的小点，用户怎么调遮罩都盖不掉。
            //   想要爱慕的俏皮感就打开它。
            if (lovingDeco)
            {
                int heartX = drawEyeLx + drawEyeLwidth / 2;
                int heartY = drawEyeLy - 8 - eyeLovingOffset;
                display->fillTriangle(heartX - 3, heartY + 2, heartX, heartY - 2, heartX + 2, heartY + 2, MAINCOLOR);
                display->fillTriangle(heartX - 2, heartY + 2, heartX, heartY - 2, heartX + 3, heartY + 2, MAINCOLOR);
                display->fillTriangle(heartX - 3, heartY + 2, heartX + 3, heartY + 2, heartX, heartY + 5, MAINCOLOR);

                if (!cyclops)
                {
                    heartX = drawEyeRx + drawEyeRwidth / 2;
                    display->fillTriangle(heartX - 3, heartY + 2, heartX, heartY - 2, heartX + 2, heartY + 2, MAINCOLOR);
                    display->fillTriangle(heartX - 2, heartY + 2, heartX, heartY - 2, heartX + 3, heartY + 2, MAINCOLOR);
                    display->fillTriangle(heartX - 3, heartY + 2, heartX + 3, heartY + 2, heartX, heartY + 5, MAINCOLOR);
                }
            }
            // 爱慕下眼皮矩形遮罩（类似开心但高度较小，为眼高的1/5）
            int lovingBottomOffset = drawEyeLheight / 5;
            if (lovingBottomOffset < 4) lovingBottomOffset = 4;
            display->fillRoundRect(drawEyeLx - 1, (drawEyeLy + drawEyeLheight) - lovingBottomOffset + 1,
                                   drawEyeLwidth + 2, lovingBottomOffset + 2, eyeLborderRadiusCurrent, BGCOLOR);
            if (!cyclops)
            {
                display->fillRoundRect(drawEyeRx - 1, (drawEyeRy + drawEyeRheight) - lovingBottomOffset + 1,
                                       drawEyeRwidth + 2, lovingBottomOffset + 2, eyeRborderRadiusCurrent, BGCOLOR);
            }
        }

        // ★ 2026-10-21 睡觉 Z：SLEEPY 表情时在右眼**上方**往右上飘出 3 个 Z
        //   位置绑在右眼上（眼睛漂移时 Z 跟着走），从眼睛顶边右上方依次往右上飘。
        if (sleepy && sleepMarks)
        {
            int zStep = 1000;                                     // 每个 Z 出现间隔
            int zPhase = (int)(millis() % (zStep * 3));
            int zVisible = zPhase / zStep + 1;
            int zRight = (cyclops ? drawEyeLx + drawEyeLwidth : drawEyeRx + drawEyeRwidth); // 可见眼的右边缘
            int zTop = (cyclops ? drawEyeLy : drawEyeRy);                                   // 可见眼的顶边
            for (int zi = 0; zi < zVisible && zi < 3; zi++)
            {
                int zSize = 4 + zi;
                int zx = zRight + 1 + zi * 4;
                int zy = zTop - 2 - zi * 6 - zSize;                 // 全部在眼睛顶边之上
                if (zx > screenWidth - zSize - 1) zx = screenWidth - zSize - 1;
                if (zy < 1) zy = 1;
                display->drawLine(zx, zy, zx + zSize, zy, MAINCOLOR);                     // 上横
                display->drawLine(zx, zy + zSize, zx + zSize, zy + zSize, MAINCOLOR);     // 下横
                display->drawLine(zx + zSize, zy + 1, zx, zy + zSize - 1, MAINCOLOR);     // 斜线
            }
        }


        // ★ 2026-10-22 嘴巴：说话/唱歌/吃东西时挂在屏幕下方，完全独立于眼睛。
        //   形状用和遮罩同一套词汇（矩形/椭圆/上下半圆/三角/圆），
        //   位置是"相对屏幕中心"的像素偏移，所以眼球位置怎么改都不用重新调嘴。
        //   2026-10-22 追加"挖空"：再用背景色在同一位置画一个更小的同类形状，
        //   就得到圆环 / 空心方框 / 空心三角这些效果（椭圆套椭圆 = 圆环）。
        if (mouthShape >= 1 && mouthShape <= 7)
        {
            int mw = mouthWidth;
            int mh = mouthHeight;
            if (mouthPulse)
            {
                int mperiod = (mouthPulsePeriodMs < 120) ? 120 : mouthPulsePeriodMs;
                int mphase = (int)(millis() % mperiod);
                double mtp = 1.0 * mphase / mperiod;
                double mtri = (mtp < 0.5) ? (mtp * 2.0) : (2.0 - mtp * 2.0);
                double msm = mtri * mtri * (3.0 - 2.0 * mtri);   // smoothstep，折返不突兀
                // ★ 2026-10-22 跳动方向可选（0=宽高一起 1=只变高 2=只变宽）
                //   宽方向用嘴宽作基准、高方向用嘴高作基准，宽扁的嘴也能看出明显变化
                int mampH = mouthHeight * mouthPulseAmpPct / 100;
                int mampW = mouthWidth * mouthPulseAmpPct / 100;
                int mdH = (mouthPulseMode == 2) ? 0 : (int)(msm * mampH);
                int mdW = (mouthPulseMode == 1) ? 0 : (int)(msm * mampW);
                mh += mdH;
                mw += mdW;
                if (mh < 2) mh = 2;
                if (mw < 2) mw = 2;
            }
            int mcx = screenWidth / 2 + mouthOffsetX;
            int mcy = screenHeight / 2 + mouthOffsetY;

            // 画一个"嘴形"：矩形/椭圆/上下半圆/三角/圆。color 既可以是 MAINCOLOR（实体嘴），
            // 也可以是 BGCOLOR（挖孔）—— 同一个函数复用，保证内外形状完全一致。
            auto drawMouthShape = [&](int ccx, int ccy, int cw, int ch, byte shape, byte radPct, uint16_t color)
            {
                if (cw < 2) cw = 2;
                if (ch < 2) ch = 2;
                int cx0 = ccx - cw / 2;
                int cy0 = ccy - ch / 2;
                int cshort = (cw < ch) ? cw : ch;
                int crr = cshort * radPct / 100;
                if (shape == 1) // 矩形（可圆角）
                {
                    display->fillRoundRect(cx0, cy0, cw, ch, crr, color);
                }
                else if (shape == 2) // 椭圆
                {
                    display->fillEllipse(ccx, ccy, cw / 2, ch / 2, color);
                }
                else if (shape == 3) // 上半圆：弧朝上，底边平
                {
                    int crx = cw / 2;
                    int cry = ch;
                    for (int cdy = 0; cdy < cry; cdy++)
                    {
                        double ct = 1.0 * cdy / cry;
                        double ck = 1.0 - (1.0 - ct) * (1.0 - ct);
                        if (ck < 0) ck = 0;
                        int cdx = (int)(crx * sqrt(ck));
                        display->fillRoundRect(ccx - cdx, cy0 + cdy, cdx * 2 + 1, 1, 0, color);
                    }
                }
                else if (shape == 4) // 下半圆：弧朝下，顶边平
                {
                    int crx = cw / 2;
                    int cry = ch;
                    for (int cdy = 0; cdy < cry; cdy++)
                    {
                        double ct = 1.0 * cdy / cry;
                        double ck = 1.0 - ct * ct;
                        if (ck < 0) ck = 0;
                        int cdx = (int)(crx * sqrt(ck));
                        display->fillRoundRect(ccx - cdx, cy0 + cdy, cdx * 2 + 1, 1, 0, color);
                    }
                }
                else if (shape == 5) // 三角·尖朝上
                {
                    fillRoundTriangle(cx0, cy0 + ch, cx0 + cw, cy0 + ch, ccx, cy0, crr, color);
                }
                else if (shape == 6) // 三角·尖朝下
                {
                    fillRoundTriangle(cx0, cy0, cx0 + cw, cy0, ccx, cy0 + ch, crr, color);
                }
                else // shape == 7  正圆
                {
                    int cr2 = (cw < ch) ? (cw / 2) : (ch / 2);
                    display->fillEllipse(ccx, ccy, cr2, cr2, color);
                }
            };

            drawMouthShape(mcx, mcy, mw, mh, mouthShape, mouthRadiusPct, MAINCOLOR);

            // 挖空：用背景色再画一个小一号的形状 → 圆环 / 空心方框 / 空心三角
            if (mouthHoleShape >= 1 && mouthHoleShape <= 7 &&
                mouthHoleWidth >= 2 && mouthHoleHeight >= 2)
            {
                drawMouthShape(mcx + mouthHoleX, mcy + mouthHoleY,
                               mouthHoleWidth, mouthHoleHeight, mouthHoleShape,
                               mouthHoleRadiusPct, BGCOLOR);
            }
        }

        display->display(); // 将所有绘制内容显示到屏幕上

    } // drawEyes 函数结束

}; // RoboEyes 类结束

#endif