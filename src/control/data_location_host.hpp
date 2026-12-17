// SPDX-License-Identifier: GPL-3.0-only
// The host's data folder on the console (issue 89; the rules are in data_location.hpp). main_ps5.cpp calls start() before
// Sunshine reads its configuration; everything that keeps data uses folder(), and what stays on the console
// platf::appdata().
#pragma once

#include <filesystem>
#include <string>

namespace prospero::data_location {

// The folder the data is in: /data/prosperosunshine, or a drive's folder the pointer names. Set by start().
const std::filesystem::path &folder();

// At start: does the change asked for at the last run, finds the data folder and waits for a drive's (kWaitSeconds). While
// it isn't there, the host holds: only the control socket answers (STATUS with data=held, DATALOCATION, FILE, INSTALL,
// QUIT), and it starts on as soon as the folder is there or the player chose another. Nothing is written to a data folder
// meanwhile, so no new identity is made. False when QUIT came while it held.
bool start();

// What start() did, for sunshine.log once it is open (start() writes host_diag.log only): one line each.
std::string start_notes();

// DATALOCATION <rest> on the control socket (app/src/psapp/data_location.hpp). `may_change`: the app on this console, not
// the web page or the LAN.
std::string command(const std::string &rest, bool may_change);

}  // namespace prospero::data_location
