#pragma once

#include "edds/errors.hpp"
#include "edds/protocol.hpp"
#include "edds/transport.hpp"

#include <chrono>
#include <deque>
#include <utility>
#include <vector>

class MockTransport final : public edds::ITransport {
public:
    enum class ActionKind {
        Bytes,
        Timeout,
        TransportError
    };

    struct Action {
        ActionKind kind{ActionKind::Bytes};
        edds::Bytes bytes;
    };

    void connect() override {
        open_ = true;
        ++connect_count;
    }

    void close() noexcept override {
        open_ = false;
    }

    void write_exact(const edds::Bytes& bytes, std::chrono::milliseconds) override {
        if (!open_) {
            throw edds::TransportError("mock transport is closed");
        }
        writes.push_back(bytes);
    }

    edds::Bytes read_exact(std::size_t size, std::chrono::milliseconds) override {
        if (!open_) {
            throw edds::TransportError("mock transport is closed");
        }

        while (read_buffer_.size() < size) {
            if (actions.empty()) {
                throw edds::TimeoutError("mock read queue is empty");
            }
            Action action = std::move(actions.front());
            actions.pop_front();
            if (action.kind == ActionKind::Timeout) {
                throw edds::TimeoutError("mock timeout");
            }
            if (action.kind == ActionKind::TransportError) {
                throw edds::TransportError("mock transport error");
            }
            read_buffer_.insert(read_buffer_.end(), action.bytes.begin(), action.bytes.end());
        }

        edds::Bytes out(read_buffer_.begin(), read_buffer_.begin() + static_cast<std::ptrdiff_t>(size));
        read_buffer_.erase(read_buffer_.begin(), read_buffer_.begin() + static_cast<std::ptrdiff_t>(size));
        return out;
    }

    [[nodiscard]] bool is_open() const noexcept override {
        return open_;
    }

    void push_frame(const edds::Frame& frame) {
        actions.push_back(Action{ActionKind::Bytes, edds::ProtocolCodec::encode(frame)});
    }

    void push_timeout() {
        actions.push_back(Action{ActionKind::Timeout, {}});
    }

    void push_transport_error() {
        actions.push_back(Action{ActionKind::TransportError, {}});
    }

    bool open_{false};
    int connect_count{0};
    std::vector<edds::Bytes> writes;
    std::deque<Action> actions;

private:
    edds::Bytes read_buffer_;
};
