#pragma once
#include <bypass_shell/shell_event.h>
#include <expected>
#include <string_view>
#include <vector>

namespace enishi::bypass_shell::protocol {
    std::expected<std::string, std::string> encode_frame(
        ShellEventKind kind, std::string_view data);
    std::expected<std::vector<ShellEvent>, std::string> consume_frames(std::string& pending);
} // namespace enishi::bypass_shell::protocol
