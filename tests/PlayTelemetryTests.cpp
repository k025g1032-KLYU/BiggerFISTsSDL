#include "Platform/PlayTelemetry.h"
#include "Platform/TelemetryHttp.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

namespace {
bool WaitFor(const std::atomic<int>& count, int expected) {
    for (int step = 0; step < 100; ++step) {
        if (count.load() >= expected) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}
}

int main() {
    const auto directory = std::filesystem::current_path() / "build" /
        ("biggerfists-telemetry-test-" +
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(directory);
    const auto endpointFile = directory / "telemetry.cfg";
    {
        std::ofstream config(endpointFile, std::ios::binary);
        config << "endpoint https://example.com/v1/events\r\n";
    }
    if (LoadTelemetryEndpoint(endpointFile) !=
        "https://example.com/v1/events") return 11;
    std::atomic<int> sends = 0;
    std::string firstSession;
    {
        PlayTelemetry telemetry(directory, "test-build", [&](std::string_view body) {
            if (body.find("\"type\":\"phase_enter\"") ==
                    std::string_view::npos ||
                body.find("\"phase\":\"Day1\"") ==
                    std::string_view::npos)
                return false;
            ++sends;
            return true;
        });
        if (!telemetry.NeedsNotice()) return 1;
        telemetry.Record("phase_enter", 1,
            {{"phase", std::string("Day1")}});
        telemetry.RequestFlush();
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        if (sends != 0) return 2;
        telemetry.AcknowledgeNotice();
        firstSession = telemetry.GetSessionId();
        telemetry.Record("phase_enter", 60,
            {{"phase", std::string("Day1")}});
        telemetry.RequestFlush();
        if (!WaitFor(sends, 1)) return 3;
        telemetry.SetEnabled(false);
        telemetry.Record("phase_enter", 120,
            {{"phase", std::string("Day2")}});
        telemetry.RequestFlush();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        if (sends != 1) return 4;
    }
    {
        PlayTelemetry telemetry(directory, "test-build", [&](std::string_view) {
            ++sends;
            return true;
        });
        if (telemetry.NeedsNotice() || telemetry.IsEnabled() ||
            telemetry.GetSessionId() == firstSession) {
            std::printf("FAIL: reload notice=%d enabled=%d sameSession=%d\n",
                telemetry.NeedsNotice(), telemetry.IsEnabled(),
                telemetry.GetSessionId() == firstSession);
            return 5;
        }
        telemetry.SetEnabled(true);
        telemetry.Record("session_start", 0);
        telemetry.RequestFlush();
        if (!WaitFor(sends, 2)) return 6;
    }
    const auto offlineDirectory = directory / "offline";
    std::filesystem::create_directories(offlineDirectory);
    std::atomic<int> attempts = 0;
    {
        PlayTelemetry telemetry(offlineDirectory, "test-build",
            [&](std::string_view) {
                ++attempts;
                return false;
            });
        telemetry.AcknowledgeNotice();
        telemetry.Record("phase_enter", 5,
            {{"phase", std::string("Boss")}});
        telemetry.RequestFlush();
        if (!WaitFor(attempts, 1)) return 7;
    }
    std::ifstream queued(offlineDirectory / "play-data-queue.jsonl");
    std::string queuedLine;
    if (!std::getline(queued, queuedLine) ||
        queuedLine.find("\"phase\":\"Boss\"") == std::string::npos)
        return 8;
    queued.close();
    std::atomic<int> recovered = 0;
    {
        PlayTelemetry telemetry(offlineDirectory, "test-build",
            [&](std::string_view body) {
                if (body.find("\"phase\":\"Boss\"") ==
                    std::string_view::npos) return false;
                ++recovered;
                return true;
            });
        telemetry.RequestFlush();
        if (!WaitFor(recovered, 1)) return 9;
        telemetry.SetEnabled(false);
    }
    std::ifstream cleared(offlineDirectory / "play-data-queue.jsonl");
    std::string clearedLine;
    if (std::getline(cleared, clearedLine)) return 10;
    cleared.close();
    std::filesystem::remove_all(directory);
    std::puts("PASS: play telemetry notice, offline queue, retry, opt-out and sessions");
    return 0;
}
