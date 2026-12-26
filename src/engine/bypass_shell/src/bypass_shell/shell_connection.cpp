#include "shell_connection.h"
#include "protocol/shell_frame.h"
#include <array>
#include <mutex>
#include <platform_impl/process/shell_socket.h>
#include <utility>

namespace enishi::bypass_shell {
    struct ShellConnection::Impl {
        std::unique_ptr<platform_impl::ShellSocket> socket =
            std::make_unique<platform_impl::ShellSocket>();
        std::string pending;
        std::mutex send_mutex;
    };
    ShellConnection::ShellConnection()
        : impl(std::make_unique<Impl>()) {
    }
    ShellConnection::~ShellConnection() = default;
    ShellConnection::ShellConnection(ShellConnection&&) noexcept = default;
    ShellConnection& ShellConnection::operator=(ShellConnection&&) noexcept = default;

    ShellResult<void> ShellConnection::connect(std::uint16_t port) {
        this->impl = std::make_unique<Impl>();
        return this->impl->socket->connect(port);
    }
    ShellResult<void> ShellConnection::listen(std::uint16_t port) {
        this->impl = std::make_unique<Impl>();
        return this->impl->socket->listen(port);
    }
    ShellResult<std::unique_ptr<ShellConnection>> ShellConnection::accept() {
        auto socket = this->impl->socket->accept();
        if (!socket.has_value()) {
            return std::unexpected(std::move(socket.error()));
        }
        if (*socket == nullptr) {
            return nullptr;
        }
        auto connection = std::make_unique<ShellConnection>();
        connection->impl->socket = std::move(*socket);
        return connection;
    }
    ShellResult<void> ShellConnection::send(ShellEventKind kind, std::string_view data) {
        std::lock_guard lock(this->impl->send_mutex);
        auto frame = protocol::encode_frame(kind, data);
        if (!frame.has_value()) {
            return std::unexpected(std::move(frame.error()));
        }
        return this->impl->socket->send(*frame);
    }
    ShellResult<std::vector<ShellEvent>> ShellConnection::receive() {
        std::array<char, MAX_PAYLOAD> buffer{};
        const auto count = this->impl->socket->receive(buffer);
        if (!count.has_value()) {
            return std::unexpected(count.error());
        }
        this->impl->pending.append(buffer.data(), *count);
        return protocol::consume_frames(this->impl->pending);
    }
} // namespace enishi::bypass_shell
