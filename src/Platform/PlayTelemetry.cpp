#include "Platform/PlayTelemetry.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <random>
#include <sstream>
#define NOMINMAX
#include <windows.h>

namespace {
constexpr std::int64_t kQueueLifetimeSeconds = 7 * 24 * 60 * 60;
constexpr std::size_t kMaximumQueueBytes = 1024 * 1024;

std::int64_t NowSeconds() {
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

std::string RandomId() {
    std::random_device random;
    std::ostringstream output;
    output << std::hex << std::setfill('0');
    for (int index = 0; index < 4; ++index)
        output << std::setw(8) << random();
    return output.str();
}

std::string EscapeJson(std::string_view value) {
    std::string result;
    result.reserve(value.size() + 2);
    for (unsigned char character : value) {
        switch (character) {
        case '"': result += "\\\""; break;
        case '\\': result += "\\\\"; break;
        case '\n': result += "\\n"; break;
        case '\r': result += "\\r"; break;
        case '\t': result += "\\t"; break;
        default:
            if (character < 32) result += '?';
            else result += static_cast<char>(character);
        }
    }
    return result;
}

std::string JsonValue(const TelemetryValue& value) {
    if (const auto* string = std::get_if<std::string>(&value))
        return "\"" + EscapeJson(*string) + "\"";
    if (const auto* integer = std::get_if<std::int64_t>(&value))
        return std::to_string(*integer);
    if (const auto* number = std::get_if<double>(&value)) {
        std::ostringstream output;
        output << std::setprecision(8) << *number;
        return output.str();
    }
    return std::get<bool>(value) ? "true" : "false";
}

bool ReplaceFile(const std::filesystem::path& temporary,
    const std::filesystem::path& destination) {
    std::error_code error;
    if (std::filesystem::exists(destination, error)) {
        if (ReplaceFileW(destination.c_str(), temporary.c_str(), nullptr,
                REPLACEFILE_IGNORE_MERGE_ERRORS, nullptr, nullptr)) return true;
        return false;
    }
    std::filesystem::rename(temporary, destination, error);
    return !error;
}
}

PlayTelemetry::PlayTelemetry(std::filesystem::path dataDirectory,
    std::string buildId, Sender sender)
    : dataDirectory_(std::move(dataDirectory)), buildId_(std::move(buildId)),
      sessionId_(RandomId()), sender_(std::move(sender)) {
    std::error_code error;
    std::filesystem::create_directories(dataDirectory_, error);
    Load();
    worker_ = std::jthread([this](std::stop_token stop) { WorkerLoop(stop); });
}

PlayTelemetry::~PlayTelemetry() {
    worker_.request_stop();
    wake_.notify_all();
    if (worker_.joinable()) worker_.join();
}

bool PlayTelemetry::IsEnabled() const {
    std::lock_guard lock(mutex_);
    return enabled_;
}

bool PlayTelemetry::NeedsNotice() const {
    std::lock_guard lock(mutex_);
    return !noticeAcknowledged_;
}

void PlayTelemetry::Load() {
    std::ifstream settings(dataDirectory_ / "play-data-settings.txt");
    std::string line;
    while (std::getline(settings, line)) {
        if (line == "enabled=0") enabled_ = false;
        else if (line == "notice=1") noticeAcknowledged_ = true;
        else if (line.starts_with("install_id="))
            installId_ = line.substr(sizeof("install_id=") - 1);
    }
    if (installId_.size() != 32 ||
        !std::all_of(installId_.begin(), installId_.end(), [](unsigned char c) {
            return std::isxdigit(c) != 0;
        })) installId_.clear();
    if (!enabled_) installId_.clear();

    const auto queuePath = dataDirectory_ / "play-data-queue.jsonl";
    std::error_code queueError;
    const auto queueBytes = std::filesystem::file_size(queuePath, queueError);
    std::ifstream saved;
    if (!queueError && queueBytes <= kMaximumQueueBytes + 65536)
        saved.open(queuePath);
    const std::int64_t now = NowSeconds();
    while (std::getline(saved, line)) {
        const std::size_t separator = line.find('\t');
        if (separator == std::string::npos) continue;
        try {
            const std::int64_t created = std::stoll(line.substr(0, separator));
            if (created > now - kQueueLifetimeSeconds && created <= now + 60 &&
                line.size() < 65536)
                queue_.push_back({created, line.substr(separator + 1)});
        } catch (...) {}
    }
    if (!enabled_ || installId_.empty()) queue_.clear();
    if (enabled_ && noticeAcknowledged_ && installId_.empty()) {
        installId_ = RandomId();
        SaveSettingsLocked();
    }
    dirty_ = true;
}

void PlayTelemetry::SaveSettingsLocked() {
    std::ofstream file(dataDirectory_ / "play-data-settings.txt.tmp",
        std::ios::trunc);
    if (!file) return;
    file << "enabled=" << (enabled_ ? 1 : 0) << "\nnotice="
        << (noticeAcknowledged_ ? 1 : 0) << "\ninstall_id=" << installId_ << '\n';
    file.close();
    if (!file) return;
    ReplaceFile(dataDirectory_ / "play-data-settings.txt.tmp",
        dataDirectory_ / "play-data-settings.txt");
}

void PlayTelemetry::SaveQueueLocked() {
    std::ofstream file(dataDirectory_ / "play-data-queue.jsonl.tmp",
        std::ios::trunc);
    if (!file) return;
    for (const QueuedEvent& event : queue_)
        file << event.createdAt << '\t' << event.json << '\n';
    file.close();
    if (!file) return;
    const bool saved = ReplaceFile(dataDirectory_ / "play-data-queue.jsonl.tmp",
        dataDirectory_ / "play-data-queue.jsonl");
    dirty_ = !saved;
}

void PlayTelemetry::AcknowledgeNotice() {
    std::lock_guard lock(mutex_);
    noticeAcknowledged_ = true;
    if (enabled_ && installId_.empty()) installId_ = RandomId();
    SaveSettingsLocked();
    wake_.notify_all();
}

void PlayTelemetry::SetEnabled(bool enabled) {
    std::lock_guard lock(mutex_);
    if (enabled_ == enabled) return;
    enabled_ = enabled;
    ++generation_;
    if (enabled_) installId_ = RandomId();
    else { installId_.clear(); queue_.clear(); dirty_ = true; }
    SaveSettingsLocked();
    wake_.notify_all();
}

std::string PlayTelemetry::MakeEvent(std::string_view type,
    std::uint64_t tick, const TelemetryFields& fields) const {
    std::string json = "{\"schema_version\":1,\"event_id\":\"" +
        RandomId() + "\",\"install_id\":\"" + installId_ +
        "\",\"session_id\":\"" + sessionId_ +
        "\",\"build_id\":\"" + EscapeJson(buildId_) +
        "\",\"tick\":" + std::to_string(tick) +
        ",\"type\":\"" + EscapeJson(type) + "\",\"data\":{";
    bool first = true;
    for (const auto& [key, value] : fields) {
        if (!first) json += ',';
        first = false;
        json += '"' + EscapeJson(key) + "\":" + JsonValue(value);
    }
    return json + "}}";
}

void PlayTelemetry::Record(std::string_view type, std::uint64_t tick,
    const TelemetryFields& fields) {
    std::lock_guard lock(mutex_);
    if (!enabled_ || !noticeAcknowledged_ || installId_.empty()) return;
    std::string json = MakeEvent(type, tick, fields);
    if (json.size() > 4096) return;
    queue_.push_back({NowSeconds(), std::move(json)});
    std::size_t bytes = 0;
    for (const QueuedEvent& event : queue_) bytes += event.json.size() + 24;
    while (bytes > kMaximumQueueBytes && !queue_.empty()) {
        bytes -= queue_.front().json.size() + 24;
        queue_.erase(queue_.begin());
    }
    dirty_ = true;
    wake_.notify_all();
}

void PlayTelemetry::RequestFlush() {
    std::lock_guard lock(mutex_);
    flushRequested_ = true;
    wake_.notify_all();
}

void PlayTelemetry::WorkerLoop(std::stop_token stop) {
    auto nextAttempt = std::chrono::steady_clock::now() +
        std::chrono::seconds(30);
    int retrySeconds = 5;
    while (!stop.stop_requested()) {
        std::unique_lock lock(mutex_);
        wake_.wait_until(lock, stop, nextAttempt, [this] {
            return dirty_ || flushRequested_;
        });
        if (dirty_) SaveQueueLocked();
        if (dirty_) {
            wake_.wait_for(lock, stop, std::chrono::seconds(1),
                [] { return false; });
            continue;
        }
        if (stop.stop_requested()) break;
        const auto now = std::chrono::steady_clock::now();
        if (!enabled_ || !noticeAcknowledged_ || queue_.empty() ||
            (!flushRequested_ && now < nextAttempt)) {
            if (dirty_) continue;
            wake_.wait_for(lock, stop, std::chrono::seconds(1), [] { return false; });
            continue;
        }
        flushRequested_ = false;
        const std::uint64_t generation = generation_;
        std::string body = "{\"events\":[";
        std::size_t count = 0;
        for (const QueuedEvent& event : queue_) {
            if (count >= 50 || body.size() + event.json.size() > 60000) break;
            if (count++) body += ',';
            body += event.json;
        }
        body += "]}";
        lock.unlock();
        bool sent = false;
        try { sent = sender_ && sender_(body); } catch (...) {}
        lock.lock();
        if (sent && generation == generation_ && enabled_) {
            queue_.erase(queue_.begin(), queue_.begin() +
                static_cast<std::ptrdiff_t>(count));
            dirty_ = true;
            retrySeconds = 5;
            nextAttempt = std::chrono::steady_clock::now() +
                (queue_.empty() ? std::chrono::seconds(30) :
                    std::chrono::seconds(1));
        } else {
            nextAttempt = std::chrono::steady_clock::now() +
                std::chrono::seconds(retrySeconds);
            retrySeconds = std::min(300, retrySeconds * 2);
        }
    }
    std::lock_guard lock(mutex_);
    if (dirty_) SaveQueueLocked();
}
