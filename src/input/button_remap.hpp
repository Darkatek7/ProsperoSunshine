// SPDX-License-Identifier: GPL-3.0-only
// Per-title button swaps for the controllers (GitHub issue 74): button_remap.txt in the host's folder names a title and
// the buttons that trade places while it has the screen, e.g. "PPSA01234 cross=circle l1=r1". The host applies them to
// the final DualSense state right before it goes to the console, so the host's own chords (switching profile, taking
// over, the touchpad combination) still see the client's buttons. Only gameplay buttons swap, and only in pairs, so no
// button is lost or doubled: PS, Create, Options and the touchpad are never touched and can't be produced. L2 and R2
// swap only with each other, analog value included. Format and rules: docs/controller-remap.md.
// Portable, tested in tests/button_remap_test.cpp.
#pragma once
#include "input/gamepad_map.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prospero {

// The buttons that may swap, by their name in the file.
struct RemapButton {
    std::string_view name;
    uint32_t bit;
};
inline constexpr std::array<RemapButton, 14> remap_buttons{{
    {"cross", dualsense::cross},
    {"circle", dualsense::circle},
    {"square", dualsense::square},
    {"triangle", dualsense::triangle},
    {"l1", dualsense::l1},
    {"r1", dualsense::r1},
    {"l2", dualsense::l2},
    {"r2", dualsense::r2},
    {"l3", dualsense::l3},
    {"r3", dualsense::r3},
    {"up", dualsense::up},
    {"down", dualsense::down},
    {"left", dualsense::left},
    {"right", dualsense::right},
}};
// Never swapped: the console's menus and the game's pause (control/menu_access.hpp gates PS and Create per player).
inline constexpr uint32_t remap_never = dualsense::ps | dualsense::create | dualsense::options | dualsense::touchpad;
inline constexpr uint32_t remap_triggers = dualsense::l2 | dualsense::r2;
static_assert(!(remap_never & (dualsense::cross | dualsense::circle | dualsense::square | dualsense::triangle | dualsense::l1 |
                               dualsense::r1 | remap_triggers | dualsense::l3 | dualsense::r3 | dualsense::up | dualsense::down |
                               dualsense::left | dualsense::right)));

constexpr std::optional<uint32_t> remap_button(std::string_view name) {
    for (const auto &button : remap_buttons)
        if (button.name == name) return button.bit;
    return std::nullopt;
}
constexpr std::string_view remap_button_name(uint32_t bit) {
    for (const auto &button : remap_buttons)
        if (button.bit == bit) return button.name;
    return "?";
}

// One title's swaps: at most one per button, so at most seven.
class ButtonSwaps {
public:
    static constexpr std::size_t max = remap_buttons.size() / 2;

    constexpr bool empty() const { return count_ == 0 && !left_max && !right_max && !effects_off; }
    // Physical input travel, before swapping. Zero means no calibration.
    uint8_t left_max = 0, right_max = 0;
    bool effects_off = false;
    constexpr std::size_t size() const { return count_; }
    constexpr std::pair<uint32_t, uint32_t> operator[](std::size_t i) const { return pairs_[i]; }
    // The buttons the swaps move.
    constexpr uint32_t mask() const { return mask_; }
    // False (and nothing added) if a or b isn't a swappable button, they're the same, either already swaps, or one of
    // them is a trigger and the other isn't.
    constexpr bool add(uint32_t a, uint32_t b) {
        if (remap_button_name(a) == "?" || remap_button_name(b) == "?" || a == b) return false;
        if ((mask_ & a) || (mask_ & b) || count_ >= max) return false;
        if (((a & remap_triggers) != 0) != ((b & remap_triggers) != 0)) return false;
        pairs_[count_++] = {a, b};
        mask_ |= a | b;
        return true;
    }
    constexpr bool operator==(const ButtonSwaps &other) const {
        if (count_ != other.count_ || left_max != other.left_max || right_max != other.right_max ||
            effects_off != other.effects_off) return false;
        for (std::size_t i = 0; i < count_; ++i)
            if (pairs_[i] != other.pairs_[i]) return false;
        return true;
    }
    // For the log: "cross=circle l1=r1", or "none".
    std::string describe() const {
        if (empty()) return "none";
        std::string text;
        for (std::size_t i = 0; i < count_; ++i) {
            if (i) text += ' ';
            text += remap_button_name(pairs_[i].first);
            text += '=';
            text += remap_button_name(pairs_[i].second);
        }
        if (left_max) text += " l2_max=" + std::to_string(left_max);
        if (right_max) text += " r2_max=" + std::to_string(right_max);
        if (effects_off) text += " effects=off";
        return text.substr(text.front() == ' ' ? 1 : 0);
    }

private:
    std::array<std::pair<uint32_t, uint32_t>, max> pairs_{};
    std::size_t count_ = 0;
    uint32_t mask_ = 0;
};

// Preserve the digital threshold, even for an idle trigger with a little noise.
constexpr uint8_t calibrated_pull(uint8_t pull, uint8_t limit) {
    if (!limit || pull <= trigger_threshold) return pull;
    if (pull >= limit) return 255;
    const int range = limit - trigger_threshold;
    return trigger_threshold + ((pull - trigger_threshold) * (255 - trigger_threshold) + range / 2) / range;
}

// Return resistance to the finger that made the pull. Compare the transformed block with the last one
// sent, so a change of layout also moves an effect the game left running.
constexpr TriggerBlock physical_effects(const ButtonSwaps &swaps, TriggerBlock block) {
    if (swaps.effects_off) return triggers_off;
    if (swaps.mask() & remap_triggers) {
        for (int i = 1; i <= 11; ++i) std::swap(block[i], block[i + 11]);
        block[0] = (block[0] & ~3) | ((block[0] & 1) << 1) | ((block[0] & 2) >> 1);
    }
    return block;
}

// Swaps the buttons of a state with buttons, l2 and r2 (ps_pad_state, PadState) in place. Every bit outside the swaps
// passes as it is; a trigger swap moves the analog value with the bit.
template <class State> constexpr void apply_swaps(const ButtonSwaps &swaps, State &state) {
    if (swaps.empty()) return;
    state.l2 = calibrated_pull(state.l2, swaps.left_max);
    state.r2 = calibrated_pull(state.r2, swaps.right_max);
    const uint32_t in = state.buttons;
    uint32_t out = in & ~swaps.mask();
    for (std::size_t i = 0; i < swaps.size(); ++i) {
        const auto [a, b] = swaps[i];
        if (in & a) out |= b;
        if (in & b) out |= a;
        if ((a | b) == remap_triggers) std::swap(state.l2, state.r2);
    }
    state.buttons = out;
}

// A title ID as the console shows it: four letters and five digits (PPSA01234, CUSA12345), upper case.
inline std::optional<std::string> remap_title(std::string_view text) {
    if (text.size() != 9) return std::nullopt;
    std::string id(text);
    for (std::size_t i = 0; i < id.size(); ++i) {
        char &c = id[i];
        if (i < 4) {
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
            if (c < 'A' || c > 'Z') return std::nullopt;
        } else if (c < '0' || c > '9') {
            return std::nullopt;
        }
    }
    return id;
}

struct RemapTable {
    std::map<std::string, ButtonSwaps> titles;
    std::vector<std::string> notes;  // lines left out and why, for the log

    // The swaps for a title ID, none for one the file doesn't name.
    ButtonSwaps of(std::string_view title) const {
        const auto found = titles.find(std::string(title));
        return found == titles.end() ? ButtonSwaps{} : found->second;
    }
};

// The file is read whole by the host only when it changed; larger files are rejected.
inline constexpr std::size_t remap_file_max = 64 * 1024;

// button_remap.txt: one line per title, "<title id> <a>=<b> ...", blank lines and # comments ignored, names in any case.
// A line with anything wrong is left out whole, with a note, so a typo never swaps half of what was meant; a title named
// again replaces the line before (also with a note).
inline RemapTable parse_remap(std::string_view text) {
    RemapTable table;
    const auto space = [](char c) { return c == ' ' || c == '\t' || c == '\r'; };
    const auto lower = [](std::string_view word) {
        std::string out(word);
        for (char &c : out)
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        return out;
    };
    int number = 0;
    while (!text.empty()) {
        ++number;
        const auto end = text.find('\n');
        std::string_view line = text.substr(0, end);
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
        if (const auto hash = line.find('#'); hash != std::string_view::npos) line = line.substr(0, hash);
        std::vector<std::string_view> words;
        while (true) {
            while (!line.empty() && space(line.front())) line.remove_prefix(1);
            if (line.empty()) break;
            std::size_t n = 0;
            while (n < line.size() && !space(line[n])) ++n;
            words.push_back(line.substr(0, n));
            line.remove_prefix(n);
        }
        if (words.empty()) continue;
        const std::string where = "line " + std::to_string(number) + ": ";
        const auto title = remap_title(words[0]);
        if (!title) {
            table.notes.push_back(where + "\"" + std::string(words[0]) + "\" isn't a title ID such as PPSA01234, line left out");
            continue;
        }
        if (words.size() == 1) {
            table.notes.push_back(where + *title + " has no swaps, line left out");
            continue;
        }
        ButtonSwaps swaps;
        std::string error;
        for (std::size_t i = 1; i < words.size() && error.empty(); ++i) {
            const std::string word = lower(words[i]);
            const auto equals = word.find('=');
            if (equals == std::string::npos || word.find('=', equals + 1) != std::string::npos) {
                error = "\"" + std::string(words[i]) + "\" isn't a swap such as cross=circle";
                break;
            }
            const std::string a = word.substr(0, equals), b = word.substr(equals + 1);
            if (a == "l2_max" || a == "r2_max") {
                auto &limit = a == "l2_max" ? swaps.left_max : swaps.right_max;
                int value = 0;
                if (b.size() <= 3 && b.find_first_not_of("0123456789") == std::string::npos)
                    for (char c : b) value = value * 10 + (c - '0');
                if (limit || value < 32 || value > 255)
                    error = a + " needs one value from 32 to 255";
                else
                    limit = static_cast<uint8_t>(value);
                continue;
            }
            if (word == "effects=off" && !swaps.effects_off) {
                swaps.effects_off = true;
                continue;
            }
            const auto bit_a = remap_button(a), bit_b = remap_button(b);
            if (!bit_a || !bit_b) {
                error = "\"" + (bit_a ? b : a) + "\" isn't a button that can swap (cross circle square triangle l1 r1 l2 r2 l3 r3 "
                                                 "up down left right)";
            } else if (*bit_a == *bit_b) {
                error = "\"" + std::string(words[i]) + "\" swaps a button with itself";
            } else if (((*bit_a | *bit_b) & remap_triggers) && (*bit_a | *bit_b) != remap_triggers) {
                error = "L2 and R2 swap only with each other (\"" + std::string(words[i]) + "\")";
            } else if (!swaps.add(*bit_a, *bit_b)) {
                error = "a button in \"" + std::string(words[i]) + "\" already swaps on this line";
            }
        }
        if (!error.empty()) {
            table.notes.push_back(where + error + ", line left out");
            continue;
        }
        if (table.titles.contains(*title))
            table.notes.push_back(where + *title + " named again, this line replaces the one before");
        table.titles[*title] = swaps;
    }
    return table;
}

}  // namespace prospero
