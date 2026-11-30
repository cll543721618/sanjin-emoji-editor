/*
 * RoboEyesAdapter —— 把 FluxGarage RoboEyes 装进 ESP-IDF / LVGL 的适配层
 *
 * 作者：三斤（SJ）
 *       昵称「每逢佳节瘦三斤」  抖音号 373859925
 *       sj 系列小智固件与 OLED 表情编辑器作者
 *
 * 本文件为原创代码（不派生自 RoboEyes 本体），但与 GPL-3.0-or-later 的
 * FluxGarage_RoboEyes.h 同链编译，整体分发时受 GPL 约束。
 * 表情库版权：Copyright (C) 2024-2025 Dennis Hoelscher / FluxGarage
 */

#include "roboeyes_adapter.h"
#include <esp_log.h>
#include <cstring>
#include <esp_timer.h>
#include <esp_system.h>
#include <stdlib.h>
#include <stdint.h>
#include <string>
#include <unordered_map>
#include <vector>
// 提供 Arduino 风格的 byte 类型，RoboEyes 头文件需要用到
using byte = uint8_t;
// 前置声明 Arduino 风格的辅助函数，RoboEyes 头文件内部会用到
extern "C" unsigned long millis();
long random(long v);
// 包含 vendored 版本的 RoboEyes 头文件
#include "third_party/roboeyes/src/FluxGarage_RoboEyes.h"
#include <algorithm>

// 提供 Arduino 风格的 millis() 和 random() 函数，供 RoboEyes 头文件使用
extern "C" unsigned long millis() {
    return static_cast<unsigned long>(esp_timer_get_time() / 1000ULL);
}

long random(long v) {
    if (v <= 0) return 0;
    return (long)(rand() % (uint32_t)v);
}

// ★ 2026-10-21 每个表情单独的眼型参数
//   由 tools/oled_preview（网页调参器）生成：只需要替换下面 kEyeStyles 表的内容，
//   结构体和 ApplyMoodEyeStyle() 不用动。
//   默认只有一条 mood=255 的哨兵行（永远不匹配）= 全部表情走原库外观。
// 自由遮罩参数（上/下各一套）：形状 + 宽高 + 任意平移，全部按眼睛尺寸的百分比
struct LidSpec {
    unsigned char mode;      // 255=按表情自带 0=屏蔽自带且不加 1=三角 2=矩形 3=椭圆
    unsigned char w, h;      // 宽 = 眼宽×w%，高 = 眼高×h%
    signed char   dx, dy;    // 中心偏移 = 眼宽×dx%，眼高×dy%（-50=贴眼顶，+50=贴眼底）
    unsigned char rad;       // 圆角 = 遮罩短边×rad%（0=直角；100≈胶囊/圆角三角）
};

// ★ 2026-10-21 一只眼的完整形状参数（左右眼各一份，可以完全不同）
struct EyeSpec {
    unsigned char w, h;                        // 眼宽 / 眼高（0 = 跟随另一只眼）
    unsigned char rTop, rBot;                  // 上/下圆角（眼宽 %；纵向按眼高缩放 → 椭圆弧）
    signed char   sTop, sBot;                  // 上/下斜率（眼宽 %）
    unsigned char pupilPct;                    // 瞳孔大小（眼睛短边 %，0=原库 12px；心形时 0=实心）
    signed char   pupilOffX, pupilOffY;        // 瞳孔偏移（眼宽/眼高 %）
    unsigned char pupilShape, pupilW, pupilH;  // 0=圆角矩形 1=椭圆 2=方形 3=三角↑ 4=三角↓ 5=上半圆 6=下半圆 7=心形
    unsigned char pupilRadius;                 // 形状 0 的圆角 = 瞳孔宽 %（0=原库）
    unsigned char heart;                       // 1=眼球主体画成心形
    unsigned char heartLobe;                   // 瓣半径（眼宽 %）
    unsigned char heartGap;                    // 瓣中心到眼中心距离（眼宽 %）
    unsigned char heartLobeY;                  // 瓣中心上移（眼高 %）
    unsigned char heartTip;                    // 尖端下移（眼高 %）
};

struct MoodEyeStyle {
    unsigned char mood;
    EyeSpec       L;                           // 左眼（也是"同步"时两眼共用的那套）
    LidSpec       lidTop, lidBot;              // 左眼遮罩
    unsigned char eyeSplit;                    // 1 = 右眼改用 R 那一套（眼球本体也不一样）
    EyeSpec       R;                           // 右眼
    unsigned char lidSplit;                    // 1 = 右眼改用 lidTopR/lidBotR
    LidSpec       lidTopR, lidBotR;            // 右眼遮罩
    unsigned char pupilPulse, pupilPulseAmp, pupilPulseMode;  // 瞳孔尺寸跳动（两眼共用）
    unsigned short pupilPulsePeriod;           // 跳动周期 ms
    unsigned char sleepZ;                      // 1=SLEEPY 时飘 Z
};

static const MoodEyeStyle kEyeStyles[] = {
    { DEFAULT,
      { 40, 33, 12, 51, 10, 10, 0, 27, -12, 1, 49, 63, 0, 0, 25, 20, 25, 50 },
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      0,
      { 40, 33, 12, 51, -10, -10, 0, 27, -12, 1, 49, 63, 0, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      0, 25, 0, 900, 0 },
    { TIRED,
      { 40, 36, 0, 0, -40, -3, 26, 20, 29, 0, 48, 17, 0, 0, 25, 20, 25, 50 },
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      0,
      { 40, 36, 0, 0, 40, 3, 26, 20, 29, 0, 48, 17, 0, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      0, 25, 0, 900, 0 },
    { ANGRY,
      { 40, 36, 0, 60, 40, -11, 26, 0, -2, 0, 24, 57, 0, 0, 25, 20, 25, 50 },
      {0, 150, 120, -60, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      0,
      { 40, 36, 0, 60, -40, 11, 26, 0, -2, 0, 24, 57, 0, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      1, 25, 0, 900, 0 },
    { HAPPY,
      { 42, 40, 20, 20, 0, 0, 38, 11, -4, 1, 0, 0, 0, 0, 25, 20, 25, 50 },
      {0, 100, 20, 0, -40, 0 },
      {2, 110, 60, -1, 33, 45 },
      0,
      { 42, 40, 20, 20, 0, 0, 38, 11, -4, 1, 0, 0, 0, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      1, 43, 0, 1400, 0 },
    { SURPRISED,
      { 40, 40, 0, 26, 12, 9, 62, 0, -6, 1, 43, 58, 0, 0, 25, 20, 25, 50 },
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      0,
      { 40, 40, 0, 26, -12, -9, 62, 0, -6, 1, 43, 58, 0, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      1, 25, 0, 900, 0 },
    { SLEEPY,
      { 40, 14, 0, 0, 0, 0, 24, 0, -12, 0, 90, 3, 0, 0, 25, 20, 25, 50 },
      {1, 105, 31, 0, 10, 0 },
      {0, 100, 45, 0, 33, 45 },
      0,
      { 40, 14, 0, 0, 0, 0, 24, 0, -12, 0, 90, 3, 0, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      0, 25, 0, 900, 1 },
    { EVIL,
      { 40, 36, 0, 0, 14, -8, 26, 12, -11, 0, 24, 45, 0, 0, 25, 23, 25, 50 },
      {0, 77, 20, 0, -40, 0 },
      {2, 117, 70, 1, 38, 45 },
      1,
      { 40, 46, 0, 0, -14, 8, 26, -10, -5, 1, 35, 39, 0, 0, 25, 23, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      1, 50, 0, 1000, 0 },
    { LOVING,
      { 40, 40, 0, 60, 0, 0, 45, 0, -15, 7, 0, 0, 0, 0, 25, 20, 25, 50 },
      {0, 106, 20, -1, -40, 0 },
      {2, 112, 56, -1, 37, 45 },
      0,
      { 40, 40, 0, 60, 0, 0, 45, 0, -15, 7, 0, 0, 0, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      1, 69, 0, 800, 0 },
    { LAUGHING,
      { 40, 40, 23, 26, 0, 0, 43, 5, -22, 1, 41, 36, 0, 0, 25, 20, 25, 50 },
      {0, 100, 20, 0, -40, 0 },
      {2, 117, 76, 0, 22, 45 },
      0,
      { 40, 40, 23, 26, 0, 0, 43, 5, -22, 1, 41, 36, 0, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      0, 25, 0, 900, 0 },
    { FUNNY,
      { 40, 40, 28, 12, -40, -34, 21, 30, 5, 1, 38, 51, 0, 0, 25, 20, 25, 50 },
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      1,
      { 40, 40, 28, 12, 40, 34, 21, -32, 4, 1, 41, 50, 0, 0, 25, 20, 25, 50 },
      0,
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      0, 47, 0, 1700, 0 },
    { SAD,
      { 40, 33, 0, 47, -40, 9, 52, 0, -12, 0, 33, 43, 0, 0, 25, 20, 25, 50 },
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      0,
      { 40, 33, 0, 47, 40, -9, 52, 0, -12, 0, 33, 43, 0, 0, 25, 20, 25, 50 },
      0,
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      0, 25, 0, 900, 0 },
    { CRYING,
      { 40, 37, 0, 26, -40, 17, 26, 0, 10, 0, 18, 43, 0, 0, 25, 20, 25, 50 },
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      0,
      { 40, 37, 0, 26, 40, -17, 26, 0, 10, 0, 18, 43, 0, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      1, 25, 0, 900, 0 },
    { EMBARRASSED,
      { 40, 29, 0, 26, -17, -9, 46, 9, -25, 1, 25, 51, 0, 0, 25, 20, 25, 50 },
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      0,
      { 40, 29, 0, 26, 17, 9, 46, 9, -25, 1, 25, 51, 0, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      1, 25, 0, 900, 0 },
    { SHOCKED,
      { 50, 50, 0, 0, 0, 0, 0, -19, -14, 1, 24, 43, 43, 0, 25, 20, 25, 50 },
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      0,
      { 50, 50, 0, 0, 0, 0, 0, -19, -14, 1, 24, 43, 43, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      1, 25, 0, 900, 0 },
    { THINKING,
      { 40, 30, 0, 0, 16, 2, 26, -31, 5, 0, 32, 44, 0, 0, 25, 20, 25, 50 },
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      0,
      { 40, 30, 0, 0, -16, -2, 26, -31, 5, 0, 32, 44, 0, 0, 25, 20, 25, 50 },
      0,
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      0, 46, 0, 900, 0 },
    { WINKING,
      { 40, 42, 0, 26, 25, 26, 26, 1, -8, 0, 23, 34, 0, 0, 25, 20, 25, 50 },
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      1,
      { 40, 42, 0, 26, -25, -26, 26, 1, -8, 0, 23, 34, 0, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      1, 25, 0, 900, 0 },
    { COOL,
      { 40, 41, 0, 29, 0, 0, 30, 26, 0, 1, 25, 34, 23, 0, 25, 20, 25, 50 },
      {2, 106, 40, -1, -35, 95 },
      {0, 110, 45, 0, 33, 45 },
      0,
      { 40, 41, 0, 29, 0, 0, 30, 26, 0, 1, 25, 34, 23, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      1, 49, 2, 900, 0 },
    { DELICIOUS,
      { 40, 47, 0, 26, -40, 40, 43, 0, -6, 1, 24, 32, 0, 0, 25, 20, 25, 50 },
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      0,
      { 40, 47, 0, 26, 40, -40, 43, 0, -6, 1, 24, 32, 0, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      1, 45, 0, 900, 0 },
    { KISSY,
      { 40, 34, 0, 26, 0, 0, 26, 0, -12, 7, 39, 34, 0, 0, 25, 20, 25, 50 },
      {0, 100, 20, 0, -40, 0 },
      {2, 100, 45, 0, 33, 45 },
      1,
      { 40, 17, 0, 26, 0, 0, 0, 0, -12, 7, 22, 51, 0, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      1, 25, 0, 900, 0 },
    { SILLY,
      { 40, 34, 0, 26, -19, 7, 0, 23, -2, 1, 32, 55, 0, 0, 25, 20, 25, 50 },
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      1,
      { 40, 34, 0, 40, 40, -3, 0, -15, -2, 1, 28, 33, 0, 0, 25, 20, 25, 50 },
      0,
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      1, 25, 0, 900, 0 },
    { CONFUSED,
      { 40, 40, 0, 0, -26, 30, 0, -6, -5, 1, 22, 43, 0, 0, 25, 20, 25, 50 },
      {1, 180, 32, 4, -45, 0 },
      {0, 100, 45, 0, 33, 45 },
      0,
      { 40, 40, 0, 0, 26, -30, 0, -6, -5, 1, 22, 43, 0, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      1, 25, 0, 900, 0 },
    { SPEAKING,
      { 40, 32, 12, 51, 10, 10, 26, 0, -12, 1, 23, 41, 2, 0, 25, 20, 25, 50 },
      {0, 100, 20, 0, -40, 0 },
      {0, 100, 45, 0, 33, 45 },
      0,
      { 40, 32, 12, 51, -10, -10, 26, 0, -12, 1, 23, 41, 2, 0, 25, 20, 25, 50 },
      0,
      {255, 100, 20, 0, -40, 0 },
      {255, 100, 20, 0, 40, 0 },
      1, 70, 1, 900, 0 },
};
static constexpr int kEyeStyleCount = sizeof(kEyeStyles) / sizeof(kEyeStyles[0]);

struct MoodPupilMotion {
    unsigned char mood;
    unsigned char enabled;
    signed char x1, y1, x2, y2;        // 左眼位置 A / B，相对眼球中心（眼宽 / 眼高 %）
    unsigned short travelMs;           // 单程移动用时
    unsigned short holdAMs, holdBMs;   // 分别在 A / B 的停顿
    unsigned char rSplit;              // 右眼是否走自己那条路径
    signed char rx1, ry1, rx2, ry2;    // 右眼 A / B
    unsigned short rTravelMs, rHoldAMs, rHoldBMs;
};

static const MoodPupilMotion kMoodPupilMotions[] = {
    { DEFAULT, 1, 27, -12, -24, -12, 1520, 2500, 2500, 0, 0, 0, 0, 0, 600, 600, 600 },
    { TIRED, 1, -15, 29, 20, 29, 2500, 2500, 2500, 0, 0, 0, 0, 0, 600, 600, 600 },
    { HAPPY, 1, -18, -4, 11, -4, 1620, 1250, 1250, 0, 0, 0, 0, 0, 600, 600, 600 },
    { FUNNY, 1, -32, 4, 30, 5, 1540, 2000, 3000, 1, 14, 4, -32, 4, 1540, 2000, 3000 },
    { SAD, 1, 18, 11, -14, 25, 1000, 600, 600, 0, -18, 11, 14, 25, 1000, 600, 600 },
    { EMBARRASSED, 1, 9, -25, 0, 0, 480, 3000, 3000, 0, 0, 0, 0, 0, 600, 600, 600 },
    { THINKING, 1, 25, -11, -31, -13, 2520, 2000, 2000, 0, 0, 0, 0, 0, 600, 600, 600 },
};
static constexpr int kMoodPupilMotionCount = sizeof(kMoodPupilMotions) / sizeof(kMoodPupilMotions[0]);

// ★ 2026-10-21 每个表情单独的"叠加状态"（和眼型分开成第二张表，保持两张表各自可读）
//   flags 位：bit0 眨眼 bit1 漂移 bit2 好奇 bit3 独眼 bit4 汗 bit5 泪
//             bit6 水平抖动 bit7 垂直抖动 bit8 尺寸跳动
struct MoodAnimStyle {
    unsigned char mood;
    unsigned short flags;
    unsigned char blinkI, blinkV;      // 眨眼间隔 s / 随机 ±s
    unsigned char idleI, idleV;        // 漂移间隔 s / 随机 ±s
    unsigned char hAmp, vAmp;          // 抖动幅度（像素）
    unsigned char pulseAmp, pulseMode; // 跳动幅度 % / 0=宽高 1=只高 2=只宽
    unsigned short pulsePeriod;        // 跳动周期 ms
    unsigned char sleepZ;              // 1=SLEEPY 时飘 Z
    unsigned char cyclopsScale;        // 独眼放大百分比（100~250，默认 140）
    signed char   cyclopsOffX;         // 独眼整体左右微调（像素）
    signed char   cyclopsOffY;         // 独眼整体上下微调（像素）
};

static const MoodAnimStyle kMoodStates[] = {
    { DEFAULT, 0x0003, 3, 4, 1, 3, 20, 5, 10, 0, 300, 0, 140, 0, 0 },
    { TIRED, 0x0003, 3, 4, 1, 3, 20, 5, 10, 0, 2500, 0, 140, 0, 0 },
    { ANGRY, 0x0103, 3, 4, 1, 3, 20, 5, 20, 0, 2000, 0, 140, 0, 0 },
    { HAPPY, 0x0003, 3, 4, 1, 3, 20, 5, 20, 0, 2000, 0, 140, 0, 0 },
    { SURPRISED, 0x0103, 3, 4, 1, 3, 20, 5, 30, 0, 2000, 0, 140, 0, 0 },
    { SLEEPY, 0x0001, 3, 4, 1, 3, 20, 5, 40, 0, 1400, 1, 140, 0, 0 },
    { EVIL, 0x0103, 3, 4, 1, 3, 20, 5, 10, 0, 300, 0, 140, 0, 0 },
    { LOVING, 0x0103, 3, 4, 1, 3, 20, 5, 20, 0, 1000, 0, 140, 0, 0 },
    { LAUGHING, 0x0083, 3, 4, 1, 3, 20, 5, 40, 0, 1400, 0, 140, 0, 0 },
    { FUNNY, 0x0003, 3, 4, 1, 3, 20, 5, 10, 0, 1700, 0, 140, 0, 0 },
    { SAD, 0x0000, 3, 4, 1, 3, 20, 5, 40, 0, 1400, 0, 140, 0, 0 },
    { CRYING, 0x0023, 3, 4, 1, 3, 20, 5, 40, 0, 1400, 0, 140, 0, 0 },
    { EMBARRASSED, 0x0013, 3, 4, 1, 3, 20, 5, 40, 0, 1400, 0, 140, 0, 0 },
    { SHOCKED, 0x0103, 3, 4, 1, 3, 20, 5, 15, 0, 1400, 0, 140, 0, 0 },
    { THINKING, 0x0103, 3, 4, 1, 3, 20, 5, 15, 0, 1400, 0, 140, 0, 0 },
    { WINKING, 0x0103, 1, 1, 1, 3, 20, 5, 20, 0, 1400, 0, 140, 0, 0 },
    { COOL, 0x0003, 3, 4, 1, 3, 20, 5, 32, 0, 1400, 0, 140, 0, 0 },
    { DELICIOUS, 0x0103, 3, 4, 1, 3, 20, 5, 15, 0, 2000, 0, 140, 0, 0 },
    { KISSY, 0x0103, 3, 4, 1, 3, 20, 5, 15, 0, 1500, 0, 140, 0, 0 },
    { SILLY, 0x0103, 3, 4, 1, 3, 20, 5, 20, 0, 2000, 0, 140, 0, 0 },
    { CONFUSED, 0x0103, 3, 4, 1, 3, 20, 5, 20, 0, 1400, 0, 140, 0, 0 },
    { SPEAKING, 0x0001, 3, 4, 1, 3, 20, 5, 40, 0, 1400, 0, 140, 0, 0 },
};
static constexpr int kMoodStateCount = sizeof(kMoodStates) / sizeof(kMoodStates[0]);

// ★ 2026-10-22 眼球位置偏移（每表情独立）
//   用意："说话"这种要在屏幕下方挂一张嘴，就把两只眼球整体往上挪几像素。
//   lx/ly 是双眼一起的偏移；rx/ry 只在「左右分开」时对右眼生效。
struct MoodOffset {
    unsigned char mood;
    signed char lx, ly, rx, ry;
};
static const MoodOffset kMoodOffsets[] = {
    { DEFAULT, 0, 0, 0, 0 },
    { TIRED, 0, 0, 0, 0 },
    { ANGRY, 0, 0, 0, 0 },
    { HAPPY, 0, 0, 0, 0 },
    { SURPRISED, 0, 0, 0, 0 },
    { SLEEPY, 0, 0, 0, 0 },
    { EVIL, 0, 0, 0, 0 },
    { LOVING, 0, 0, 0, 0 },
    { LAUGHING, 0, 0, 0, 0 },
    { FUNNY, 0, 0, 0, 0 },
    { SAD, 0, 0, 0, 0 },
    { CRYING, 0, 0, 0, 0 },
    { EMBARRASSED, 0, 0, 0, 0 },
    { SHOCKED, 0, 0, 0, 0 },
    { THINKING, 0, 0, 0, 0 },
    { WINKING, 0, 0, 0, 0 },
    { COOL, 0, 0, 0, 0 },
    { DELICIOUS, 0, 0, 0, 0 },
    { KISSY, 0, 0, 0, 0 },
    { SILLY, 0, 0, 0, 0 },
    { CONFUSED, 0, 0, 0, 0 },
    { SPEAKING, 0, -3, 0, -3 },
};
static constexpr int kMoodOffsetCount = sizeof(kMoodOffsets) / sizeof(kMoodOffsets[0]);

// ★ 2026-10-22 眼球基础形状（每表情、左右眼各一份）
//   0=矩形(圆角) 1=椭圆 2=正圆 3=三角尖朝上 4=三角尖朝下 5=菱形
struct MoodEyeBase {
    unsigned char mood, l, r;
};
static const MoodEyeBase kMoodEyeBases[] = {
    { DEFAULT, 0, 0 },
    { TIRED, 0, 0 },
    { ANGRY, 0, 0 },
    { HAPPY, 0, 0 },
    { SURPRISED, 0, 0 },
    { SLEEPY, 0, 0 },
    { EVIL, 0, 0 },
    { LOVING, 0, 0 },
    { LAUGHING, 0, 0 },
    { FUNNY, 0, 0 },
    { SAD, 0, 0 },
    { CRYING, 0, 0 },
    { EMBARRASSED, 0, 0 },
    { SHOCKED, 0, 0 },
    { THINKING, 0, 0 },
    { WINKING, 0, 0 },
    { COOL, 0, 0 },
    { DELICIOUS, 0, 0 },
    { KISSY, 0, 0 },
    { SILLY, 0, 0 },
    { CONFUSED, 0, 0 },
    { SPEAKING, 0, 0 },
};
static constexpr int kMoodEyeBaseCount = sizeof(kMoodEyeBases) / sizeof(kMoodEyeBases[0]);

// ★ 2026-10-22 嘴巴（说话/唱歌/吃东西）
//   shape: 0=关 1=矩形 2=椭圆 3=上半圆 4=下半圆 5=三角尖朝上 6=三角尖朝下 7=正圆
//   dx/dy: 相对屏幕中心的像素偏移；pulse: 尺寸跳动（说话时一张一合）
struct MoodMouth {
    unsigned char mood, shape, w, h;
    signed char dx, dy;
    unsigned char radius, pulse, pulseAmp, pulseMode;
    int period;
    unsigned char holeShape, holeW, holeH;   // 挖空（0=不挖）
    signed char holeDX, holeDY;
    unsigned char holeRadius;
};
static const MoodMouth kMoodMouths[] = {
    { DEFAULT, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { TIRED, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { ANGRY, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { HAPPY, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { SURPRISED, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { SLEEPY, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { EVIL, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { LOVING, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { LAUGHING, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { FUNNY, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { SAD, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { CRYING, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { EMBARRASSED, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { SHOCKED, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { THINKING, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { WINKING, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { COOL, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { DELICIOUS, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { KISSY, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { SILLY, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { CONFUSED, 0, 34, 14, 0, 17, 0, 0, 25, 0, 300, 0, 0, 0, 0, 0, 0 },
    { SPEAKING, 2, 15, 7, -2, 20, 20, 1, 50, 0, 600, 1, 11, 3, 0, 0, 40 },
};
static constexpr int kMoodMouthCount = sizeof(kMoodMouths) / sizeof(kMoodMouths[0]);

// 按表情套用叠加状态；表里没有该表情 = 保持原库默认（眨眼开、漂移开、其余关）
template <typename T>
static void ApplyMoodAnimStyle(T* eyes, unsigned char mood) {
    if (eyes == nullptr) return;
    for (int i = 0; i < kMoodStateCount; i++) {
        const MoodAnimStyle& a = kMoodStates[i];
        if (a.mood != mood) continue;
        eyes->setAutoblinker((a.flags & (1u << 0)) != 0, a.blinkI, a.blinkV);
        eyes->setIdleMode((a.flags & (1u << 1)) != 0, a.idleI, a.idleV);
        eyes->setCuriosity((a.flags & (1u << 2)) != 0);
        eyes->setCyclopsScale(a.cyclopsScale);
        eyes->setCyclopsOffset(a.cyclopsOffX, a.cyclopsOffY);
        eyes->setCyclops((a.flags & (1u << 3)) != 0);
        eyes->setSweat((a.flags & (1u << 4)) != 0);
        eyes->setTear((a.flags & (1u << 5)) != 0);
        eyes->setHFlicker((a.flags & (1u << 6)) != 0, a.hAmp);
        eyes->setVFlicker((a.flags & (1u << 7)) != 0, a.vAmp);
        eyes->setSizePulse((a.flags & (1u << 8)) != 0, a.pulseAmp, a.pulsePeriod, a.pulseMode);
        eyes->setSleepMarks(a.sleepZ != 0);
        eyes->setLovingDeco((a.flags & (1u << 9)) != 0);   // bit9：爱慕小心心（默认关）
        return;
    }
}

// 给一只眼套参数。sharedW/H 用于"该眼没单独指定宽高时跟随另一只眼"。
template <typename T>
static void ApplyEyeSpec(T* eyes, const EyeSpec& e, bool right) {
    if (right) {
        eyes->setCustomEyeShapeR(e.rTop, e.rBot, e.sTop, e.sBot);
        eyes->setPupilSizePercentR(e.pupilPct);
        eyes->setPupilOffsetPercentR(e.pupilOffX, e.pupilOffY);
        eyes->setPupilShapeR(e.pupilShape, e.pupilW, e.pupilH, e.pupilRadius);
        eyes->setHeartEyesR(e.heart != 0);
        eyes->setHeartShapeR(e.heartLobe, e.heartGap, e.heartLobeY, e.heartTip);
    } else {
        eyes->setCustomEyeShape(true, e.rTop, e.rBot, e.sTop, e.sBot);
        eyes->setPupilSizePercent(e.pupilPct);
        eyes->setPupilOffsetPercent(e.pupilOffX, e.pupilOffY);
        eyes->setPupilShape(e.pupilShape, e.pupilW, e.pupilH);
        eyes->setPupilRadius(e.pupilRadius);
        eyes->setHeartEyes(e.heart != 0);
        eyes->setHeartShape(e.heartLobe, e.heartGap, e.heartLobeY, e.heartTip);
    }
}

// 把某个表情的自定义眼型 + 叠加状态套到 RoboEyes 上；
// 两张表各自独立查，命中哪张用哪张，都没命中就保持原库外观。
template <typename T>
static void ApplyMoodEyeStyle(T* eyes, unsigned char mood) {
    if (eyes == nullptr) return;
    for (int i = 0; i < kEyeStyleCount; i++) {
        const MoodEyeStyle& s = kEyeStyles[i];
        if (s.mood != mood) continue;
        // ★ 2026-10-21 右眼是否"真的单独调过"：
        //   网页「同步」模式下也会把镜像/复制后的结果写进 R，此时 eyeSplit 可能是 0，
        //   但 R 里有值且和 L 不一样 —— 固件必须照样用 R，否则预览看到的和真机不一致。
        //   只有 R 全 0（老表 / 从没碰过右眼）才回退成"两眼完全一样"。
        const bool rSet = s.R.w || s.R.h || s.R.rTop || s.R.rBot || s.R.sTop || s.R.sBot ||
                          s.R.pupilPct || s.R.pupilShape || s.R.pupilW || s.R.pupilH ||
                          s.R.pupilRadius || s.R.heart || s.R.pupilOffX || s.R.pupilOffY;
        const bool split = (s.eyeSplit != 0) || rSet;
        const unsigned char lw = s.L.w ? s.L.w : 0;
        const unsigned char lh = s.L.h ? s.L.h : 0;
        const unsigned char rw = (split && s.R.w) ? s.R.w : lw;
        const unsigned char rh = (split && s.R.h) ? s.R.h : lh;
        // ★ 2026-10-22 表里给了这只表情的宽高，就说明它的外观由表全权决定：
        //   必须屏蔽原库对 thinking/silly/surprised 等的硬编码变形，否则
        //   "思考"右眼会被压扁 1/3、"搞笑"左右大小眼 —— 上层怎么调都对不上，
        //   而且"对称"永远做不出一样大的两只眼。
        eyes->setMaskBuiltinFx(lw > 0);
        if (lw > 0) eyes->setWidth(lw, rw ? rw : lw);
        if (lh > 0) eyes->setHeight(lh, rh ? rh : lh);
        ApplyEyeSpec(eyes, s.L, false);
        eyes->setEyeSplit(split);
        eyes->setPupilSplit(s.eyeSplit != 0);
        if (split) ApplyEyeSpec(eyes, s.R, true);
        eyes->setPupilPulse(s.pupilPulse != 0, s.pupilPulseAmp, s.pupilPulsePeriod, s.pupilPulseMode);
        eyes->setPupilPath(false, 0, 0, 0, 0, 600, 600, 600);
        eyes->setPupilPathR(false, 0, 0, 0, 0, 600, 600, 600);
        for (int pi = 0; pi < kMoodPupilMotionCount; pi++) {
            const MoodPupilMotion& motion = kMoodPupilMotions[pi];
            if (motion.mood != mood) continue;
            eyes->setPupilPath(motion.enabled != 0, motion.x1, motion.y1, motion.x2, motion.y2,
                               motion.travelMs, motion.holdAMs, motion.holdBMs);
            eyes->setPupilPathR(motion.rSplit != 0, motion.rx1, motion.ry1, motion.rx2, motion.ry2,
                                motion.rTravelMs, motion.rHoldAMs, motion.rHoldBMs);
            break;
        }

        // ★ 2026-10-22 眼球位置偏移 + 嘴巴（每表情独立，缺省值 = 0 / 关）
        for (int oi = 0; oi < kMoodOffsetCount; oi++)
        {
            if (kMoodOffsets[oi].mood != mood) continue;
            eyes->setEyeOffset(kMoodOffsets[oi].lx, kMoodOffsets[oi].ly);
            eyes->setEyeOffsetR(kMoodOffsets[oi].rx, kMoodOffsets[oi].ry);
            break;
        }
        for (int bi = 0; bi < kMoodEyeBaseCount; bi++)
        {
            if (kMoodEyeBases[bi].mood != mood) continue;
            eyes->setEyeBaseShape(kMoodEyeBases[bi].l);
            eyes->setEyeBaseShapeR(kMoodEyeBases[bi].r);
            break;
        }
        for (int mi = 0; mi < kMoodMouthCount; mi++)
        {
            if (kMoodMouths[mi].mood != mood) continue;
            eyes->setMouth(kMoodMouths[mi].shape, kMoodMouths[mi].w, kMoodMouths[mi].h,
                           kMoodMouths[mi].dx, kMoodMouths[mi].dy, kMoodMouths[mi].radius);
            eyes->setMouthPulse(kMoodMouths[mi].pulse != 0, kMoodMouths[mi].pulseAmp,
                                kMoodMouths[mi].period, kMoodMouths[mi].pulseMode);
            eyes->setMouthHole(kMoodMouths[mi].holeShape, kMoodMouths[mi].holeW,
                               kMoodMouths[mi].holeH, kMoodMouths[mi].holeDX,
                               kMoodMouths[mi].holeDY, kMoodMouths[mi].holeRadius);
            break;
        }
        eyes->setTopLid(s.lidTop.mode, s.lidTop.w, s.lidTop.h, s.lidTop.dx, s.lidTop.dy);
        eyes->setBottomLid(s.lidBot.mode, s.lidBot.w, s.lidBot.h, s.lidBot.dx, s.lidBot.dy);
        eyes->setLidRadius(s.lidTop.rad, s.lidBot.rad);
        eyes->setLidSplit(s.lidSplit != 0);
        if (s.lidSplit) {
            eyes->setTopLidR(s.lidTopR.mode, s.lidTopR.w, s.lidTopR.h, s.lidTopR.dx, s.lidTopR.dy);
            eyes->setBottomLidR(s.lidBotR.mode, s.lidBotR.w, s.lidBotR.h, s.lidBotR.dx, s.lidBotR.dy);
            eyes->setLidRadiusR(s.lidTopR.rad, s.lidBotR.rad);
        }
        eyes->setSleepMarks(s.sleepZ != 0);
        break;
    }
    ApplyMoodAnimStyle(eyes, mood);
}

/**
 * @brief Adafruit 风格模拟层，供 RoboEyes 库调用
 *
 * RoboEyes 库原生需要 Adafruit_GFX 图形库。本类模拟了 Adafruit 的填充矩形、
 * 填充圆角矩形、填充三角形和清屏接口，将 RoboEyes 的绘制输出重定向到
 * RoboEyesAdapter 内部的 1 位位图缓冲区（bit_buffer_）中。
 */
class AdafruitShim {
public:
    AdafruitShim(uint8_t* bitbuf, int w, int h, RoboEyesAdapter* parent, const char* tag)
        : bitbuf_(bitbuf), w_(w), h_(h), parent_(parent), tag_(tag) {
        stride_ = (w_ + 7) / 8;  // 每行占用的字节数（压缩位图）
    }

    /**
     * @brief 清空显示缓冲区（将位图全部置 0）
     */
    void clearDisplay() {
        if (bitbuf_) {
            memset(bitbuf_, 0x00, stride_ * h_);
            if (parent_ && parent_->verbose_logging())
                ESP_LOGI(tag_, "AdafruitShim: clearDisplay 已调用");
            if (parent_) parent_->SetDrewThisFrame(true);
        }
    }

    /**
     * @brief 无操作：适配器会在 RoboEyes 更新完后自行刷新 LVGL 画布
     */
    void display() {
        // 不需要实际刷新，适配器会在 Update() 中处理 invalidate
    }

    /**
     * @brief 在位图缓冲区中绘制一个填充的圆角矩形
     * @param x      左上角 x 坐标
     * @param y      左上角 y 坐标
     * @param w      矩形宽度
     * @param h      矩形高度
     * @param r      圆角半径
     * @param color  颜色值（0=黑色/关闭，非0=白色/开启）
     *
     * 此函数是 RoboEyes 绘制眼睛主体的核心调用入口。
     * 使用四点圆角裁剪算法确保只有圆角内部的像素被绘制。
     */
    void fillRoundRect(int x, int y, int w, int h, int r, uint8_t color) {
        bool on = color ? true : false;
        if (!bitbuf_) return;
        // 计算边界并裁剪到屏幕范围内
        int x1 = x;
        int y1 = y;
        int x2 = x + w - 1;
        int y2 = y + h - 1;
        if (x1 < 0) x1 = 0;
        if (y1 < 0) y1 = 0;
        if (x2 >= w_) x2 = w_ - 1;
        if (y2 >= h_) y2 = h_ - 1;
        if (r > w/2) r = w/2;
        if (r > h/2) r = h/2;
        if (parent_ && parent_->verbose_logging())
            ESP_LOGI(tag_, "AdafruitShim: fillRoundRect x=%d y=%d w=%d h=%d r=%d color=%d", x, y, w, h, r, color);
        if (parent_) parent_->SetDrewThisFrame(true);
        // 逐像素绘制，对四个圆角区域做圆形裁剪
        for (int yy = y1; yy <= y2; ++yy) {
            uint8_t* row = bitbuf_ + yy * stride_;
            for (int xx = x1; xx <= x2; ++xx) {
                bool should_draw = true;

                // 检查当前像素是否位于四个需要圆角裁切的角区域
                if (xx < x1 + r && yy < y1 + r) {
                    // 左上角：判断到圆心的距离是否超过半径
                    int dx = (x1 + r) - xx;
                    int dy = (y1 + r) - yy;
                    if (dx*dx + dy*dy > r*r) should_draw = false;
                } else if (xx > x2 - r && yy < y1 + r) {
                    // 右上角
                    int dx = xx - (x2 - r);
                    int dy = (y1 + r) - yy;
                    if (dx*dx + dy*dy > r*r) should_draw = false;
                } else if (xx < x1 + r && yy > y2 - r) {
                    // 左下角
                    int dx = (x1 + r) - xx;
                    int dy = yy - (y2 - r);
                    if (dx*dx + dy*dy > r*r) should_draw = false;
                } else if (xx > x2 - r && yy > y2 - r) {
                    // 右下角
                    int dx = xx - (x2 - r);
                    int dy = yy - (y2 - r);
                    if (dx*dx + dy*dy > r*r) should_draw = false;
                }
                // 非角落区域全部绘制

                // 在 1 位位图中设置或清除对应比特
                if (should_draw) {
                    int byte_idx = xx / 8;
                    int bit_idx = 7 - (xx % 8);
                    if (on) row[byte_idx] |= (1 << bit_idx);
                    else row[byte_idx] &= ~(1 << bit_idx);
                }
            }
        }
        // 调试：在详细模式下打印受影响区域的位图数据，用于确认绘制正确
        {
            int sample_row = y1;
            if (sample_row < 0) sample_row = 0;
            if (sample_row >= h_) sample_row = h_ - 1;
            uint8_t* srow = bitbuf_ + sample_row * stride_;
            int byte_start = x1 / 8;
            int max_print = std::min(8, stride_ - byte_start);
            if (max_print > 0 && parent_ && parent_->verbose_logging()) {
                char dbg[128];
                int p = 0;
                p += snprintf(dbg + p, sizeof(dbg) - p, "AdafruitShim: 行转储 y=%d:", sample_row);
                for (int i = 0; i < max_print; ++i)
                    p += snprintf(dbg + p, sizeof(dbg) - p, " %02X", srow[byte_start + i]);
                ESP_LOGI(tag_, "%s", dbg);
            }
        }
    }

    /**
     * @brief 绘制"可组合眼型"主体：椭圆四角 + 上下独立圆角 + 上/下边缘斜率
     * @param x,y   眼框左上角
     * @param w,h   眼框宽高
     * @param rtx,rty  上圆角的横向/纵向半径（像素）
     * @param rbx,rby  下圆角的横向/纵向半径（像素）
     * @param slopeTopPx 上边缘倾斜像素数：>0 右边更低，<0 左边更低
     * @param slopeBotPx 下边缘倾斜像素数：>0 右边更高，<0 左边更高
     *
     * 逐像素判定：①在上/下边缘线之间 ②四个角不在对应椭圆之外。
     * 与圆形裁剪的区别是 rx/ry 可以不同——宽扁眼配同一个百分比就是浅弧（杏仁眼），
     * 方眼就是正圆弧，这是形状表达力的来源。
     */
    void fillEyeBody(int x, int y, int w, int h, int rtx, int rty, int rbx, int rby,
                     int slopeTopPx, int slopeBotPx, uint8_t color)
    {
        if (!bitbuf_ || w <= 0 || h <= 0) return;
        bool on = color ? true : false;
        if (parent_) parent_->SetDrewThisFrame(true);

        // 半径上限：横不超过半宽，纵不超过半高，且上下椭圆纵向之和不超过眼高
        if (rtx > w / 2) rtx = w / 2;
        if (rbx > w / 2) rbx = w / 2;
        if (rty > h / 2) rty = h / 2;
        if (rby > h / 2) rby = h / 2;
        if (rty + rby > h) {
            rty = rty * h / (rty + rby);
            rby = rby * h / (rty + rby > 0 ? (rty + rby) : 1);
        }

        int span = (w > 1) ? (w - 1) : 1;

        for (int v = 0; v < h; ++v) {
            int py = y + v;
            if (py < 0 || py >= h_) continue;
            uint8_t* row = bitbuf_ + py * stride_;
            for (int u = 0; u < w; ++u) {
                int px = x + u;
                if (px < 0 || px >= w_) continue;

                int vt = 0;
                int vb = h - 1;
                if (slopeTopPx > 0)      vt = slopeTopPx * u / span;
                else if (slopeTopPx < 0) vt = (-slopeTopPx) * (span - u) / span;
                if (slopeBotPx > 0)      vb = h - 1 - slopeBotPx * u / span;
                else if (slopeBotPx < 0) vb = h - 1 + slopeBotPx * (span - u) / span;

                if (v < vt || v > vb) continue;

                // 上圆角：左上/右上各按上半径判定（横向距离阈值用 rtx，不能用下半的）
                bool inside = true;
                if (rty > 0 && rtx > 0 && (v - vt) < rty) {
                    int duT = -1;
                    if (u < rtx) duT = rtx - u;
                    else if (u >= w - rtx) duT = u - (w - 1 - rtx);
                    if (duT >= 0) {
                        int dv = rty - (v - vt);
                        double q = (double)duT * duT / ((double)rtx * rtx)
                                 + (double)dv * dv / ((double)rty * rty);
                        if (q > 1.0) inside = false;
                    }
                }
                // 下圆角：同理，用下半径 rbx
                if (inside && rby > 0 && rbx > 0 && (vb - v) < rby) {
                    int duB = -1;
                    if (u < rbx) duB = rbx - u;
                    else if (u >= w - rbx) duB = u - (w - 1 - rbx);
                    if (duB >= 0) {
                        int dv = rby - (vb - v);
                        double q = (double)duB * duB / ((double)rbx * rbx)
                                 + (double)dv * dv / ((double)rby * rby);
                        if (q > 1.0) inside = false;
                    }
                }
                if (!inside) continue;

                int byte_idx = px / 8;
                int bit_idx = 7 - (px % 8);
                if (on) row[byte_idx] |= (1 << bit_idx);
                else row[byte_idx] &= ~(1 << bit_idx);
            }
        }
    }

    /**
     * @brief 填充椭圆（心形眼的两瓣、以及后续需要弧形的场合）
     * @param cx,cy 圆心；rx,ry 横/纵半径
     * 用逐像素 (dx/rx)² + (dy/ry)² ≤ 1 判定，rx≠ry 时是真正的椭圆
     */
    void fillEllipse(int cx, int cy, int rx, int ry, uint8_t color)
    {
        if (!bitbuf_ || rx <= 0 || ry <= 0) return;
        bool on = color ? true : false;
        if (parent_) parent_->SetDrewThisFrame(true);
        int y1 = cy - ry, y2 = cy + ry;
        int x1 = cx - rx, x2 = cx + rx;
        if (y1 < 0) y1 = 0;
        if (y2 >= h_) y2 = h_ - 1;
        double ry2 = (double)ry * ry;
        for (int py = y1; py <= y2; ++py) {
            uint8_t* row = bitbuf_ + py * stride_;
            double dy = (double)(py - cy);
            double ky = 1.0 - dy * dy / ry2;
            if (ky < 0) continue;
            double half = rx * sqrt(ky);
            int xa = cx - (int)half;
            int xb = cx + (int)half;
            if (xa < 0) xa = 0;
            if (xb >= w_) xb = w_ - 1;
            for (int px = xa; px <= xb; ++px) {
                int byte_idx = px / 8;
                int bit_idx = 7 - (px % 8);
                if (on) row[byte_idx] |= (1 << bit_idx);
                else row[byte_idx] &= ~(1 << bit_idx);
            }
        }
    }

    /**
     * @brief 画一条 1px 直线（Bresenham；睡觉的 Z 用）
     */
    void drawLine(int x0, int y0, int x1, int y1, uint8_t color)
    {
        if (!bitbuf_) return;
        bool on = color ? true : false;
        if (parent_) parent_->SetDrewThisFrame(true);
        int dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
        int dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
        int sx = (x0 < x1) ? 1 : -1;
        int sy = (y0 < y1) ? 1 : -1;
        int err = dx - dy;
        for (;;) {
            if (x0 >= 0 && x0 < w_ && y0 >= 0 && y0 < h_) {
                uint8_t* row = bitbuf_ + y0 * stride_;
                int byte_idx = x0 / 8;
                int bit_idx = 7 - (x0 % 8);
                if (on) row[byte_idx] |= (1 << bit_idx);
                else row[byte_idx] &= ~(1 << bit_idx);
            }
            if (x0 == x1 && y0 == y1) break;
            int e2 = 2 * err;
            if (e2 > -dy) { err -= dy; x0 += sx; }
            if (e2 < dx)  { err += dx; y0 += sy; }
        }
    }

    /**
     * @brief 在位图缓冲区中绘制一个填充的三角形（用于 RoboEyes 的瞳孔/特殊形状）
     * @param x0,y0  第一个顶点
     * @param x1,y1  第二个顶点
     * @param x2,y2  第三个顶点
     * @param color  颜色值（0=黑色/关闭，非0=白色/开启）
     *
     * 使用边界盒 + 重心坐标算法判断像素是否在三角形内部。
     */
    void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint8_t color) {
        // 计算三角形的边界盒
        int minx = std::min({x0, x1, x2});
        int maxx = std::max({x0, x1, x2});
        int miny = std::min({y0, y1, y2});
        int maxy = std::max({y0, y1, y2});
        if (minx < 0) minx = 0;
        if (miny < 0) miny = 0;
        if (maxx >= w_) maxx = w_ - 1;
        if (maxy >= h_) maxy = h_ - 1;
        bool on = color ? true : false;
        // 边函数：判断点 (x,y) 在直线 (x0,y0)-(x1,y1) 的哪一侧
        auto edge = [](int x0, int y0, int x1, int y1, int x, int y) -> bool {
            return (x - x0) * (y1 - y0) - (y - y0) * (x1 - x0) >= 0;
        };
        if (parent_ && parent_->verbose_logging())
            ESP_LOGI(tag_, "AdafruitShim: fillTriangle x0=%d y0=%d x1=%d y1=%d x2=%d y2=%d color=%d",
                     x0, y0, x1, y1, x2, y2, color);
        if (parent_) parent_->SetDrewThisFrame(true);
        // 逐像素遍历边界盒，使用三个边函数判断是否在三角形内部
        for (int yy = miny; yy <= maxy; ++yy) {
            uint8_t* row = bitbuf_ + yy * stride_;
            for (int xx = minx; xx <= maxx; ++xx) {
                bool b0 = edge(x0, y0, x1, y1, xx, yy);
                bool b1 = edge(x1, y1, x2, y2, xx, yy);
                bool b2 = edge(x2, y2, x0, y0, xx, yy);
                // 点在三角形内部当且仅当三个边函数结果同号（全真或全假）
                if ((b0 && b1 && b2) || (!b0 && !b1 && !b2)) {
                    int byte_idx = xx / 8;
                    int bit_idx = 7 - (xx % 8);
                    if (on) row[byte_idx] |= (1 << bit_idx);
                    else row[byte_idx] &= ~(1 << bit_idx);
                }
            }
        }
    }

private:
    uint8_t* bitbuf_;            // 指向外部 1 位位图缓冲区的指针
    int w_;                      // 屏幕宽度（像素）
    int h_;                      // 屏幕高度（像素）
    int stride_ = 0;             // 每行字节数（= (w+7)/8）
    RoboEyesAdapter* parent_;    // 所属的 RoboEyesAdapter 实例
    const char* tag_;            // 日志标签
};

static const char* TAG = "RoboEyesAdapter";

// 静态哈希表，用于关联 LVGL 定时器与对应的 RoboEyesAdapter 实例
static std::unordered_map<lv_timer_t*, RoboEyesAdapter*> g_timer_map;

/**
 * @brief LVGL 定时器的静态回调函数
 *
 * 通过 g_timer_map 找到定时器对应的适配器实例，然后调用 Update() 更新动画。
 */
void RoboEyesAdapter::RoboEyesTimerCallback(lv_timer_t* timer) {
    auto it = g_timer_map.find(timer);
    if (it != g_timer_map.end()) {
        it->second->Update();
    }
}

RoboEyesAdapter::RoboEyesAdapter() {}

RoboEyesAdapter::~RoboEyesAdapter() {
    // 清理 LVGL 画布对象
    if (canvas_ != nullptr) {
        lv_obj_del(canvas_);
        canvas_ = nullptr;
    }
    // 清理 RGB565 画布缓冲区
    if (canvas_buffer_ != nullptr) {
        delete[] canvas_buffer_;
        canvas_buffer_ = nullptr;
    }
    // 清理内部 1 位位图缓冲区
    if (bit_buffer_ != nullptr) {
        delete[] bit_buffer_;
        bit_buffer_ = nullptr;
    }
    // 清理索引色缓冲区（如果分配过）
    if (indexed_buffer_ != nullptr) {
        delete[] indexed_buffer_;
        indexed_buffer_ = nullptr;
    }
    // 停止并删除面板定时器
    if (panel_timer_ != nullptr) {
        esp_timer_stop(panel_timer_);
        esp_timer_delete(panel_timer_);
        panel_timer_ = nullptr;
    }
    // 删除 RoboEyes 实例和模拟层对象
    if (eyes_obj_) {
        auto eyes_ptr = static_cast<RoboEyes<AdafruitShim>*>(eyes_obj_);
        delete eyes_ptr;
        eyes_obj_ = nullptr;
    }
    if (shim_obj_) {
        auto shim_ptr = static_cast<AdafruitShim*>(shim_obj_);
        delete shim_ptr;
        shim_obj_ = nullptr;
    }
}

/**
 * @brief 初始化适配器
 *
 * 分配内部缓冲区，创建 LVGL 画布，初始化 RoboEyes 引擎，
 * 并启动定时器开始周期性帧更新。
 *
 * @param parent   LVGL 父对象
 * @param width    画布宽度（像素）
 * @param height   画布高度（像素）
 * @param max_fps  最大帧率
 * @param panel_io LCD 面板 IO 句柄（可选）
 * @param panel    LCD 面板句柄（可选）
 * @return true 初始化成功
 */
bool RoboEyesAdapter::Begin(lv_obj_t* parent, int width, int height, int max_fps,
                           esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel) {
    if (initialized_) return true;
    if (width <= 0 || height <= 0 || parent == nullptr) return false;

    // 保存面板句柄（如果提供了，后续会使用直接写屏方式）
    panel_io_ = panel_io;
    panel_ = panel;

    width_ = width;
    height_ = height;
    max_fps_ = max_fps > 0 ? max_fps : 15;

    // 分配内部 1 位压缩位图缓冲区（每行 stride 字节）
    int stride = (width_ + 7) / 8;
    bit_buffer_ = new uint8_t[stride * height_];
    if (bit_buffer_ == nullptr) {
        ESP_LOGE(TAG, "位图缓冲区分配失败");
        return false;
    }
    // 清空位图缓冲区（全部为黑）
    memset(bit_buffer_, 0x00, stride * height_);

    // 分配 RGB565 画布缓冲区，用于 LVGL 显示（回退方案）
    canvas_buffer_ = new lv_color_t[width_ * height_];
    if (canvas_buffer_ == nullptr) {
        ESP_LOGE(TAG, "画布缓冲区分配失败");
        delete[] bit_buffer_;
        bit_buffer_ = nullptr;
        return false;
    }
    // 将画布缓冲初始化为黑色
    for (int i = 0; i < width_ * height_; ++i) canvas_buffer_[i] = lv_color_black();

    // 创建 LVGL 画布对象
    canvas_ = lv_canvas_create(parent);
    if (canvas_ == nullptr) {
        ESP_LOGE(TAG, "lv_canvas_create 失败");
        delete[] canvas_buffer_;
        canvas_buffer_ = nullptr;
        delete[] bit_buffer_;
        bit_buffer_ = nullptr;
        return false;
    }
    lv_obj_set_size(canvas_, width_, height_);
    // 默认不使用索引画布（避免 LVGL 兼容性问题），改用 RGB565 画布
    use_indexed_canvas_ = false;
    if (!use_indexed_canvas_) {
        lv_canvas_set_buffer(canvas_, canvas_buffer_, width_, height_, LV_COLOR_FORMAT_RGB565);
        lv_canvas_fill_bg(canvas_, lv_color_black(), LV_OPA_COVER);
    }

    initialized_ = true;
    if (verbose_logging_)
        ESP_LOGI(TAG, "RoboEyesAdapter 已初始化 %dx%d fps=%d", width_, height_, max_fps_);

    // 创建 Adafruit 模拟层对象，将 RoboEyes 的绘制输出重定向到位图缓冲区
    AdafruitShim* shim = new AdafruitShim(bit_buffer_, width_, height_, this, TAG);
    shim_obj_ = static_cast<void*>(shim);

    // 设置 RoboEyes 库需要的全局颜色定义
    BGCOLOR = 0;    // 背景色 = 黑色
    MAINCOLOR = 1;  // 主色 = 白色

    // 创建 RoboEyes 实例（模板类）并保存为不透明指针
    auto eyes_ptr = new RoboEyes<AdafruitShim>(*shim);
    eyes_obj_ = static_cast<void*>(eyes_ptr);

    // 设置帧率（RoboEyes 使用 millis() 内部计时）
    eyes_ptr->setFramerate(max_fps_);

    // 启用空闲位置随机移动（idle）和自动眨眼功能，让眼睛持续动画
    eyes_ptr->setIdleMode(true, 1, 3);     // 空闲重定位：约每 1 秒 ± 随机偏差
    eyes_ptr->setAutoblinker(true, 3, 4);  // 自动眨眼：约每 3 秒 ± 随机偏差
    // 全局外观（来自网页调参器生成的全局参数段）
    eyes_ptr->setBorderradius(12, 12);
    eyes_ptr->setSpacebetween(5);

    // ★ 2026-11-14 一建好就套上我们的中性眼型（kEyeStyles 的 DEFAULT 行）。
    //   RoboEyes 库自带 DEFAULT 是"两个巨型圆角方块"，只要有一帧没被 SetEmotion 覆盖
    //   就会露出来 —— 用户看到的就是"不是咱们表情里的那个大眼球"
    //   （进网页控制端、暂定音乐后回表情屏时都出现过）。
    eyes_ptr->setMood(DEFAULT);
    ApplyMoodEyeStyle(eyes_ptr, DEFAULT);
    eyes_ptr->setIdleMode(true, 2, 4);

    // 启动 LVGL 定时器用于周期性帧更新
    if (!StartTimer(max_fps_)) {
        ESP_LOGE(TAG, "启动 LVGL 定时器失败");
        delete eyes_ptr;
        eyes_obj_ = nullptr;
        delete shim;
        shim_obj_ = nullptr;
        return false;
    }

    if (verbose_logging_)
        ESP_LOGI(TAG, "RoboEyes 已初始化，定时器 %d fps", max_fps_);
    return true;
}

/**
 * @brief 设置情绪字符串
 * @param mood 情绪名称（例如 "happy", "sad"），不传则默认 "neutral"
 */
void RoboEyesAdapter::SetMood(const char* mood) {
    mood_ = mood ? mood : "neutral";
}

/**
 * @brief 应用上次保存的主要情绪到眼睛
 *
 * 在覆盖模式（好奇/独眼/探索）开关切换后调用此函数，
 * 用于恢复基础表情而不丢失覆盖状态。
 * 此函数是模板函数，实际实例化为 RoboEyes<AdafruitShim> 类型。
 *
 * @tparam T RoboEyes 的模板类型
 * @param eyes_ptr RoboEyes 实例指针
 */
template<typename T>
void RoboEyesAdapter::ApplyLastMainMood(T* eyes_ptr) {
    if (last_main_mood_ == "happy" || last_main_mood_ == "🙂") {
        eyes_ptr->setMood(HAPPY); ApplyMoodEyeStyle(eyes_ptr, HAPPY);
    } else if (last_main_mood_ == "sad" || last_main_mood_ == "😔") {
        eyes_ptr->setMood(SAD); ApplyMoodEyeStyle(eyes_ptr, SAD);
    } else if (last_main_mood_ == "angry" || last_main_mood_ == "😠") {
        eyes_ptr->setMood(ANGRY); ApplyMoodEyeStyle(eyes_ptr, ANGRY);
    } else if (last_main_mood_ == "loving" || last_main_mood_ == "😍") {
        eyes_ptr->setMood(LOVING); ApplyMoodEyeStyle(eyes_ptr, LOVING);
    } else if (last_main_mood_ == "surprised" || last_main_mood_ == "😲") {
        eyes_ptr->setMood(SURPRISED); ApplyMoodEyeStyle(eyes_ptr, SURPRISED);
    } else if (last_main_mood_ == "sleepy" || last_main_mood_ == "😴") {
        eyes_ptr->setMood(SLEEPY); ApplyMoodEyeStyle(eyes_ptr, SLEEPY);
    } else if (last_main_mood_ == "confident" || last_main_mood_ == "😏") {
        eyes_ptr->setMood(EVIL); ApplyMoodEyeStyle(eyes_ptr, EVIL);
    } else if (last_main_mood_ == "laughing" || last_main_mood_ == "😆") {
        eyes_ptr->setMood(LAUGHING); ApplyMoodEyeStyle(eyes_ptr, LAUGHING);
    } else if (last_main_mood_ == "funny" || last_main_mood_ == "😂") {
        eyes_ptr->setMood(FUNNY); ApplyMoodEyeStyle(eyes_ptr, FUNNY);
    } else if (last_main_mood_ == "sad" || last_main_mood_ == "😢") {
        eyes_ptr->setMood(SAD); ApplyMoodEyeStyle(eyes_ptr, SAD);
    } else if (last_main_mood_ == "crying" || last_main_mood_ == "😭") {
        eyes_ptr->setMood(CRYING); ApplyMoodEyeStyle(eyes_ptr, CRYING);
    } else if (last_main_mood_ == "embarrassed" || last_main_mood_ == "😳") {
        eyes_ptr->setMood(EMBARRASSED); ApplyMoodEyeStyle(eyes_ptr, EMBARRASSED);
    } else if (last_main_mood_ == "shocked" || last_main_mood_ == "😱") {
        eyes_ptr->setMood(SHOCKED); ApplyMoodEyeStyle(eyes_ptr, SHOCKED);
    } else if (last_main_mood_ == "thinking" || last_main_mood_ == "🤔") {
        eyes_ptr->setMood(THINKING); ApplyMoodEyeStyle(eyes_ptr, THINKING);
    } else if (last_main_mood_ == "winking" || last_main_mood_ == "😉") {
        eyes_ptr->setMood(WINKING); ApplyMoodEyeStyle(eyes_ptr, WINKING);
    } else if (last_main_mood_ == "cool" || last_main_mood_ == "😎") {
        eyes_ptr->setMood(COOL); ApplyMoodEyeStyle(eyes_ptr, COOL);
    } else if (last_main_mood_ == "delicious" || last_main_mood_ == "🤤") {
        eyes_ptr->setMood(DELICIOUS); ApplyMoodEyeStyle(eyes_ptr, DELICIOUS);
    } else if (last_main_mood_ == "kissy" || last_main_mood_ == "😘") {
        eyes_ptr->setMood(KISSY); ApplyMoodEyeStyle(eyes_ptr, KISSY);
    } else if (last_main_mood_ == "silly" || last_main_mood_ == "😜") {
        eyes_ptr->setMood(SILLY); ApplyMoodEyeStyle(eyes_ptr, SILLY);
    } else if (last_main_mood_ == "confused" || last_main_mood_ == "🙄") {
        eyes_ptr->setMood(CONFUSED); ApplyMoodEyeStyle(eyes_ptr, CONFUSED);
    } else {
        // 默认 / 中性表情
        eyes_ptr->setMood(DEFAULT); ApplyMoodEyeStyle(eyes_ptr, DEFAULT);
    }
}

// 为模板函数 RoboEyes<AdafruitShim> 生成实例化
template void RoboEyesAdapter::ApplyLastMainMood(RoboEyes<AdafruitShim>*);

/**
 * @brief 设置动画表情（核心函数）
 *
 * 将表情名称设置为对应的 RoboEyes 表情。支持：
 * - 基础表情：happy/sad/angry/loving/surprised/sleepy/evil
 * - Emoji 名称：🙂/😆/😂/😔/😠/😭/😍/😲/🤔/😉...
 * - 覆盖模式开关：curious_on/curious_off、cyclops_on/cyclops_off、
 *                 explore_on/explore_off、sweat
 * - 特殊效果：laugh（大笑动画）、default（重置）、thinking（思考）
 *
 * 覆盖模式的状态（好奇/独眼/探索）会被保存到成员变量中，
 * 在切换表情时通过函数末尾的恢复逻辑重新应用，确保状态跨表情持久。
 *
 * @param emotion 表情名称字符串
 */
void RoboEyesAdapter::SetEmotion(const char* emotion) {
    if (!initialized_ || eyes_obj_ == nullptr) return;

    if (emotion == nullptr) emotion = "neutral";
    // ★ 2026-11-14 记住最近一次表情：Pause/Resume（音乐 ↔ 表情屏来回切）后要重新套一遍
    last_emotion_ = emotion;

    auto eyes_ptr = static_cast<RoboEyes<AdafruitShim>*>(eyes_obj_);

    // 重置所有非持久化的特殊效果——注意：idleMode 始终启用（类似自动眨眼），
    // 所以这里不重置它。好奇和独眼是持久化覆盖，也不在这里清除，
    // 而是保留到函数末尾统一恢复。
    eyes_ptr->setSweat(false);        // 清除汗滴效果
    eyes_ptr->setHFlicker(false);     // 清除水平抖动
    eyes_ptr->setVFlicker(false);     // 清除垂直抖动

    // 根据 emotion 字符串匹配对应的 RoboEyes 表情
    if (strcmp(emotion, "smile") == 0) {
        // smile -> happy（开心）
        last_main_mood_ = "🙂";
        eyes_ptr->setMood(HAPPY); ApplyMoodEyeStyle(eyes_ptr, HAPPY);
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 HAPPY (smile)");
    } else if (strcmp(emotion, "laugh") == 0) {
        // laugh -> laughing（大笑动画+表情）
        last_main_mood_ = "laughing";
        eyes_ptr->setMood(LAUGHING); ApplyMoodEyeStyle(eyes_ptr, LAUGHING);
        eyes_ptr->anim_laugh();
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 LAUGHING (laugh)");
    } else if (strcmp(emotion, "cry") == 0) {
        // cry -> crying（大哭）
        last_main_mood_ = "crying";
        eyes_ptr->setMood(CRYING); ApplyMoodEyeStyle(eyes_ptr, CRYING);
        eyes_ptr->setTear(true);
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 CRYING (cry)");
    } else if (strcmp(emotion, "wink") == 0) {
        // wink -> winking（眨眼/媚眼）
        last_main_mood_ = "winking";
        eyes_ptr->setMood(WINKING); ApplyMoodEyeStyle(eyes_ptr, WINKING);
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 WINKING (wink)");
    } else if (strcmp(emotion, "😶") == 0 || strcmp(emotion, "neutral") == 0) {
        // 1. 😶 - 中性（默认表情）
        last_main_mood_ = "default";
        eyes_ptr->setMood(DEFAULT); ApplyMoodEyeStyle(eyes_ptr, DEFAULT);
        eyes_ptr->setIdleMode(true, 2, 4);  // 中等空闲移动频率
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 NEUTRAL (😶)");
    } else if (strcmp(emotion, "🙂") == 0 || strcmp(emotion, "happy") == 0) {
        // 2. 🙂 - 开心（动画效果）
        last_main_mood_ = "🙂";
        eyes_ptr->setMood(HAPPY); ApplyMoodEyeStyle(eyes_ptr, HAPPY);
        eyes_ptr->setIdleMode(true, 1, 6);  // 轻柔的开心移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 HAPPY (🙂)");
    } else if (strcmp(emotion, "😆") == 0 || strcmp(emotion, "laughing") == 0) {
        // 3. 😆 - 大笑（表情模式8）
        last_main_mood_ = "laughing";
        eyes_ptr->setMood(LAUGHING); ApplyMoodEyeStyle(eyes_ptr, LAUGHING);
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 LAUGHING (😆)");
    } else if (strcmp(emotion, "😂") == 0 || strcmp(emotion, "funny") == 0) {
        // 4. 😂 - 搞笑（表情模式9）
        last_main_mood_ = "funny";
        eyes_ptr->setMood(FUNNY); ApplyMoodEyeStyle(eyes_ptr, FUNNY);
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 FUNNY (😂)");
    } else if (strcmp(emotion, "😔") == 0 || strcmp(emotion, "sad") == 0) {
        // 5. 😔 - 悲伤（表情模式10）
        last_main_mood_ = "sad";
        eyes_ptr->setMood(SAD); ApplyMoodEyeStyle(eyes_ptr, SAD);
        eyes_ptr->setIdleMode(true, 1, 8);  // 非常缓慢的悲伤移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 SAD (😔)");
    } else if (strcmp(emotion, "😠") == 0 || strcmp(emotion, "angry") == 0) {
        // 6. 😠 - 生气（快速攻击性移动）
        last_main_mood_ = "😠";
        eyes_ptr->setMood(ANGRY); ApplyMoodEyeStyle(eyes_ptr, ANGRY);
        eyes_ptr->setIdleMode(true, 2, 2);  // 快速的生气移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 ANGRY (😠)");
    } else if (strcmp(emotion, "😭") == 0 || strcmp(emotion, "crying") == 0) {
        // 7. 😭 - 大哭（表情模式11）
        last_main_mood_ = "crying";
        eyes_ptr->setMood(CRYING); ApplyMoodEyeStyle(eyes_ptr, CRYING);
        //eyes_ptr->setSweat(true);
        eyes_ptr->setIdleMode(true, 1, 5);  // 缓慢的哭泣移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 CRYING (😭)");
    } else if (strcmp(emotion, "😍") == 0 || strcmp(emotion, "loving") == 0) {
        // 8. 😍 - 爱慕（心形眼效果）
        last_main_mood_ = "😍";
        eyes_ptr->setMood(LOVING); ApplyMoodEyeStyle(eyes_ptr, LOVING);
        eyes_ptr->setIdleMode(true, 1, 7);  // 温柔的爱慕移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 LOVING (😍)");
    } else if (strcmp(emotion, "😳") == 0 || strcmp(emotion, "embarrassed") == 0) {
        // 9. 😳 - 尴尬（表情模式12）
        last_main_mood_ = "embarrassed";
        eyes_ptr->setMood(EMBARRASSED); ApplyMoodEyeStyle(eyes_ptr, EMBARRASSED);
        eyes_ptr->setIdleMode(true, 2, 2);  // 频繁的空闲移动（不安）
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 EMBARRASSED (😳)");
    } else if (strcmp(emotion, "😲") == 0 || strcmp(emotion, "surprised") == 0) {
        // 10. 😲 - 惊讶
        last_main_mood_ = "😲";
        eyes_ptr->setMood(SURPRISED); ApplyMoodEyeStyle(eyes_ptr, SURPRISED);
        eyes_ptr->setIdleMode(true, 2, 1);  // 快速的惊讶移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 SURPRISED (😲)");
    } else if (strcmp(emotion, "😱") == 0 || strcmp(emotion, "shocked") == 0) {
        // 11. 😱 - 震惊（表情模式13）
        last_main_mood_ = "shocked";
        eyes_ptr->setMood(SHOCKED); ApplyMoodEyeStyle(eyes_ptr, SHOCKED);
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 SHOCKED (😱)");
    } else if (strcmp(emotion, "🤔") == 0 || strcmp(emotion, "thinking") == 0) {
        // 12. 🤔 - 思考（表情模式14）
        last_main_mood_ = "thinking";
        eyes_ptr->setMood(THINKING); ApplyMoodEyeStyle(eyes_ptr, THINKING);
        eyes_ptr->setIdleMode(true, 2, 2);  // 思考时左右张望
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 THINKING (🤔)");
    } else if (strcmp(emotion, "😉") == 0 || strcmp(emotion, "winking") == 0) {
        // 13. 😉 - 眨眼/媚眼（表情模式15）
        last_main_mood_ = "winking";
        eyes_ptr->setMood(WINKING); ApplyMoodEyeStyle(eyes_ptr, WINKING);
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 WINKING (😉)");
    } else if (strcmp(emotion, "😎") == 0 || strcmp(emotion, "cool") == 0) {
        // 14. 😎 - 酷（表情模式16）
        last_main_mood_ = "cool";
        eyes_ptr->setMood(COOL); ApplyMoodEyeStyle(eyes_ptr, COOL);
        eyes_ptr->setIdleMode(true, 1, 10);  // 非常缓慢的酷炫移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 COOL (😎)");
    } else if (strcmp(emotion, "😌") == 0 || strcmp(emotion, "relaxed") == 0) {
        // 15. 😌 - 放松（极慢移动）
        last_main_mood_ = "🙂";
        eyes_ptr->setMood(HAPPY); ApplyMoodEyeStyle(eyes_ptr, HAPPY);
        eyes_ptr->setIdleMode(true, 1, 12);  // 极慢的放松移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 RELAXED (😌)");
    } else if (strcmp(emotion, "🤤") == 0 || strcmp(emotion, "delicious") == 0) {
        // 16. 🤤 - 美味/流口水（表情模式17）
        last_main_mood_ = "delicious";
        eyes_ptr->setMood(DELICIOUS); ApplyMoodEyeStyle(eyes_ptr, DELICIOUS);
        eyes_ptr->setIdleMode(true, 1, 8);  // 缓慢的品鉴移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 DELICIOUS (🤤)");
    } else if (strcmp(emotion, "😘") == 0 || strcmp(emotion, "kissy") == 0) {
        // 17. 😘 - 飞吻（表情模式18）
        last_main_mood_ = "kissy";
        eyes_ptr->setMood(KISSY); ApplyMoodEyeStyle(eyes_ptr, KISSY);
        eyes_ptr->setIdleMode(true, 2, 3);  // 俏皮的飞吻移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 KISSY (😘)");
    } else if (strcmp(emotion, "😏") == 0 || strcmp(emotion, "confident") == 0) {
        // 18. 😏 - 自信/得意（使用 EVIL 邪眼效果）
        last_main_mood_ = "confident";
        eyes_ptr->setMood(EVIL); ApplyMoodEyeStyle(eyes_ptr, EVIL);
        eyes_ptr->setIdleMode(true, 1, 9);  // 缓慢的自信移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 CONFIDENT/EVIL (😏)");
    } else if (strcmp(emotion, "😴") == 0 || strcmp(emotion, "sleepy") == 0) {
        // 19. 😴 - 困倦/睡觉
        last_main_mood_ = "😴";
        eyes_ptr->setMood(SLEEPY); ApplyMoodEyeStyle(eyes_ptr, SLEEPY);
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 SLEEPY (😴)");
    } else if (strcmp(emotion, "😜") == 0 || strcmp(emotion, "silly") == 0) {
        // 20. 😜 - 搞怪/吐舌（表情模式19）
        last_main_mood_ = "silly";
        eyes_ptr->setMood(SILLY); ApplyMoodEyeStyle(eyes_ptr, SILLY);
        eyes_ptr->setIdleMode(true, 1, 5);  // 活泼的搞怪移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 SILLY (😜)");
    } else if (strcmp(emotion, "🙄") == 0 || strcmp(emotion, "confused") == 0) {
        // 21. 🙄 - 困惑（表情模式20）
        last_main_mood_ = "confused";
        eyes_ptr->setMood(CONFUSED); ApplyMoodEyeStyle(eyes_ptr, CONFUSED);
        eyes_ptr->setIdleMode(true, 3, 1);  // 更加频繁的困惑移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 CONFUSED (🙄)");
    } else if (strcmp(emotion, "tired") == 0) {
        // tired -> 疲惫（TIRED 情绪 + 汗滴）
        last_main_mood_ = "😔";
        eyes_ptr->setMood(TIRED); ApplyMoodEyeStyle(eyes_ptr, TIRED);
        eyes_ptr->setIdleMode(true, 1, 6);  // 缓慢的疲惫移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 TIRED");
    } else if (strcmp(emotion, "evil") == 0) {
        // evil -> 邪恶（狡诈移动）
        last_main_mood_ = "evil";
        eyes_ptr->setMood(EVIL); ApplyMoodEyeStyle(eyes_ptr, EVIL);
        eyes_ptr->setIdleMode(true, 2, 3);  // 狡猾的邪恶移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 EVIL");
    } else if (strcmp(emotion, "sweat") == 0) {
        // sweat -> 覆盖效果：添加汗滴，保持当前主要情绪
        sweat_on_ = true;
        ApplyLastMainMood(eyes_ptr);
        eyes_ptr->setSweat(true);
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 SWEAT（覆盖在 %s 之上）", last_main_mood_.c_str());
    } else if (strcmp(emotion, "sweat_on") == 0) {
        // sweat_on -> 同 sweat
        sweat_on_ = true;
        ApplyLastMainMood(eyes_ptr);
        eyes_ptr->setSweat(true);
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 SWEAT_ON（覆盖在 %s 之上）", last_main_mood_.c_str());
    } else if (strcmp(emotion, "sweat_off") == 0) {
        // sweat_off -> 关闭汗滴效果
        sweat_on_ = false;
        ApplyLastMainMood(eyes_ptr);
        eyes_ptr->setSweat(false);
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 SWEAT_OFF（关闭汗滴）");
    } else if (strcmp(emotion, "tear_on") == 0) {
        // tear_on -> 覆盖效果：添加泪滴，保持当前主要情绪
        tear_on_ = true;
        ApplyLastMainMood(eyes_ptr);
        eyes_ptr->setTear(true);
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 TEAR_ON（覆盖在 %s 之上）", last_main_mood_.c_str());
    } else if (strcmp(emotion, "tear_off") == 0) {
        // tear_off -> 关闭泪滴效果
        tear_on_ = false;
        ApplyLastMainMood(eyes_ptr);
        eyes_ptr->setTear(false);
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 TEAR_OFF（关闭泪滴）");
    } else if (strcmp(emotion, "default") == 0) {
        // default -> 重置所有效果为默认
        last_main_mood_ = "default";
        eyes_ptr->setMood(DEFAULT); ApplyMoodEyeStyle(eyes_ptr, DEFAULT);
        eyes_ptr->setIdleMode(true, 2, 4);
        eyes_ptr->setSweat(false);
        eyes_ptr->setTear(false);
        eyes_ptr->setCuriosity(false);
        eyes_ptr->setHFlicker(false);
        eyes_ptr->setVFlicker(false);
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 DEFAULT");
    } else if (strcmp(emotion, "wake") == 0) {
        // 22. wake - 唤醒（困倦到清醒过渡）
        last_main_mood_ = "😴";
        eyes_ptr->setMood(SLEEPY); ApplyMoodEyeStyle(eyes_ptr, SLEEPY);
        eyes_ptr->setIdleMode(true, 2, 3);  // 苏醒中的移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 WAKE（困倦动画）");
    } else if (strcmp(emotion, "listening") == 0) {
        // 23. listening - 倾听/聆听（专注的表情）
        last_main_mood_ = "🙂";
        eyes_ptr->setMood(HAPPY); ApplyMoodEyeStyle(eyes_ptr, HAPPY);
        eyes_ptr->setIdleMode(true, 1, 4);  // 缓慢专注的倾听移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 LISTENING（倾听）");
    } else if (strcmp(emotion, "speaking") == 0) {
        // 24. speaking - 说话：独立的 SPEAKING 表情（眼球上移 + 嘴巴一张一合）
        last_main_mood_ = "🙂";
        eyes_ptr->setMood(SPEAKING);
        ApplyMoodEyeStyle(eyes_ptr, SPEAKING);
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 SPEAKING（说话）");
    } else if (strcmp(emotion, "excited") == 0) {
        // 25. excited - 兴奋（跳跃动画）
        last_main_mood_ = "🙂";
        eyes_ptr->setMood(HAPPY); ApplyMoodEyeStyle(eyes_ptr, HAPPY);
        eyes_ptr->setVFlicker(true, 8);  // 兴奋上下跳跃
        eyes_ptr->setIdleMode(true, 1, 2);  // 快速随机移动
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 EXCITED（兴奋跳跃）");
    } else if (strcmp(emotion, "twinkle") == 0) {
        // 26. twinkle - 闪烁（魔法般的效果）
        last_main_mood_ = "🙂";
        eyes_ptr->setMood(HAPPY); ApplyMoodEyeStyle(eyes_ptr, HAPPY);
        eyes_ptr->setHFlicker(true, 3);  // 轻柔的左右闪烁
        eyes_ptr->setVFlicker(true, 3);  // 轻柔的上下闪烁
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 TWINKLE（闪烁）");
    } else if (strcmp(emotion, "bounce") == 0) {
        // 27. bounce - 弹跳（活泼的动画）
        last_main_mood_ = "🙂";
        eyes_ptr->setMood(HAPPY); ApplyMoodEyeStyle(eyes_ptr, HAPPY);
        eyes_ptr->setVFlicker(true, 12);  // 大幅度的弹跳
        eyes_ptr->setIdleMode(true, 1, 1);  // 极其频繁的位置变化
        if (verbose_logging_) ESP_LOGI(TAG, "设置眼睛为 BOUNCE（弹跳）");
    } else if (strcmp(emotion, "pulse_on") == 0) {
        // 尺寸跳动 ON —— 和独眼/好奇/汗滴一样是可叠加的持久状态
        pulse_on_ = true;
        eyes_ptr->setSizePulse(true, size_pulse_amp_, size_pulse_period_, size_pulse_mode_);
        if (verbose_logging_) ESP_LOGI(TAG, "尺寸跳动 ON（幅度 %d%%，周期 %dms，模式 %d）",
                                       size_pulse_amp_, size_pulse_period_, size_pulse_mode_);
    } else if (strcmp(emotion, "pulse_off") == 0) {
        // 尺寸跳动 OFF
        pulse_on_ = false;
        eyes_ptr->setSizePulse(false);
        if (verbose_logging_) ESP_LOGI(TAG, "尺寸跳动 OFF");
    } else if (strcmp(emotion, "pulse") == 0) {
        // pulse 单独用 = 切换
        pulse_on_ = !pulse_on_;
        eyes_ptr->setSizePulse(pulse_on_, size_pulse_amp_, size_pulse_period_, size_pulse_mode_);
        if (verbose_logging_) ESP_LOGI(TAG, "尺寸跳动切换为 %s", pulse_on_ ? "ON" : "OFF");
    } else if (strcmp(emotion, "cyclops_on") == 0) {
        // 独眼模式 ON —— 保存持久化状态并应用
        cyclops_on_ = true;
        eyes_ptr->setCyclops(true);
        ApplyLastMainMood(eyes_ptr);
        if (verbose_logging_) ESP_LOGI(TAG, "独眼模式 ON（覆盖在 %s 之上）", last_main_mood_.c_str());
    } else if (strcmp(emotion, "cyclops_off") == 0) {
        // 独眼模式 OFF —— 保存持久化状态并应用
        cyclops_on_ = false;
        eyes_ptr->setCyclops(false);
        ApplyLastMainMood(eyes_ptr);
        if (verbose_logging_) ESP_LOGI(TAG, "独眼模式 OFF（覆盖在 %s 之上）", last_main_mood_.c_str());
    } else if (strcmp(emotion, "curious_on") == 0) {
        // 好奇模式 ON —— 保存持久化状态并应用
        curiosity_on_ = true;
        eyes_ptr->setCuriosity(true);
        ApplyLastMainMood(eyes_ptr);
        if (verbose_logging_) ESP_LOGI(TAG, "好奇模式 ON（覆盖在 %s 之上）", last_main_mood_.c_str());
    } else if (strcmp(emotion, "curious_off") == 0) {
        // 好奇模式 OFF —— 保存持久化状态并应用
        curiosity_on_ = false;
        eyes_ptr->setCuriosity(false);
        ApplyLastMainMood(eyes_ptr);
        if (verbose_logging_) ESP_LOGI(TAG, "好奇模式 OFF（覆盖在 %s 之上）", last_main_mood_.c_str());
    } else if (strcmp(emotion, "explore_on") == 0) {
        // 探索模式 ON —— 保存持久化状态并应用
        explore_on_ = true;
        // 探索模式 = 空闲漫游模式（眼球频繁随机漂移）
        eyes_ptr->setIdleMode(true, 1, 3);
        ApplyLastMainMood(eyes_ptr);
        if (verbose_logging_) ESP_LOGI(TAG, "探索模式 ON（覆盖在 %s 之上）", last_main_mood_.c_str());
    } else if (strcmp(emotion, "explore_off") == 0) {
        // 探索模式 OFF —— 保存持久化状态并应用
        explore_on_ = false;
        eyes_ptr->setIdleMode(true, 2, 4);  // 恢复默认空闲移动频率
        ApplyLastMainMood(eyes_ptr);
        if (verbose_logging_) ESP_LOGI(TAG, "探索模式 OFF（覆盖在 %s 之上）", last_main_mood_.c_str());
    } else {
        // 对于未知的表情字符串，默认为中性
        eyes_ptr->setMood(DEFAULT); ApplyMoodEyeStyle(eyes_ptr, DEFAULT);
        eyes_ptr->setIdleMode(true, 2, 4);  // 中等空闲移动频率
        if (verbose_logging_) ESP_LOGI(TAG, "未知表情 '%s'，已设置为 DEFAULT", emotion);
    }

    // 重新应用持久化的覆盖状态（确保独眼/好奇/汗滴/泪滴跨表情保存）
    if (cyclops_on_) {
        eyes_ptr->setCyclops(true);
    }
    if (curiosity_on_) {
        eyes_ptr->setCuriosity(true);
    }
    if (sweat_on_) {
        eyes_ptr->setSweat(true);
    }
    if (tear_on_) {
        eyes_ptr->setTear(true);
    }
}

/**
 * @brief 绘制一帧动画
 *
 * 调用 RoboEyes 的 update() 方法渲染到内部 1 位位图缓冲区，
 * 然后将位图转换为 LVGL 画布的 RGB565 格式（或直接写屏）。
 * 如果 RoboEyes 没有绘制任何内容，则绘制测试棋盘格图案。
 */
void RoboEyesAdapter::DrawFrame() {
    if (!initialized_ || bit_buffer_ == nullptr || canvas_buffer_ == nullptr) return;

    // 重置当前帧的绘制标记
    drew_this_frame_ = false;

    // 如果 RoboEyes 实例存在，调用其 update() 渲染到位图缓冲区
    if (eyes_obj_) {
        if (verbose_logging_) ESP_LOGI(TAG, "使用 RoboEyes 绘制");
        auto eyes_ptr = static_cast<RoboEyes<AdafruitShim>*>(eyes_obj_);
        eyes_ptr->update();

        // 将 1 位位图转换为画布缓冲区（索引 1 位或 RGB565）
        int stride = (width_ + 7) / 8;
        if (use_indexed_canvas_ && indexed_buffer_ != nullptr) {
            // 索引色模式：调色板占前 4 字节（2 个 uint16），位数据紧随其后
            int pal_bytes = sizeof(uint16_t) * 2;
            memcpy(indexed_buffer_ + pal_bytes, bit_buffer_, stride * height_);
        } else {
            // RGB565 模式：逐像素转换，白色 = lv_color_white()，黑色 = lv_color_black()
            for (int y = 0; y < height_; ++y) {
                uint8_t* row = bit_buffer_ + y * stride;
                for (int x = 0; x < width_; ++x) {
                    int byte_idx = x / 8;
                    int bit_idx = 7 - (x % 8);
                    bool on = (row[byte_idx] >> bit_idx) & 0x1;
                    canvas_buffer_[y * width_ + x] = on ? lv_color_white() : lv_color_black();
                }
            }
        }

        // 快速统计白色像素数量（用于调试）
        int white_count = 0;
        if (use_indexed_canvas_ && indexed_buffer_ != nullptr) {
            int stride_local = (width_ + 7) / 8;
            for (int y = 0; y < height_; ++y) {
                uint8_t* row = indexed_buffer_ + sizeof(uint16_t)*2 + y * stride_local;
                for (int b = 0; b < stride_local; ++b) {
                    white_count += __builtin_popcount((unsigned)row[b]);
                }
            }
        } else {
            for (int i = 0; i < width_ * height_; ++i) {
                if (lv_color_to_u16(canvas_buffer_[i]) != 0x0000) ++white_count;
            }
        }
        if (verbose_logging_) ESP_LOGI(TAG, "转换后画布白色像素数: %d", white_count);

        // 如果提供了面板句柄，直接写屏并返回（跳过 LVGL 画布更新）
        if (panel_ != nullptr) {
            if (verbose_logging_) ESP_LOGI(TAG, "直接刷帧到面板");
            FlushToPanel();
            return;
        }

        // 周期调试转储（约每秒一次），帮助定位位图排序问题
        frame_counter_++;
        if ((frame_counter_ % (max_fps_ > 0 ? max_fps_ : 30)) == 0) {
            int dump_bytes = (stride * height_) >= 16 ? 16 : (stride * height_);
            char buf[256];
            int pos = 0;
            if (verbose_logging_) {
                pos += snprintf(buf + pos, sizeof(buf) - pos, "位图:");
                for (int i = 0; i < dump_bytes; ++i)
                    pos += snprintf(buf + pos, sizeof(buf) - pos, " %02X", bit_buffer_[i]);
                ESP_LOGI(TAG, "%s", buf);
            }
            pos = 0;
            if (use_indexed_canvas_ && indexed_buffer_ != nullptr) {
                int pal_bytes = sizeof(uint16_t) * 2;
                int dump_bytes2 = dump_bytes;
                if (verbose_logging_) {
                    pos += snprintf(buf + pos, sizeof(buf) - pos, "索引色:");
                    for (int i = 0; i < dump_bytes2; ++i)
                        pos += snprintf(buf + pos, sizeof(buf) - pos, " %02X", indexed_buffer_[pal_bytes + i]);
                    ESP_LOGI(TAG, "%s", buf);
                }
            } else {
                if (verbose_logging_) {
                    pos += snprintf(buf + pos, sizeof(buf) - pos, "画布:");
                    int dump_pixels = (width_ * height_) >= 16 ? 16 : (width_ * height_);
                    for (int i = 0; i < dump_pixels; ++i) {
                        uint16_t v = lv_color_to_u16(canvas_buffer_[i]);
                        pos += snprintf(buf + pos, sizeof(buf) - pos, " %04X", v);
                    }
                    ESP_LOGI(TAG, "%s", buf);
                }
            }
        }
        // 使 LVGL 画布失效，触发重绘
        lv_obj_invalidate(canvas_);

        // 如果 RoboEyes 当前帧没有进行任何绘制调用，绘制测试图案
        if (!drew_this_frame_) {
            ESP_LOGW(TAG, "RoboEyes 当前帧未绘制内容，绘制测试图案");
            DrawTestPattern();
        }
        return;
    }
    if (verbose_logging_) ESP_LOGI(TAG, "绘制演示眼睛（RoboEyes 不可用）");

    // 回退方案：RoboEyes 不可用时绘制简单的演示眼睛
    int stride = (width_ + 7) / 8;
    memset(bit_buffer_, 0x00, stride * height_);
    for (int i = 0; i < width_ * height_; ++i) canvas_buffer_[i] = lv_color_black();

    int eye_w = width_ / 4;
    int eye_h = height_ / 2;
    int spacing = width_ / 8;
    int left_x = width_ / 2 - spacing/2 - eye_w;
    int right_x = width_ / 2 + spacing/2;
    int y = (height_ - eye_h) / 2;

    // 眨眼模拟：每 60 帧眨一次眼
    int blink_period = 60;
    int blink_frame = frame_counter_ % blink_period;
    bool closing = (blink_frame >= 58);
    int eye_h_draw = eye_h;
    if (closing) {
        eye_h_draw = eye_h / 10;  // 几乎闭合
        y = (height_ - eye_h_draw) / 2;
    }

    // 在位图缓冲区中绘制填充矩形的辅助 lambda 函数
    auto fill_rect_bits = [&](int bx1, int by1, int bx2, int by2, bool on) {
        if (bx1 < 0) bx1 = 0;
        if (by1 < 0) by1 = 0;
        if (bx2 >= width_) bx2 = width_ - 1;
        if (by2 >= height_) by2 = height_ - 1;
        int stride_local = (width_ + 7) / 8;
        for (int yy = by1; yy <= by2; ++yy) {
            uint8_t* row = bit_buffer_ + yy * stride_local;
            for (int xx = bx1; xx <= bx2; ++xx) {
                int byte_idx = xx / 8;
                int bit_idx = 7 - (xx % 8);
                if (on) row[byte_idx] |= (1 << bit_idx);
                else row[byte_idx] &= ~(1 << bit_idx);
            }
        }
    };

    // 绘制左右眼睛（白色矩形）
    fill_rect_bits(left_x, y, left_x + eye_w - 1, y + eye_h_draw - 1, true);
    fill_rect_bits(right_x, y, right_x + eye_w - 1, y + eye_h_draw - 1, true);

    // 绘制瞳孔（黑色小矩形）
    int psize = (eye_w/6) > 1 ? (eye_w/6) : 1;
    int lp_x = left_x + eye_w/2 - psize/2;
    int rp_x = right_x + eye_w/2 - psize/2;
    int p_y = y + eye_h_draw/2 - psize/2;
    fill_rect_bits(lp_x, p_y, lp_x + psize - 1, p_y + psize - 1, false);
    fill_rect_bits(rp_x, p_y, rp_x + psize - 1, p_y + psize - 1, false);

    frame_counter_++;
}

/**
 * @brief 绘制测试棋盘格图案
 *
 * 用于调试显示系统是否正常工作。绘制 8x8 像素的交替黑白棋盘格。
 */
void RoboEyesAdapter::DrawTestPattern() {
    if (!bit_buffer_ || !canvas_buffer_) return;

    int stride = (width_ + 7) / 8;

    // 清空位图缓冲区
    memset(bit_buffer_, 0, stride * height_);

    // 绘制交替棋盘格
    for (int y = 0; y < height_; ++y) {
        uint8_t* row = bit_buffer_ + y * stride;
        for (int x = 0; x < width_; ++x) {
            bool on = ((x / 8) + (y / 8)) % 2 == 0;
            int byte_idx = x / 8;
            int bit_idx = 7 - (x % 8);
            if (on) row[byte_idx] |= (1 << bit_idx);
            else row[byte_idx] &= ~(1 << bit_idx);
        }
    }

    // 转换为画布缓冲区
    for (int y = 0; y < height_; ++y) {
        uint8_t* row = bit_buffer_ + y * stride;
        for (int x = 0; x < width_; ++x) {
            int byte_idx = x / 8;
            int bit_idx = 7 - (x % 8);
            bool on = (row[byte_idx] >> bit_idx) & 0x1;
            canvas_buffer_[y * width_ + x] = on ? lv_color_white() : lv_color_black();
        }
    }

    if (verbose_logging_) ESP_LOGI(TAG, "已绘制测试棋盘格图案");
}

/**
 * @brief 更新帧（由定时器周期性调用）
 *
 * 调用 DrawFrame() 绘制新的一帧，然后确保画布缓冲区已更新。
 */
void RoboEyesAdapter::Update() {
    if (!initialized_) return;
    DrawFrame();
    // DrawFrame 已经转换了画布缓冲区（或直接写屏），不需要额外操作。
}

/**
 * @brief 启动定时器
 *
 * 根据是否提供了面板句柄，选择创建 FreeRTOS 任务或 LVGL 定时器来驱动帧更新。
 *
 * @param fps 目标帧率
 * @return true 启动成功
 */
bool RoboEyesAdapter::StartTimer(int fps) {
    if (update_timer_ != nullptr) {
        ESP_LOGW(TAG, "定时器已在运行");
        return true;
    }

    int interval_ms = 1000 / fps;
    if (interval_ms < 1) interval_ms = 1;

    // 如果提供了面板句柄，使用独立的 FreeRTOS 任务驱动帧更新
    if (panel_ != nullptr) {
        if (panel_task_ != nullptr) {
            // ★ 任务已经在跑（Pause 只是让它空转，不删任务）→ 直接复用，
            //   绝不重复创建：两个眼睛任务会同时往同一个 I2C 面板发事务。
            panel_task_running_ = true;
            return true;
        }
        panel_task_running_ = true;
        BaseType_t rc = xTaskCreatePinnedToCore(
            [](void* arg) {
                RoboEyesAdapter* self = static_cast<RoboEyesAdapter*>(arg);
                int delay_ms = 1000 / (self->max_fps_ > 0 ? self->max_fps_ : 15);
                if (delay_ms < 1) delay_ms = 1;
                while (self->panel_task_running_) {
                    if (!self->paused_) {
                        self->drawing_ = true;
                        self->Update();
                        self->drawing_ = false;
                    }
                    vTaskDelay(pdMS_TO_TICKS(delay_ms));
                }
                // 自己清句柄：Pause()/StopTimer() 靠它判断"任务真的退出了"
                self->panel_task_ = nullptr;
                vTaskDelete(nullptr);
            },
            "roboeyes_panel_task",  // 任务名称
            4096,                   // 堆栈大小（字节）
            this,                   // 传入的上下文参数
            // ★ 2026-11-21 原来是最低优先级 tskIDLE_PRIORITY+1 且绑核 0，而核 0 上
            //   跑着 prio-8 的 audio_input（WakeNet 常驻 + MultiNet detect）→
            //   眼睛任务被饿死，一帧要几百 ms 才画得完：
            //   · 用户看到的"眼球出来卡卡的"就是它；
            //   · Pause() 等不到这一帧结束，LVGL 抢在眼睛任务写 I2C 的同一时刻也去写
            //     面板 → i2c 驱动状态被打乱 → IllegalInstruction / WDT 重启。
            //   现在：优先级 5（高于解码2/下载3/输出4，低于识别8）+ 绑核 1
            //   （核 1 上只有 prio-1 的 LVGL 任务，眼睛活动期间 LVGL 本来就是停的）。
            tskIDLE_PRIORITY + 5,
            &panel_task_,
#if CONFIG_SOC_CPU_CORES_NUM > 1
            1                       // 绑定到核心 1（留给显示，别和语音识别抢核）
#else
            tskNO_AFFINITY          // 不绑定核心
#endif
        );
        if (rc != pdPASS) {
            ESP_LOGE(TAG, "创建面板任务失败: %d", rc);
            panel_task_ = nullptr;
            panel_task_running_ = false;
            return false;
        }
        if (verbose_logging_)
            ESP_LOGI(TAG, "已启动面板任务，更新间隔 ~%dms", interval_ms);
        return true;
    } else {
        // 无面板句柄时使用 LVGL 定时器（在 LVGL 安全上下文中更新）
        update_timer_ = lv_timer_create(RoboEyesTimerCallback, interval_ms, this);
        if (update_timer_ == nullptr) {
            ESP_LOGE(TAG, "创建 LVGL 定时器失败");
            return false;
        }
        g_timer_map[update_timer_] = this;
        if (verbose_logging_)
            ESP_LOGI(TAG, "已启动 LVGL 定时器，间隔 %dms", interval_ms);
        return true;
    }
}

/**
 * @brief 停止定时器
 */
void RoboEyesAdapter::StopTimer() {
    if (update_timer_ != nullptr) {
        lv_timer_del(update_timer_);
        g_timer_map.erase(update_timer_);
        update_timer_ = nullptr;
        ESP_LOGI(TAG, "已停止 LVGL 定时器");
    }
    if (panel_timer_ != nullptr) {
        esp_timer_stop(panel_timer_);
        esp_timer_delete(panel_timer_);
        panel_timer_ = nullptr;
        ESP_LOGI(TAG, "已停止面板 esp_timer");
    }
    if (panel_task_ != nullptr) {
        paused_ = true;
        panel_task_running_ = false;
        // 等任务自己退出（它会清 panel_task_），别按固定时间赌
        for (int i = 0; i < 50 && panel_task_ != nullptr; i++) {
            vTaskDelay(1);
        }
        if (panel_task_ != nullptr) {
            ESP_LOGW(TAG, "面板任务 500ms 未退出（I2C 卡住？）");
            panel_task_ = nullptr;
        }
        ESP_LOGI(TAG, "已停止面板任务");
    }
}

void RoboEyesAdapter::Pause() {
    if (!initialized_ || paused_) return;
    ESP_LOGI(TAG, "暂停眼睛动画（停止定时器）");
    paused_ = true;   // 先挡住下一帧
    if (panel_ != nullptr) {
        // ★ 2026-11-21【真机崩溃根因】必须等"正在写的这一帧"真正结束。
        //   旧代码固定 delay 30ms 就走人，而一帧 = 8 页 × 128 字节 I2C 事务
        //   （400kHz 下 ~25ms，忙的时候更久），于是紧接着调用的
        //   lvgl_port_resume() 会让 LVGL 任务和眼睛任务**同时**往同一个 I2C
        //   面板发事务 → i2c 驱动临界区被打乱 → 真机表现：Interrupt WDT /
        //   TG1WDT / 野指针重启。多次抓日志确认崩溃点全部紧跟
        //   "EyeOnly -> MusicPlayer" 这次切换。
        //   ⚠ 不要删任务：任务留着空转（paused_ 为真时不画），
        //     避免反复 create/delete 出现两个眼睛任务。
        for (int i = 0; i < 200 && drawing_.load(); i++) {
            vTaskDelay(1);
        }
        if (drawing_.load()) {
            // 2 秒都画不完一帧：说明真的卡住了（I2C 事务没完成）。
            // ⚠ 不能 vTaskSuspend（任务可能正持着 I2C 总线，挂起它会让 LVGL 永远拿不到总线）；
            //   也不能假装成功。这里只报错，让调用方继续——比把整机冻死好。
            ESP_LOGE(TAG, "眼睛帧 2s 未结束（I2C 事务未完成？）→ 直接放行 LVGL，风险自负");
            drawing_ = false;
        }
    } else {
        // LVGL 定时器模式下停止定时器
        if (update_timer_ != nullptr) {
            lv_timer_pause(update_timer_);
        }
    }
}

void RoboEyesAdapter::Resume() {
    if (!initialized_ || !paused_) return;
    ESP_LOGI(TAG, "恢复眼睛动画（重启定时器）");
    // ★ 2026-11-14 恢复前重套一次最近表情：初值/异常路径可能只剩库默认眼型
    //   （巨型圆角方块），用户看到的"不是咱们表情里的眼球"就是它。
    if (!last_emotion_.empty()) {
        SetEmotion(last_emotion_.c_str());
    }
    if (panel_ != nullptr) {
        // 面板模式：任务一般是空转着的，只需要放开 paused_；
        // 只有当任务确实已经退出（panel_task_ == nullptr）时才需要重建。
        if (panel_task_ == nullptr) {
            StartTimer(max_fps_);
        }
    } else {
        // LVGL 定时器模式下恢复定时器
        if (update_timer_ != nullptr) {
            lv_timer_resume(update_timer_);
        } else {
            // 定时器已被销毁，重新创建
            int interval_ms = 1000 / (max_fps_ > 0 ? max_fps_ : 15);
            if (interval_ms < 1) interval_ms = 1;
            update_timer_ = lv_timer_create(RoboEyesTimerCallback, interval_ms, this);
            if (update_timer_ != nullptr) {
                g_timer_map[update_timer_] = this;
            }
        }
    }
    paused_ = false;
}

/**
 * @brief 将帧数据直接刷入 LCD 面板
 *
 * 将 bit_buffer_ 中的 1 位数据重新排列为 SSD1306 兼容的页格式，
 * 然后逐页调用 esp_lcd_panel_draw_bitmap 写入面板。
 * 仅在初始化时提供了 panel_handle 时使用。
 */
void RoboEyesAdapter::FlushToPanel() {
    if (!panel_ || !bit_buffer_) return;

    int stride = (width_ + 7) / 8;
    int pages = (height_ + 7) / 8;  // 计算总页数（每页 8 行）
    size_t len = static_cast<size_t>(pages) * static_cast<size_t>(width_);
    std::vector<uint8_t> raw;
    raw.resize(len);

    // 对于每一页（垂直 8 像素带），对每一列将位数据转换为页格式
    //（LSB = 页内最顶行）
    for (int p = 0; p < pages; ++p) {
        for (int x = 0; x < width_; ++x) {
            uint8_t b = 0;
            for (int k = 0; k < 8; ++k) {
                int y = p * 8 + k;
                if (y >= height_) continue;
                int byte_idx = (y * stride) + (x / 8);
                int bit_idx = 7 - (x % 8);  // 与 AdafruitShim 的位顺序一致
                bool on = (bit_buffer_[byte_idx] >> bit_idx) & 0x1;
                if (on) b |= (1 << k);
            }
            raw[p * width_ + x] = b;
        }
    }

    // 逐页写屏，避免一次发送完整帧可能导致驱动/面板问题
    for (int p = 0; p < pages; ++p) {
        const uint8_t* page_ptr = raw.data() + (p * width_);
        int y_start = p * 8;
        int y_end = y_start + 8;
        if (y_end > height_) y_end = height_;
        esp_err_t err = esp_lcd_panel_draw_bitmap(panel_, 0, y_start, width_, y_end, page_ptr);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "FlushToPanel 写入第 %d 页失败: %d", p, err);
        } else {
            ESP_LOGD(TAG, "FlushToPanel 已写入第 %d 页（%d-%d）", p, y_start, y_end - 1);
        }
    }
}