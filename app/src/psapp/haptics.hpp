// SPDX-License-Identifier: GPL-3.0-only
// The host's block of the haptic channel (haptic_blocked, issue 91) as the app shows and clears it: HAPTICS on the control
// socket (src/input/haptic_block.hpp). Pure code, tested on the PC (app/tests).
#pragma once

#include <string>

namespace psapp::haptics
{

inline constexpr const char *kQuery = "HAPTICS\n";
inline constexpr const char *kClear = "HAPTICS CLEAR\n";
inline constexpr const char *kClearLabel = "Clear the block and try again";

struct Block
{
    bool known = false;   // the host answered (an older one doesn't)
    bool blocked = false;
    bool restart = false; // only a restart of the host opens the channel again
    std::string reason;   // "stopped", "fault", "unknown", or "-" once the file is gone
    // There is a file to clear; without one only the restart is missing.
    bool clearable() const
    {
        return known && blocked && reason != "-";
    }
};

// "OK blocked=<0|1> reason=<word> restart=<0|1>"; anything else is an older host: known stays false.
inline Block parse(const std::string &line)
{
    Block block;
    if (line.rfind("OK blocked=", 0) != 0)
        return block;
    block.known = true;
    block.blocked = line.compare(11, 1, "1") == 0;
    block.restart = line.find(" restart=1") != std::string::npos;
    const std::size_t at = line.find(" reason=");
    if (at != std::string::npos)
        block.reason = line.substr(at + 8, line.find(' ', at + 8) - (at + 8));
    return block;
}

// The home page's line, while vibration is on and blocked; else empty.
inline std::string notice(const Block &block, bool vibration_on)
{
    if (!block.known || !block.blocked || !vibration_on)
        return {};
    if (!block.clearable())
        return "Vibration comes back when the host restarts.";
    return "Vibration is blocked after a problem with the haptic channel. Clear it under Settings > Vibration.";
}

inline std::string confirm_text(const Block &block)
{
    std::string text = block.reason == "fault"     ? "A call into the console's haptic channel crashed."
                       : block.reason == "stopped" ? "The host stopped just as the console's haptic channel opened."
                                                   : "The host stopped or crashed with the console's haptic channel open.";
    text += " It keeps the channel closed since then, so that this can't end every stream. If it happens again, the running "
            "stream ends and the block comes back.";
    if (block.restart)
        text += " The channel opens again after the host restarts.";
    return text;
}

} // namespace psapp::haptics
