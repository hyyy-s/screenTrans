// ui.hpp
// FlexMeet 客户端 UI 控件层（namespace ui）：
// 浅色（白底 + 蓝色主按钮）主题与通用控件。
// 页面布局由 ClientApp.cpp 组合这些控件实现；界面相关逻辑统一收在这里，方便查看维护。
#pragma once
#include <imgui.h>
#include <imgui_internal.h>
#include <cstdint>
#include <cstdarg>
#include <string>
#include <vector>

namespace ui {

// ---------- 主题 ----------
void applyLightTheme(ImGuiStyle& style);    // 登录/入口/会议统一浅色（白底浅色）

// ---------- 全屏背景窗口 ----------
void beginFullScreenWindow(const char* id, ImU32 bg_color);
void endFullScreenWindow();

// ---------- 卡片（登录/入口页） ----------
void CardBegin(const char* id, const ImVec2& size);
void CardEnd();

// ---------- 基础控件 ----------
bool PrimaryButton(const char* label, const ImVec2& size = ImVec2(0, 0)); // 蓝色实心
bool OutlineButton(const char* label, const ImVec2& size = ImVec2(0, 0)); // 蓝边白底
bool GhostButton  (const char* label, const ImVec2& size = ImVec2(0, 0)); // 透明底（会议内用）
// 两态切换按钮：active 为 true 时显示为蓝色实心，否则为蓝边白底
bool ToggleButton (bool active, const char* label, const ImVec2& size = ImVec2(0, 0));

void Title(const char* text);                          // 卡片大标题
void TextMuted(const char* fmt, ...);                  // 灰色次要文字
void CenteredText(const char* text);                   // 在当前行内居中显示一段文字

bool LabeledInput(const char* label, char* buf, size_t size,
                  ImGuiInputTextFlags flags = 0, bool password = false);

bool LabeledNumInput(const char* label, uint32_t& v, uint32_t empty_value, uint32_t max_value,
                     char* buf, size_t buf_size, bool& editing);

// ---------- 顶部会议工具栏 ----------
struct ToolbarItem {
    const char* label;    // 按钮文字（如 "聊天"）
    bool active = false;  // 高亮为蓝色（表示当前开启）
    bool danger = false;  // 高亮为红色（如退出/结束会议）
};
// 渲染一条贴合窗口顶部的白色工具栏：左侧状态文字，右侧一排按钮。
// 返回被点击按钮的索引（-1 表示没有点击）。
int TopToolbar(const char* status_left, const ToolbarItem* items, int count, float height);

// ---------- 聊天 ----------
struct ChatMessage { std::string sender; std::string text; bool self; };
// 在已打开的窗口内渲染聊天内容（消息列表 + 输入框），返回 true 表示用户点了"发送"（内容已写入 input_buf）
bool ChatContent(const std::vector<ChatMessage>& messages, std::string& input_buf,
                 bool autofocus = false);
// 浮动聊天小窗（内部自动 Begin/End），返回 true 表示用户点了"发送"

// ---------- 会议主界面中央占位 ----------
void WaitingCanvas(const char* hint);   // 深色画布 + 居中灰色提示

// ============================================================
// 会议主界面（RenderMeeting）：ui 只负责"画"，不碰业务状态。
// 通过 MeetingUiData 传进只读快照，通过 MeetingUiResult 把用户动作返回，
// 由 ClientApp 的 Show() 处理动作并更新业务状态。弹窗开关/聊天输入等
// 跨帧 UI 状态放在 MeetingUiState（ClientApp 每次进入会议新建，默认全关）。
// ============================================================
struct MemberEntry {
    uint64_t  id = 0;            // 用户 id（业务类型 user::id_t 转成 uint64 传入）
    std::string name;
    bool is_host       = false;
    bool share_video   = false;
    bool share_audio   = false;
    bool audio_playing = false;
};

struct MeetingUiState {
    bool show_chat     = false;
    bool show_members  = false;
    bool show_settings = true;
    bool show_host     = false;
    std::string chat_input;      // 聊天输入框内容（跨帧保留）
    bool chat_autofocus = false; // 发送后光标回输入框
    char rename[64]{};
    uint32_t new_room_passwd = 0;
    float fps = 0;               // 渲染帧率显示（采样）
    double d_time = 0;           // 帧率采样计时
};

struct MeetingUiData {
    bool is_host         = false;
    bool share_camera    = false;
    bool share_audio     = false;
    bool share_video     = false;
    bool record_video    = false;
    uint32_t room_id     = 0;
    uint64_t my_id       = 0;
    uint64_t chosen_user = 0;
    const char* my_name  = nullptr;
    char status_text[160]{};

    std::vector<MemberEntry> members;
    // 聊天
    bool chat_target_public = true;   // true=发给所有人；false=发给 chat_target_id
    uint64_t chat_target_id  = 0;
    std::vector<ChatMessage> chat_messages;
    // 设置参数（当前值，Slider 变化后通过动作返回新值）
    double real_fps = 0, send_fps = 0;
    double render_fps = 0;
    int enc_fps = 0, bitrate = 0, enc_width = 0, enc_height = 0;
    int sc_width = 0, sc_height = 0;
    // 权限
    uint32_t room_passwd = 0;
    bool mute_all_keep = false;
    // 字幕
    const char* speech_text = nullptr;
};

enum class MeetingUiAction {
    None,
    ToggleChat, ToggleMembers, ToggleSettings, ToggleHost,
    ToggleCamera, ToggleAudio, ToggleScreen,
    Exit,
    SelectUser, KickOff, TransferHost,
    ChatSetPublic, ChatSetUser, ChatSend,
    MuteAllOnce, ToggleMuteAllKeep, SetRoomPasswd,
    Rename, ToggleRecord,
    SetSendFps, SetRenderFps, SetEncFps, SetBitrate, SetWidth, SetHeight,
};

struct MeetingUiResult {
    MeetingUiAction action = MeetingUiAction::None;
    uint64_t id = 0;        // 关联用户/目标 id
    std::string text;       // 聊天文本 / 重命名文本
    uint32_t value = 0;     // 新房间密码
    double dvalue = 0;      // fps（double）
    int ivalue = 0;         // 编码参数（int）
};

// 渲染整个会议界面（工具栏 + 主画面 + 摄像头画中画 + 聊天/成员/设置/权限弹窗）。
// data：只读快照；state：跨帧 UI 状态（可改）；main_tex/cam_tex：共享屏幕/摄像头纹理。
// 返回本帧用户产生的一个动作（None 表示无动作）。
MeetingUiResult RenderMeeting(MeetingUiData& data, MeetingUiState& state,
                              ImTextureID main_tex, const ImVec2& main_tex_size,
                              bool have_main_frame,
                              ImTextureID cam_tex, int cam_w, int cam_h, bool show_cam);

} // namespace ui
