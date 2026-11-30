/*
 * RoboEyesAdapter —— 把 FluxGarage RoboEyes 装进 ESP-IDF / LVGL 的适配层
 *
 * 作者：三金（SJ）
 *       昵称「每逢佳节瘦三斤」  抖音号 373859925
 *       sj 系列小智固件与 OLED 表情编辑器作者
 *
 * 本文件为原创代码（不派生自 RoboEyes 本体），但与 GPL-3.0-or-later 的
 * FluxGarage_RoboEyes.h 同链编译，整体分发时受 GPL 约束。
 * 表情库版权：Copyright (C) 2024-2025 Dennis Hoelscher / FluxGarage
 */

#pragma once

#include <lvgl.h>
#include <atomic>
#include <cstdint>
#include <string>
#include <esp_lcd_panel_ops.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

/**
 * @brief RoboEyes 眼睛动画适配器
 *
 * 本类封装了 FluxGarage_RoboEyes 库，在 LVGL 画布上渲染一对动画眼睛。
 * 支持表情切换（开心、悲伤、愤怒等）、覆盖模式（好奇、独眼、探索）、
 * 以及自动眨眼和空闲游走（idle）功能。所有覆盖模式的状态可以跨表情切换持久保持。
 */
class RoboEyesAdapter {
public:
    RoboEyesAdapter();
    ~RoboEyesAdapter();

    /**
     * @brief 初始化适配器
     * @param parent   LVGL 父对象（用于挂载画布）
     * @param width    画布宽度（像素）
     * @param height   画布高度（像素）
     * @param max_fps  最大帧率（默认 15 fps）
     * @param panel_io LCD 面板 IO 句柄（可选，用于直接写屏）
     * @param panel    LCD 面板句柄（可选，用于直接写屏）
     * @return true 初始化成功，false 失败
     */
    bool Begin(lv_obj_t* parent, int width, int height, int max_fps = 15,
               esp_lcd_panel_io_handle_t panel_io = nullptr, esp_lcd_panel_handle_t panel = nullptr);

    /**
     * @brief 暂停动画（停止定时器，释放绘制资源）
     *
     * 在切换到非眼睛模式（如音乐播放器）时调用，避免眼睛动画与UI争抢显示。
     * 调用 Resume() 可恢复。
     */
    void Pause();

    /**
     * @brief 恢复动画（重新启动定时器）
     *
     * 从非眼睛模式切换回眼睛模式时调用。
     */
    void Resume();

    /** @brief 是否处于暂停状态 */
    bool IsPaused() const { return paused_; }

    /**
     * @brief 设置情绪字符串（例如 "happy", "sad"）
     * @param mood 情绪字符串
     */
    void SetMood(const char* mood);

    /**
     * @brief 更新内部动画状态（必须在 LVGL 安全上下文中调用）
     */
    void Update();

    /** @brief 返回是否已初始化 */
    bool IsInitialized() const { return initialized_; }

    /** @brief 获取 LVGL 画布对象指针 */
    lv_obj_t* GetCanvas() const { return canvas_; }

private:
    /** @brief 绘制一帧（内部调用 RoboEyes 的 update() 并转换到画布） */
    void DrawFrame();

    /** @brief LVGL 定时器回调函数（静态方法，通过 g_timer_map 找到对应实例） */
    static void RoboEyesTimerCallback(lv_timer_t* timer);

    /** @brief 启动定时器驱动帧更新 */
    bool StartTimer(int fps);

    /** @brief 停止定时器 */
    void StopTimer();

    // ---------- 渲染相关成员 ----------

    /** @brief LVGL 画布对象指针 */
    lv_obj_t* canvas_ = nullptr;

    /** @brief LVGL 画布缓冲区（RGB565 格式），用于显示更新 */
    lv_color_t* canvas_buffer_ = nullptr;

    /** @brief 内部 1 位位图缓冲区（压缩位图，每行 stride = (width+7)/8 字节） */
    uint8_t* bit_buffer_ = nullptr;

    /** @brief 可选的 LVGL 索引 1 位缓冲区（调色板 + 位数据），避免 RGB 转换 */
    uint8_t* indexed_buffer_ = nullptr;

    /** @brief 是否使用索引画布（当前关闭，使用 RGB565 画布） */
    bool use_indexed_canvas_ = true;

    /** @brief 画布宽度 */
    int width_ = 0;

    /** @brief 画布高度 */
    int height_ = 0;

    /** @brief 最大帧率 */
    int max_fps_ = 15;

    // ---------- 状态相关成员 ----------

    /** @brief 当前情绪字符串指针 */
    const char* mood_ = "neutral";

    /** @brief 最近一次设置的主要情绪名称（用于覆盖模式恢复时保持基础表情） */
    std::string last_main_mood_ = "default";

    /** @brief 最近一次 SetEmotion 收到的原始表情名（Resume 时重新套一遍，避免露出库默认眼型） */
    std::string last_emotion_ = "neutral";

    /** @brief 是否已完成初始化 */
    bool initialized_ = false;

    /** @brief 是否处于暂停状态（定时器已停止） */
    std::atomic<bool> paused_{false};

    // ---------- 持久化覆盖开关状态（跨表情切换保持） ----------

    /** @brief 好奇模式是否启用（持久化，切换表情时不清除） */
    bool curiosity_on_ = false;

    /** @brief 独眼模式是否启用（持久化，切换表情时不清除） */
    bool cyclops_on_ = false;

    /** @brief 探索模式是否启用（持久化，切换表情时不清除） */
    bool explore_on_ = false;

    /** @brief 汗滴覆盖是否启用（持久化，可叠加在任意表情之上） */
    bool sweat_on_ = false;

    /** @brief 泪滴覆盖是否启用（持久化，可叠加在任意表情之上） */
    bool tear_on_ = false;

    /** @brief 尺寸跳动是否启用（持久化，可叠加在任意表情之上） */
    bool pulse_on_ = false;
    /** @brief 尺寸跳动参数：幅度(% 眼高) / 周期(ms) / 模式(0=宽高 1=只高 2=只宽) */
    uint8_t size_pulse_amp_ = 20;
    int size_pulse_period_ = 1200;
    uint8_t size_pulse_mode_ = 0;

    /** @brief 帧计数器，用于调试和演示动画 */
    uint32_t frame_counter_ = 0;

    /** @brief 不透明的 RoboEyes 实例指针（实际类型为 RoboEyes<AdafruitShim>*） */
    void* eyes_obj_ = nullptr;

    /** @brief 不透明的 AdafruitShim 实例指针（实际类型为 AdafruitShim*） */
    void* shim_obj_ = nullptr;

    // ---------- 定时器相关 ----------

    /** @brief LVGL 定时器，用于周期性触发帧更新 */
    lv_timer_t* update_timer_ = nullptr;

    /** @brief 直接写屏时的 esp_timer 句柄（代替 LVGL 定时器） */
    esp_timer_handle_t panel_timer_ = nullptr;

    /** @brief 专用于面板更新的 FreeRTOS 任务句柄（代替 esp_timer） */
    TaskHandle_t panel_task_ = nullptr;

    /** @brief 面板任务是否正在运行（false = 任务应退出） */
    std::atomic<bool> panel_task_running_{false};

    /** @brief 面板任务是否正在写 I2C（Pause() 必须等它落下来才能放开 LVGL） */
    std::atomic<bool> drawing_{false};

private:
    /** @brief 调试跟踪：当前帧是否绘制了内容 */
    bool drew_this_frame_ = false;

public:
    /** @brief 设置当前帧是否绘制过（由 AdafruitShim 在绘制操作中设置） */
    void SetDrewThisFrame(bool drew) { drew_this_frame_ = drew; }

    /** @brief 绘制测试图案（棋盘格），用于调试显示是否正常工作 */
    void DrawTestPattern();

    /**
     * @brief 直接将帧刷入 LCD 面板（当提供了 panel_handle 时使用）
     * 将 bit_buffer_ 中的 1 位数据重新排列为 SSD1306 兼容的页格式并写入面板
     */
    void FlushToPanel();

    // ---------- 可选的 LCD 面板句柄 ----------

    /** @brief LCD 面板 IO 句柄（可选，用于直接写屏方式） */
    esp_lcd_panel_io_handle_t panel_io_ = nullptr;

    /** @brief LCD 面板句柄（可选，用于直接写屏方式） */
    esp_lcd_panel_handle_t panel_ = nullptr;

    // ---------- 调试日志控制 ----------

    /** @brief 是否启用详细日志输出（默认关闭） */
    bool verbose_logging_ = false;

    /** @brief 设置详细日志模式 */
    void SetVerboseLogging(bool v) { verbose_logging_ = v; }

    /** @brief 获取当前详细日志模式 */
    bool verbose_logging() const { return verbose_logging_; }

    /**
     * @brief 设置动画眼睛的情绪/表情
     * @param emotion 表情名称字符串，支持 emoji 和英文名称，例如 "🙂"、"happy"、"sad"、
     *                "angry"、"loving"、"surprised"、"sleepy"、"evil" 等。
     *                 也支持覆盖控制命令："curious_on"、"curious_off"、
     *                "cyclops_on"、"cyclops_off"、"explore_on"、"explore_off"、
     *                "sweat"、"default"
     */
    void SetEmotion(const char* emotion);

private:
    /**
     * @brief 应用上次保存的主要情绪到眼睛，同时保持覆盖效果
     * @details 这是一个模板函数，在覆盖模式（好奇/独眼/探索）切换后调用，
     *          用于恢复基础表情（开心/悲伤等）而不丢失覆盖状态。
     * @tparam T RoboEyes 的模板类型
     * @param eyes_ptr RoboEyes 实例指针
     */
    template<typename T>
    void ApplyLastMainMood(T* eyes_ptr);
};