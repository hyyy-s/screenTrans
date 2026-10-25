// ui.cpp
// namespace ui 控件实现：浅色主题、卡片、按钮、工具栏、聊天、等待画布。
#include "../include/ui.hpp"
#include <cstdio>
#include <cstring>
#include <cstdlib>

namespace ui {

static inline ImU32 U32(int r, int g, int b, int a = 255) {
    return IM_COL32(r, g, b, a);
}

// ============================================================
// 主题：白底浅色 + 蓝色主按钮
// ============================================================
void applyLightTheme(ImGuiStyle& style) {
    ImGui::StyleColorsLight(&style);
    ImVec4* c = style.Colors;

    // 主背景：纯白
    c[ImGuiCol_WindowBg]        = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
    c[ImGuiCol_ChildBg]         = ImVec4(0.97f, 0.98f, 0.99f, 1.00f);
    c[ImGuiCol_PopupBg]         = ImVec4(1.00f, 1.00f, 1.00f, 0.98f);
    c[ImGuiCol_Border]          = ImVec4(0.87f, 0.89f, 0.92f, 1.00f);
    c[ImGuiCol_MenuBarBg]       = ImVec4(0.97f, 0.98f, 0.99f, 1.00f);

    // 文字
    c[ImGuiCol_Text]            = ImVec4(0.13f, 0.16f, 0.21f, 1.00f);
    c[ImGuiCol_TextDisabled]    = ImVec4(0.44f, 0.47f, 0.52f, 1.00f);

    // 输入框
    c[ImGuiCol_FrameBg]         = ImVec4(0.97f, 0.98f, 0.99f, 1.00f);
    c[ImGuiCol_FrameBgHovered]  = ImVec4(0.95f, 0.97f, 1.00f, 1.00f);
    c[ImGuiCol_FrameBgActive]   = ImVec4(0.90f, 0.94f, 1.00f, 1.00f);

    // 按钮（默认浅蓝，主按钮由 PrimaryButton 单独覆盖为实心蓝）
    c[ImGuiCol_Button]          = ImVec4(0.94f, 0.96f, 0.99f, 1.00f);
    c[ImGuiCol_ButtonHovered]   = ImVec4(0.86f, 0.91f, 0.98f, 1.00f);
    c[ImGuiCol_ButtonActive]    = ImVec4(0.76f, 0.84f, 0.96f, 1.00f);

    c[ImGuiCol_Header]          = ImVec4(0.91f, 0.94f, 1.00f, 1.00f);
    c[ImGuiCol_HeaderHovered]   = ImVec4(0.86f, 0.91f, 1.00f, 1.00f);
    c[ImGuiCol_HeaderActive]    = ImVec4(0.80f, 0.87f, 1.00f, 1.00f);

    c[ImGuiCol_Separator]       = ImVec4(0.90f, 0.92f, 0.94f, 1.00f);
    c[ImGuiCol_TitleBg]         = ImVec4(0.98f, 0.98f, 0.99f, 1.00f);
    c[ImGuiCol_TitleBgActive]   = ImVec4(0.98f, 0.98f, 0.99f, 1.00f);

    // 选中/表格
    c[ImGuiCol_TableHeaderBg]   = ImVec4(0.95f, 0.96f, 0.98f, 1.00f);
    c[ImGuiCol_TableRowBg]      = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
    c[ImGuiCol_TableRowBgAlt]   = ImVec4(0.98f, 0.98f, 0.99f, 1.00f);

    // 圆角和间距
    style.WindowRounding  = 10.0f;
    style.ChildRounding   = 10.0f;
    style.PopupRounding   = 10.0f;
    style.FrameRounding   = 8.0f;
    style.GrabRounding    = 8.0f;
    style.ScrollbarRounding = 10.0f;

    style.WindowPadding    = ImVec2(18, 16);
    style.FramePadding     = ImVec2(12, 7);
    style.ItemSpacing      = ImVec2(10, 10);
    style.ItemInnerSpacing = ImVec2(8, 6);
    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize  = 0.0f;
    style.ChildBorderSize  = 1.0f;
    style.ScrollbarSize    = 10.0f;
}

// ============================================================
// 全屏背景窗口
// ============================================================
void beginFullScreenWindow(const char* id, ImU32 bg_color) {
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::SetNextWindowViewport(vp->ID);

    const ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoDocking |
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNavFocus |
        ImGuiWindowFlags_NoScrollbar;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, bg_color);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin(id, nullptr, flags);
    ImGui::PopStyleVar(3);
}

void endFullScreenWindow() {
    ImGui::End();
    ImGui::PopStyleColor(); // WindowBg
}

// ============================================================
// 居中卡片
// ============================================================
void CardBegin(const char* id, const ImVec2& size) {
    ImGuiViewport* vp = ImGui::GetMainViewport();
    const ImVec2 center = ImVec2(
        vp->WorkPos.x + vp->WorkSize.x * 0.5f,
        vp->WorkPos.y + vp->WorkSize.y * 0.5f);

    ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (size.x > 0) ImGui::SetNextWindowSize(size, ImGuiCond_Always);

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(1, 1, 1, 1));
    ImGui::PushStyleColor(ImGuiCol_Border,  ImVec4(0.90f, 0.92f, 0.95f, 1));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 16.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,  ImVec2(36, 30));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);

    ImGui::Begin(id, nullptr,
                 ImGuiWindowFlags_NoTitleBar |
                 ImGuiWindowFlags_NoResize |
                 ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoCollapse |
                 ImGuiWindowFlags_AlwaysAutoResize);
}

void CardEnd() {
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}

// ============================================================
// 控件
// ============================================================
bool PrimaryButton(const char* label, const ImVec2& size) {
    ImGui::PushStyleColor(ImGuiCol_Button,        U32(37, 99, 235));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, U32(59, 130, 246));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,  U32(29, 78, 216));
    ImGui::PushStyleColor(ImGuiCol_Text,          U32(255, 255, 255));
    ImGui::PushStyleVar  (ImGuiStyleVar_FrameRounding, 8.0f);
    bool r = ImGui::Button(label, size);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(4);
    return r;
}

bool OutlineButton(const char* label, const ImVec2& size) {
    ImGui::PushStyleColor(ImGuiCol_Button,        U32(255, 255, 255));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, U32(239, 246, 255));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,  U32(219, 234, 254));
    ImGui::PushStyleColor(ImGuiCol_Border,        U32(37, 99, 235));
    ImGui::PushStyleColor(ImGuiCol_Text,          U32(37, 99, 235));
    ImGui::PushStyleVar  (ImGuiStyleVar_FrameRounding, 8.0f);
    ImGui::PushStyleVar  (ImGuiStyleVar_FrameBorderSize, 1.0f);
    bool r = ImGui::Button(label, size);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(5);
    return r;
}

bool GhostButton(const char* label, const ImVec2& size) {
    ImGui::PushStyleColor(ImGuiCol_Button,        U32(255, 255, 255, 0));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, U32(239, 246, 255, 255));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,  U32(219, 234, 254, 255));
    ImGui::PushStyleVar  (ImGuiStyleVar_FrameRounding, 8.0f);
    bool r = ImGui::Button(label, size);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(3);
    return r;
}

bool ToggleButton(bool active, const char* label, const ImVec2& size) {
    return active ? PrimaryButton(label, size) : OutlineButton(label, size);
}

void Title(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, U32(17, 24, 39));
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
}

void TextMuted(const char* fmt, ...) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.44f, 0.47f, 0.52f, 1.0f));
    va_list args; va_start(args, fmt);
    ImGui::TextV(fmt, args);
    va_end(args);
    ImGui::PopStyleColor();
}

void CenteredText(const char* text) {
    ImVec2 sz = ImGui::CalcTextSize(text);
    float avail = ImGui::GetContentRegionAvail().x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (avail - sz.x) * 0.5f);
    ImGui::TextUnformatted(text);
}

bool LabeledInput(const char* label, char* buf, size_t size,
                  ImGuiInputTextFlags flags, bool password) {
    ui::TextMuted("%s", label);
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::PushID(label);
    bool r = ImGui::InputText(password ? "##pw" : "##v", buf, size,
                              flags | (password ? ImGuiInputTextFlags_Password : 0));
    ImGui::PopID();
    return r;
}

bool LabeledNumInput(const char* label, uint32_t& v, uint32_t empty_value, uint32_t max_value,
                     char* buf, size_t buf_size, bool& editing) {
    // 不在编辑中时，把当前值同步进显示缓冲：无效值显示空白，有效值显示数字。
    if (!editing) {
        if (v == empty_value) buf[0] = '\0';
        else std::snprintf(buf, buf_size, "%u", v);
    }
    ui::TextMuted("%s", label);
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::PushID(label);
    bool r = false;
    if (ImGui::InputText("##v", buf, buf_size, ImGuiInputTextFlags_CharsDecimal)) {
        char* end = nullptr;
        const unsigned long parsed = std::strtoul(buf, &end, 10);
        if (end != buf && *end == '\0' && parsed <= max_value) {
            v = static_cast<uint32_t>(parsed);
            r = true;
        } else {
            v = empty_value;   // 清空/非法输入 → 回到"空白"状态
        }
    }
    // 跨帧编辑状态：激活期间不刷新 buf，失焦后再同步
    if (ImGui::IsItemDeactivated()) editing = false;
    else if (ImGui::IsItemActive()) editing = true;
    ImGui::PopID();
    return r;
}

// ============================================================
// 顶部会议工具栏
// ============================================================
int TopToolbar(const char* status_left, const ToolbarItem* items, int count, float height) {
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, height));
    ImGui::SetNextWindowViewport(vp->ID);

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(1, 1, 1, 1));
    ImGui::PushStyleColor(ImGuiCol_Border,   ImVec4(0.90f, 0.92f, 0.95f, 1));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,  ImVec2(18, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);

    bool open = true;
    ImGui::Begin("##TopToolbar", &open,
                 ImGuiWindowFlags_NoDocking |
                 ImGuiWindowFlags_NoTitleBar |
                 ImGuiWindowFlags_NoCollapse |
                 ImGuiWindowFlags_NoResize |
                 ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoScrollbar |
                 ImGuiWindowFlags_NoScrollWithMouse |
                 ImGuiWindowFlags_NoBringToFrontOnFocus);

    int clicked = -1;
    const float win_h = ImGui::GetWindowHeight();

    // 左侧状态（可选中复制：房间号/姓名，用只读输入框实现文本选中）
    if (status_left && status_left[0]) {
        const float fh = ImGui::GetFrameHeight();
        ImGui::SetCursorPos(ImVec2(18, (win_h - fh) * 0.5f));
        char sbuf[256];
        std::snprintf(sbuf, sizeof(sbuf), "%s", status_left);
        ImGui::PushStyleColor(ImGuiCol_FrameBg,          ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered,   ImVec4(0.90f, 0.93f, 1.0f, 0.5f));
        ImGui::PushStyleColor(ImGuiCol_Text,             U32(60, 66, 82));
        ImGui::PushStyleVar  (ImGuiStyleVar_FrameRounding, 6.0f);
        ImGui::SetNextItemWidth(ImGui::CalcTextSize(status_left).x + 18);
        // AutoSelectAll：点一下即全选，直接 Ctrl+C 复制
        ImGui::InputText("##toolbar_status", sbuf, sizeof(sbuf),
                         ImGuiInputTextFlags_ReadOnly | ImGuiInputTextFlags_AutoSelectAll);
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(3);
    }

    // 右侧按钮（右对齐）
    const float btn_w = 92.0f;
    const float btn_h = win_h - 16.0f;
    const float total_w = btn_w * count + 10.0f * (count - 1);
    const float x0 = ImGui::GetWindowWidth() - total_w - 18.0f;
    const float y0 = (win_h - btn_h) * 0.5f;

    for (int i = 0; i < count; ++i) {
        ImGui::SetCursorPos(ImVec2(x0 + i * (btn_w + 10.0f), y0));
        ImGui::PushID(i);

        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("##tb", ImVec2(btn_w, btn_h));
        const bool hovered = ImGui::IsItemHovered();
        const bool pressed = ImGui::IsItemClicked();

        ImDrawList* dl = ImGui::GetWindowDrawList();
        // 背景
        if (items[i].danger) {
            dl->AddRectFilled(p, ImVec2(p.x + btn_w, p.y + btn_h),
                              hovered ? U32(255, 138, 138) : U32(239, 68, 68), 8.0f);
        } else if (items[i].active) {
            dl->AddRectFilled(p, ImVec2(p.x + btn_w, p.y + btn_h),
                              hovered ? U32(59, 130, 246) : U32(37, 99, 235), 8.0f);
        } else if (hovered) {
            dl->AddRectFilled(p, ImVec2(p.x + btn_w, p.y + btn_h), U32(239, 246, 255), 8.0f);
        }

        // 文字（居中对齐）
        const ImVec2 tsz = ImGui::CalcTextSize(items[i].label);
        const ImU32 col = items[i].danger
                            ? U32(255, 255, 255)
                            : (items[i].active ? U32(255, 255, 255) : U32(60, 66, 82));
        dl->AddText(ImVec2(p.x + (btn_w - tsz.x) * 0.5f, p.y + (btn_h - tsz.y) * 0.5f),
                    col, items[i].label);

        if (pressed) clicked = i;
        ImGui::PopID();
    }

    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
    return clicked;
}

// ============================================================
// 聊天
// ============================================================
bool ChatContent(const std::vector<ChatMessage>& messages, std::string& input_buf,
                 bool autofocus) {
    bool sent = false;
    // 消息区
    const float input_h = 58.0f;
    ImGui::BeginChild("##chat_msgs", ImVec2(0, -input_h), false);
    for (const auto& m : messages) {
        ImGui::PushStyleColor(ImGuiCol_Text, m.self ? U32(37, 99, 235) : U32(31, 41, 55));
        ImGui::TextUnformatted(m.sender.c_str());
        ImGui::PopStyleColor();
        ImGui::SameLine();
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextWrapped("%s", m.text.c_str());
        ImGui::PopTextWrapPos();
    }
    // 有新增消息时自动滚到底部
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 4.0f || messages.empty()) {
        ImGui::SetScrollHereY(1.0f);
    }
    ImGui::EndChild();

    // 输入区（加清晰边框，避免与白底融为一体看不清）
    ImGui::Separator();
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_Border,   U32(148, 163, 184));
    ImGui::PushStyleColor(ImGuiCol_FrameBg,  U32(250, 251, 253));
    char buf[512];
    std::snprintf(buf, sizeof(buf), "%s", input_buf.c_str());
    ImGui::SetNextItemWidth(-84);
    if (autofocus) ImGui::SetKeyboardFocusHere();   // 发送后自动把光标放回输入框
    if (ImGui::InputText("##chat_input", buf, sizeof(buf),
                         ImGuiInputTextFlags_EnterReturnsTrue)) {
        input_buf = buf;
        sent = true;
    } else {
        input_buf = buf;
    }
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar();
    ImGui::SameLine();
    if (PrimaryButton("发送", ImVec2(72, 0))) {
        sent = true;
    }
    return sent;
}

// ============================================================
// 会议主界面中央占位
// ============================================================
void WaitingCanvas(const char* hint) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.10f, 0.10f, 0.12f, 1.0f));
    ImGui::PushStyleVar  (ImGuiStyleVar_ChildRounding, 0.0f);
    ImGui::BeginChild("##canvas", ImVec2(0, 0), true);

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const ImVec2 tsz = ImGui::CalcTextSize(hint);
    ImGui::SetCursorPos(ImVec2((avail.x - tsz.x) * 0.5f, (avail.y - tsz.y) * 0.5f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.58f, 0.62f, 1.0f));
    ImGui::TextUnformatted(hint);
    ImGui::PopStyleColor();

    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

// ============================================================
// 会议主界面（整帧界面渲染，返回一个用户动作，由 Show() 处理业务）
// ============================================================
namespace {
    constexpr double kFpsMin = 5.0,  kFpsMax = 150.0;
    constexpr int    kBitMin = 2'000'000, kBitMax = 20'000'000;
}

MeetingUiResult RenderMeeting(MeetingUiData& data, MeetingUiState& state,
                              ImTextureID main_tex, const ImVec2& main_tex_size,
                              bool have_main_frame,
                              ImTextureID cam_tex, int cam_w, int cam_h, bool show_cam) {
    MeetingUiResult r;
    ImGuiViewport* vp = ImGui::GetMainViewport();
    const float toolbar_h = 64.0f;

    // ============ 顶部工具栏 ============
    ToolbarItem items[9];
    int n = 0;
    items[n++] = { "聊天", state.show_chat };
    items[n++] = { "成员", state.show_members };
    items[n++] = { "摄像头", data.share_camera };
    items[n++] = { "音频", data.share_audio };
    items[n++] = { "共享屏幕", data.share_video };
    items[n++] = { "设置", state.show_settings };
    if (data.is_host) items[n++] = { "权限", state.show_host };
    items[n++] = { data.is_host ? "结束会议" : "退出会议", false, true };

    const int clicked = TopToolbar(data.status_text, items, n, toolbar_h);
    // 注意：工具栏点击只记动作、不提前 return。
    // 若在窗口 Begin 之前 return，本帧主画面等窗口不绘制，会露出清屏白底导致闪白/变黑。
    if (clicked == 0) r.action = MeetingUiAction::ToggleChat;
    else if (clicked == 1) r.action = MeetingUiAction::ToggleMembers;
    else if (clicked == 2) r.action = MeetingUiAction::ToggleCamera;
    else if (clicked == 3) r.action = MeetingUiAction::ToggleAudio;
    else if (clicked == 4) r.action = MeetingUiAction::ToggleScreen;
    else if (clicked == 5) r.action = MeetingUiAction::ToggleSettings;
    else if (data.is_host && clicked == 6) r.action = MeetingUiAction::ToggleHost;
    else if (clicked == n - 1) r.action = MeetingUiAction::Exit;

    // Esc 切换设置面板（原逻辑保留）
    if (ImGui::IsKeyPressed(ImGuiKey_Escape) && r.action == MeetingUiAction::None)
        r.action = MeetingUiAction::ToggleSettings;

    // ============ 主画面（共享屏幕，深色全屏） ============
    {
        ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x, vp->WorkPos.y + toolbar_h));
        ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, vp->WorkSize.y - toolbar_h));
        ImGui::SetNextWindowViewport(vp->ID);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.08f, 0.08f, 0.10f, 1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::Begin("##main_screen", nullptr,
                     ImGuiWindowFlags_NoDocking |
                     ImGuiWindowFlags_NoTitleBar |
                     ImGuiWindowFlags_NoCollapse |
                     ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoBringToFrontOnFocus |
                     ImGuiWindowFlags_NoNavFocus);
        {
            const ImVec2 winSize = ImGui::GetContentRegionAvail();
            if (!have_main_frame || !(main_tex_size.x > 1 && main_tex_size.y > 1)) {
                WaitingCanvas("等待共享屏幕…");
            }
            else {
                // contain 适配（原逻辑保留）
                const float img_w_y = main_tex_size.x / main_tex_size.y;
                const float win_w_y = winSize.x / winSize.y;
                ImVec2 show_img_size;
                float offsetX{}, offsetY{};
                if (img_w_y > win_w_y) {
                    offsetX = 0.0f;
                    show_img_size.x = winSize.x;
                    show_img_size.y = show_img_size.x / img_w_y;
                    offsetY = (winSize.y - show_img_size.y) / 2;
                }
                else {
                    offsetY = 0.0f;
                    show_img_size.y = winSize.y;
                    show_img_size.x = show_img_size.y * img_w_y;
                    offsetX = (winSize.x - show_img_size.x) / 2;
                }
                ImGui::SetCursorPos(ImVec2(offsetX, offsetY));
                ImGui::Image(main_tex, show_img_size);
            }
        }
        ImGui::End();
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor();
    }

    // ============ 摄像头画中画（目标开着摄像头才显示；可拖动、等比缩放） ============
    if (show_cam) {
        ImGui::SetNextWindowSize(ImVec2(320.0f, 240.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - 360, vp->WorkPos.y + toolbar_h + 16.0f), ImGuiCond_FirstUseEver);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.10f, 0.10f, 0.12f, 0.95f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::Begin("摄像头", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar);
        {
            const float titleBarH = ImGui::GetCurrentWindow()->Flags & ImGuiWindowFlags_NoTitleBar ? 0.0f : ImGui::GetFrameHeight();
            ImVec2 winSize = ImGui::GetWindowSize();
            winSize.y -= titleBarH;
            const float img_w_y = cam_h > 0 ? static_cast<float>(cam_w) / cam_h : 16.0f / 9.0f;
            const float win_w_y = winSize.x / (winSize.y > 1.0f ? winSize.y : 1.0f);
            ImVec2 show_img_size;
            float offsetX{}, offsetY{};
            if (img_w_y > win_w_y) {
                offsetX = 0.0f;
                show_img_size.x = winSize.x;
                show_img_size.y = show_img_size.x / img_w_y;
                offsetY = (winSize.y - show_img_size.y) / 2;
            }
            else {
                offsetY = 0.0f;
                show_img_size.y = winSize.y;
                show_img_size.x = show_img_size.y * img_w_y;
                offsetX = (winSize.x - show_img_size.x) / 2;
            }
            offsetY += titleBarH;
            ImGui::SetCursorPos(ImVec2{ offsetX, offsetY });
            ImGui::Image(cam_tex, show_img_size, ImVec2(0, 1), ImVec2(1, 0));
        }
        ImGui::End();
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor();
    }

    // ============ 聊天弹窗（单窗口：目标选择 + 消息 + 输入） ============
    if (state.show_chat) {
        char target_name[64];
        if (data.chat_target_public) {
            std::snprintf(target_name, sizeof(target_name), "所有人");
        }
        else {
            std::snprintf(target_name, sizeof(target_name), "");
            for (const auto& m : data.members) {
                if (m.id == data.chat_target_id) { std::snprintf(target_name, sizeof(target_name), "%s", m.name.c_str()); break; }
            }
        }
        ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - 380, vp->WorkPos.y + toolbar_h + 30), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(360, 500), ImGuiCond_FirstUseEver);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(1, 1, 1, 0.96f));
        ImGui::PushStyleColor(ImGuiCol_Border,   ImVec4(0.88f, 0.90f, 0.93f, 1));
        ImGui::PushStyleVar  (ImGuiStyleVar_WindowRounding, 12.0f);
        ImGui::PushStyleVar  (ImGuiStyleVar_WindowPadding,  ImVec2(14, 12));
        bool chat_open = true;
        ImGui::Begin("聊天", &chat_open, ImGuiWindowFlags_NoCollapse);
        {
            // 顶部：发送给谁（合并进同一窗口）
            TextMuted("发送给:");
            ImGui::SameLine();
            if (ImGui::BeginCombo("##chat_target", target_name)) {
                if (ImGui::Selectable("所有人")) { r.action = MeetingUiAction::ChatSetPublic; }
                for (const auto& m : data.members) {
                    if (m.id == data.my_id) continue;
                    ImGui::PushID((int)(m.id & 0xFFFFFFFFu));
                    if (ImGui::Selectable(m.name.c_str())) { r.action = MeetingUiAction::ChatSetUser; r.id = m.id; }
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            if (r.action != MeetingUiAction::None) { ImGui::End(); ImGui::PopStyleVar(2); ImGui::PopStyleColor(2); return r; }
            ImGui::Separator();
            // 消息 + 输入
            bool sent = ChatContent(data.chat_messages, state.chat_input, state.chat_autofocus);
            if (sent && !state.chat_input.empty()) {
                r.action = MeetingUiAction::ChatSend;
                r.text = state.chat_input;
                state.chat_autofocus = true;
            }
            else {
                state.chat_autofocus = false;
            }
        }
        ImGui::End();
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
        if (!chat_open) return { MeetingUiAction::ToggleChat };   // 点标题栏 X 关闭聊天
        if (r.action != MeetingUiAction::None) return r;
    }

    // ============ 成员弹窗 ============
    if (state.show_members) {
        ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + 16, vp->WorkPos.y + toolbar_h + 16), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(430, 420), ImGuiCond_FirstUseEver);
        ImGui::Begin("成员", &state.show_members, ImGuiWindowFlags_NoCollapse);
        {
            TextMuted("点击成员可切换查看其共享画面 / 摄像头");
            ImGui::Spacing();
            if (ImGui::BeginTable("##members", data.is_host ? 5 : 4, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg)) {
                ImGui::TableSetupColumn("成员", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("视频", ImGuiTableColumnFlags_WidthFixed);
                ImGui::TableSetupColumn("音频", ImGuiTableColumnFlags_WidthFixed);
                ImGui::TableSetupColumn("声音", ImGuiTableColumnFlags_WidthFixed);
                if (data.is_host) ImGui::TableSetupColumn("操作", ImGuiTableColumnFlags_WidthFixed);
                ImGui::TableHeadersRow();
                for (auto& m : data.members) {
                    ImGui::PushID((int)(m.id & 0xFFFFFFFFu));
                    char nm[64];
                    std::snprintf(nm, sizeof(nm), "%s%s", m.name.c_str(), m.is_host ? " (主持人)" : "");
                    ImGui::TableNextColumn();
                    if (ImGui::Selectable(nm, data.chosen_user == m.id)) { r.action = MeetingUiAction::SelectUser; r.id = m.id; }
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(m.share_video ? "●" : "－");
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(m.share_audio ? "●" : "－");
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(m.audio_playing ? ">))" : "___");
                    if (data.is_host) {
                        ImGui::TableNextColumn();
                        if (!m.is_host) {
                            if (GhostButton("踢出", ImVec2(52, 0))) { r.action = MeetingUiAction::KickOff; r.id = m.id; }
                            ImGui::SameLine();
                            if (GhostButton("移交", ImVec2(52, 0))) { r.action = MeetingUiAction::TransferHost; r.id = m.id; }
                        }
                        else {
                            TextMuted("(主持人)");
                        }
                    }
                    ImGui::PopID();
                    if (r.action != MeetingUiAction::None) { ImGui::EndTable(); ImGui::End(); return r; }
                }
                ImGui::EndTable();
            }
        }
        ImGui::End();
    }

    // ============ 设置弹窗 ============
    if (state.show_settings) {
        // 渲染帧率采样（原逻辑）
        if (state.d_time > 0.4) { state.fps = ImGui::GetIO().Framerate; state.d_time = 0; }
        ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - 720, vp->WorkPos.y + toolbar_h + 16), ImGuiCond_Appearing);
        ImGui::SetNextWindowSize(ImVec2(720, 500), ImGuiCond_Appearing);
        ImGui::Begin("设置", &state.show_settings, ImGuiWindowFlags_NoCollapse);
        {
            if (ImGui::BeginTabBar("##settings_tab")) {
                // —— 屏幕参数（原"消息"，去掉共享开关——工具栏已有）——
                if (ImGui::BeginTabItem("屏幕参数")) {
                    ImGui::PushID(__LINE__);
                    TextMuted("实时帧率: %.3f", data.real_fps);
                    double fps_min = kFpsMin, fps_max = kFpsMax;
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    if (ImGui::SliderScalar("##send_fps", ImGuiDataType_Double, &data.send_fps, &fps_min, &fps_max)) {
                        if (r.action == MeetingUiAction::None) { r.action = MeetingUiAction::SetSendFps; r.dvalue = data.send_fps; }
                    }
                    ImGui::PopID();
                    ImGui::EndTabItem();
                }
                // —— 视频参数 ——
                if (ImGui::BeginTabItem("视频参数")) {
                    ImGui::PushID(__LINE__);
                    TextMuted("渲染帧率: %.3f", state.fps);
                    double fps_min = kFpsMin, fps_max = kFpsMax;
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    if (ImGui::SliderScalar("##render_fps", ImGuiDataType_Double, &data.render_fps, &fps_min, &fps_max)) {
                        if (r.action == MeetingUiAction::None) { r.action = MeetingUiAction::SetRenderFps; r.dvalue = data.render_fps; }
                    }
                    if (ImGui::TreeNode("编码参数")) {
                        if (ImGui::SliderInt("编码帧率", &data.enc_fps, (int)kFpsMin, (int)kFpsMax)) {
                            if (r.action == MeetingUiAction::None) { r.action = MeetingUiAction::SetEncFps; r.ivalue = data.enc_fps; }
                        }
                        if (ImGui::SliderInt("码率", &data.bitrate, kBitMin, kBitMax)) {
                            if (r.action == MeetingUiAction::None) { r.action = MeetingUiAction::SetBitrate; r.ivalue = data.bitrate; }
                        }
                        int wmin = (int)(data.sc_width * 0.1);
                        if (ImGui::SliderInt("宽", &data.enc_width, wmin, data.sc_width, "%d", ImGuiSliderFlags_NoInput)) {
                            data.enc_width &= ~1;
                            if (r.action == MeetingUiAction::None) { r.action = MeetingUiAction::SetWidth; r.ivalue = data.enc_width; }
                        }
                        int hmin = (int)(data.sc_height * 0.1);
                        if (ImGui::SliderInt("高", &data.enc_height, hmin, data.sc_height, "%d", ImGuiSliderFlags_NoInput)) {
                            data.enc_height &= ~1;
                            if (r.action == MeetingUiAction::None) { r.action = MeetingUiAction::SetHeight; r.ivalue = data.enc_height; }
                        }
                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                    ImGui::EndTabItem();
                }
                // —— 改名（原"我的"，去掉所有开关）——
                if (ImGui::BeginTabItem("改名")) {
                    ImGui::PushID(__LINE__);
                    TextMuted("姓名: %s", data.my_name ? data.my_name : "");
                    TextMuted("房间号: %u", data.room_id);
                    TextMuted("新昵称:");
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    ImGui::InputText("##rename", state.rename, sizeof(state.rename), ImGuiInputTextFlags_CharsNoBlank);
                    if (PrimaryButton("重命名", ImVec2(-FLT_MIN, 0))) {
                        if (r.action == MeetingUiAction::None) { r.action = MeetingUiAction::Rename; r.text = state.rename; }
                    }
                    ImGui::PopID();
                    ImGui::EndTabItem();
                }
                // —— 字幕 ——
                if (ImGui::BeginTabItem("字幕")) {
                    ImGui::PushID(__LINE__);
                    ImGui::BeginChild("##speech", ImVec2(-FLT_MIN, 150), true, ImGuiWindowFlags_HorizontalScrollbar);
                    ImGui::PushTextWrapPos(0.0f);
                    if (data.speech_text) ImGui::TextUnformatted(data.speech_text);
                    ImGui::PopTextWrapPos();
                    ImGui::EndChild();
                    ImGui::PopID();
                    ImGui::EndTabItem();
                }
                // —— 录屏（原在"改名"Tab，移到独立 Tab）——
                if (ImGui::BeginTabItem("录屏")) {
                    ImGui::PushID(__LINE__);
                    bool v = data.record_video;
                    if (ImGui::Checkbox("录制视频（保存到本地）", &v)) {
                        if (r.action == MeetingUiAction::None) r.action = MeetingUiAction::ToggleRecord;
                    }
                    ImGui::PopID();
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
        }
        ImGui::End();
        if (!state.show_settings) return r;   // X 已把 show_settings 置 false，直接关，不返回 Toggle（避免 Show() 取反又打开）
        if (r.action != MeetingUiAction::None) return r;
    }

    // ============ 权限弹窗（主持人） ============
    if (data.is_host && state.show_host) {
        ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + 16, vp->WorkPos.y + toolbar_h + 16), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(380, 420), ImGuiCond_FirstUseEver);
        ImGui::Begin("权限管理", &state.show_host, ImGuiWindowFlags_NoCollapse);
        {
            if (PrimaryButton("全员静音（一次）", ImVec2(-FLT_MIN, 0))) {
                if (r.action == MeetingUiAction::None) r.action = MeetingUiAction::MuteAllOnce;
            }
            bool mk = data.mute_all_keep;
            if (ImGui::Checkbox("全员静音（保持）", &mk)) {
                if (r.action == MeetingUiAction::None) r.action = MeetingUiAction::ToggleMuteAllKeep;
            }
            ImGui::Separator();
            TextMuted("房间号: %u", data.room_id);
            TextMuted("当前会议密码:");
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::InputScalar("##room_passwd", ImGuiDataType_U32, &data.room_passwd);   // 只读展示当前密码
            TextMuted("重置为:");
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::InputScalar("##set_room_passwd", ImGuiDataType_U32, &state.new_room_passwd);
            if (PrimaryButton("重置会议密码", ImVec2(-FLT_MIN, 0))) {
                if (r.action == MeetingUiAction::None) { r.action = MeetingUiAction::SetRoomPasswd; r.value = state.new_room_passwd; }
            }
            ImGui::Separator();
            TextMuted("踢出成员:");
            for (auto& m : data.members) {
                if (m.is_host) continue;
                ImGui::PushID((int)(m.id & 0xFFFFFFFFu));
                if (GhostButton(m.name.c_str(), ImVec2(-FLT_MIN, 0))) {
                    if (r.action == MeetingUiAction::None) { r.action = MeetingUiAction::KickOff; r.id = m.id; }
                }
                ImGui::PopID();
            }
        }
        ImGui::End();
        if (!state.show_host) return r;   // X 已把 show_host 置 false，直接关，不返回 Toggle（避免 Show() 取反又打开）
        if (r.action != MeetingUiAction::None) return r;
    }

    return r;   // None
}

}
