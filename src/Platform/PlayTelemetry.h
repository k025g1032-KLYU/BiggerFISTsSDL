#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

using TelemetryValue = std::variant<std::string, std::int64_t, double, bool>;
using TelemetryFields = std::vector<std::pair<std::string, TelemetryValue>>;

class PlayTelemetry {
public:
    using Sender = std::function<bool(std::string_view)>;

    PlayTelemetry(std::filesystem::path dataDirectory, std::string buildId,
        Sender sender);
    ~PlayTelemetry();
    PlayTelemetry(const PlayTelemetry&) = delete;
    PlayTelemetry& operator=(const PlayTelemetry&) = delete;

    bool IsEnabled() const;
    bool NeedsNotice() const;
    void AcknowledgeNotice();
    void SetEnabled(bool enabled);
    void Record(std::string_view type, std::uint64_t tick,
        const TelemetryFields& fields = {});
    void RequestFlush();
    const std::string& GetSessionId() const { return sessionId_; }

private:
    struct QueuedEvent {
        std::int64_t createdAt = 0;
        std::string json;
    };
    void Load();
    void SaveSettingsLocked();
    void SaveQueueLocked();
    void WorkerLoop(std::stop_token stop);
    std::string MakeEvent(std::string_view type, std::uint64_t tick,
        const TelemetryFields& fields) const;

    std::filesystem::path dataDirectory_;
    std::string buildId_;
    std::string sessionId_;
    std::string installId_;
    Sender sender_;
    mutable std::mutex mutex_;
    std::condition_variable_any wake_;
    std::jthread worker_;
    std::vector<QueuedEvent> queue_;
    bool enabled_ = true;
    bool noticeAcknowledged_ = false;
    bool dirty_ = false;
    bool flushRequested_ = false;
    std::uint64_t generation_ = 0;
};
