#pragma once
#include <string>

#include "fmt/format.h"

#include <ll/api/i18n/I18n.h>

#include "mc/network/packet/ToastRequestPacket.h"
#include <mc/network/packet/SetTitlePacket.h>
#include <mc/network/packet/TextPacket.h>
#include <mc/server/commands/CommandOutput.h>
#include <mc/world/actor/player/Player.h>

// LeviLamina exposes these constructors in headers but does not export their
// definitions on the server target.

namespace land ::feedback_utils {

template <typename... Args>
inline std::string fmt_str(std::string_view fmt, Args&&... args) noexcept {
    try {
        return fmt::vformat(fmt, fmt::make_format_args(args...));
    } catch (...) {
        return fmt.data();
    }
}

// 普通聊天栏消息 (聊天栏)
template <typename... Args>
void sendText(Player& p, std::string_view fmt, Args&&... args) {
    p.sendMessage("§b[PLand] §r" + fmt_str(fmt, std::forward<Args>(args)...));
}
template <typename... Args>
void sendText(CommandOutput& output, std::string_view fmt, Args&&... args) {
    output.success("§b[PLand] §r" + fmt_str(fmt, std::forward<Args>(args)...));
}

// 红色报错消息 (聊天栏)
template <typename... Args>
void sendErrorText(Player& p, std::string_view fmt, Args&&... args) {
    p.sendMessage("§b[PLand] §c" + fmt_str(fmt, std::forward<Args>(args)...));
}
template <typename... Args>
void sendErrorText(CommandOutput& output, std::string_view fmt, Args&&... args) {
    output.error("§b[PLand] §c" + fmt_str(fmt, std::forward<Args>(args)...));
}

inline void sendError(Player& p, ll::Error const& err) { sendErrorText(p, err.message(p.getLocaleCode())); }
inline void sendError(CommandOutput& output, ll::Error const& error, std::string_view locale = {}) {
    sendErrorText(output, error.message(locale));
}


// 文本提示 (物品栏上方)
template <typename... Args>
void sendTextTip(Player& p, std::string_view fmt, Args&&... args) {
    TextPacket pkt{};
    pkt.mBody = TextPacketPayload::MessageOnly{TextPacketType::Tip, fmt_str(fmt, std::forward<Args>(args)...)};
    pkt.sendTo(p);
}

// ActionBar 提示 (物品栏上方)
template <typename... Args>
void sendActionBar(Player& p, std::string_view fmt, Args&&... args) {
    SetTitlePacket pkt{SetTitlePacketPayload{SetTitlePacketPayload::TitleType::Actionbar, "", std::nullopt}};
    pkt.mType      = SetTitlePacket::TitleType::Actionbar;
    pkt.mTitleText = fmt_str(fmt, std::forward<Args>(args)...);
    pkt.sendTo(p);
}

// Toast 弹窗 (成就消息)
template <typename... Args>
inline void sendToast(Player& p, std::string_view fmt, Args&&... args) {
    ToastRequestPacket pkt{ToastRequestPacketPayload{}};
    pkt.mTitle   = "§b[PLand]§r";
    pkt.mContent = fmt_str(fmt, std::forward<Args>(args)...);
    pkt.sendTo(p);
}

// Title 大字 (大标题、小标题)
inline void sendTitle(Player& p, std::string const& mainTitle, std::string const& subTitle = "") {
    SetTitlePacket pkt{SetTitlePacketPayload{SetTitlePacketPayload::TitleType::Title, "", std::nullopt}};
    pkt.mType      = SetTitlePacket::TitleType::Title;
    pkt.mTitleText = mainTitle;
    pkt.sendTo(p);
    if (!subTitle.empty()) {
        pkt.mType      = SetTitlePacket::TitleType::Subtitle;
        pkt.mTitleText = subTitle;
        pkt.sendTo(p);
    }
}

template <typename... Args>
void notifySuccess(Player& p, std::string const& fmt, Args&&... args) {
    std::string content = fmt_str(fmt, std::forward<Args>(args)...);
    sendToast(p, "§a{}§r", content);
    p.sendMessage(fmt_str("§7[PLand] {}", content));
}

} // namespace land::feedback_utils
