#pragma once
#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// Bindings observe the last rendered layout. The driver cannot call game rules.
struct ReplayBindings {
    using Pixel = std::optional<std::pair<int, int>>;
    std::function<Pixel(const std::string&)> hit;
    std::function<Pixel(int, int)> tile;
    std::function<bool(const std::string&)> capture;
    std::function<void(int,int)> resize;
    std::function<std::int64_t()> turn;
};

class Replay {
public:
    explicit Replay(const std::string& path);
    void tick(bool busy, const ReplayBindings& bindings);
private:
    struct Line { int number; std::string op, arguments; };
    std::vector<Line> lines;
    size_t next = 0;
    unsigned waitFrames = 0;
    std::chrono::steady_clock::time_point settleSince{};
};
