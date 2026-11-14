#pragma once

// CommonLibSSE-NG core.
#include <RE/Skyrim.h>
#include <REL/Relocation.h>
#include <SKSE/API.h>
#include <SKSE/SKSE.h>
using namespace std::literals;

// Standard library.
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <format>
#include <mutex>
#include <string>
#include <vector>

// spdlog logging.
#include <spdlog/spdlog.h>
#include <spdlog/sinks/basic_file_sink.h>

namespace logger = SKSE::log;

#define DLLEXPORT __declspec(dllexport)
