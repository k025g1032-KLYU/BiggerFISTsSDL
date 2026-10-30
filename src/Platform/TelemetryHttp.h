#pragma once

#include <filesystem>
#include <string>
#include <string_view>

std::string LoadTelemetryEndpoint(const std::filesystem::path& path);
bool SendTelemetryBatch(std::string_view endpoint, std::string_view body);
