#pragma once

#include <string>

namespace sjt {

std::string executable_dir();
bool file_exists(const std::string& path);
std::string join_path(const std::string& a, const std::string& b);

// Finds the directory containing actions.json. Checks, in order:
// cli_override, $SJT_ACTIONS_DIR, <exe_dir>/actions, <exe_dir>/../actions,
// <exe_dir>/../share/steamvr-joystick-toggle/actions, <cwd>/actions.
// Returns an empty string if none of them contains actions.json.
std::string find_actions_dir(const std::string& cli_override);

std::string default_config_path();

} // namespace sjt
