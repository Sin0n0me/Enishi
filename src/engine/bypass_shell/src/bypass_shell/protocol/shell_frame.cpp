#include "shell_frame.h"

namespace enishi::bypass_shell::protocol {
    namespace {
        constexpr unsigned BYTE_BITS = 8;
        constexpr std::size_t BYTE_MASK = 0xff;
        constexpr std::size_t LENGTH_BYTES = 4;
        constexpr std::string_view MAGIC = "ESH1";
        constexpr std::size_t KIND_OFFSET = MAGIC.size();
        constexpr std::size_t LENGTH_OFFSET = KIND_OFFSET + 1;
        constexpr std::size_t HEADER_SIZE = LENGTH_OFFSET + LENGTH_BYTES;

        std::expected<std::vector<ShellEvent>, std::string> parse_frames(
            std::string_view& pending) {
            std::vector<ShellEvent> events;
            while (!(pending.size() < HEADER_SIZE)) {
                if (!pending.starts_with(MAGIC)) {
                    return std::unexpected("Invalid shell protocol");
                }
                const auto kind =
                    static_cast<ShellEventKind>(static_cast<unsigned char>(pending[KIND_OFFSET]));
                if (kind < ShellEventKind::Started || kind > ShellEventKind::Exited) {
                    return std::unexpected("Invalid shell event kind");
                }
                std::size_t size{};
                for (std::size_t index = 0; index < LENGTH_BYTES; ++index) {
                    size = (size << BYTE_BITS) |
                           static_cast<unsigned char>(pending[LENGTH_OFFSET + index]);
                }
                if (size > MAX_PAYLOAD) {
                    return std::unexpected("Shell payload exceeds limit");
                }
                if (pending.size() < HEADER_SIZE + size) {
                    break;
                }
                events.push_back({0, kind, std::string(pending.substr(HEADER_SIZE, size))});
                pending.remove_prefix(HEADER_SIZE + size);
            }
            return events;
        }
    } // namespace
    std::expected<std::string, std::string> encode_frame(
        ShellEventKind kind, std::string_view data) {
        if (data.size() > MAX_PAYLOAD) {
            return std::unexpected("Shell event exceeds payload limit");
        }
        std::string frame(MAGIC);
        frame.push_back(static_cast<char>(kind));
        // Network length = sum(byte[i] * 2^(8 * (3-i))).
        for (std::size_t index = 0; index < LENGTH_BYTES; ++index) {
            frame.push_back(static_cast<char>(
                (data.size() >> (BYTE_BITS * (LENGTH_BYTES - index - 1))) & BYTE_MASK));
        }
        frame.append(data);
        return frame;
    }

    std::expected<std::vector<ShellEvent>, std::string> consume_frames(std::string& pending) {
        std::string_view remaining(pending);
        auto events = parse_frames(remaining);
        // Discard the valid prefix even when the next frame is malformed.
        pending.erase(0, pending.size() - remaining.size());
        return events;
    }
} // namespace enishi::bypass_shell::protocol
