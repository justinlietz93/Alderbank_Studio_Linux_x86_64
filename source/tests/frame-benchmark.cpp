#include "../engine/orbit.hpp"
#include "../native/landscape.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
constexpr int frames = 120;
constexpr double tau = 6.2831853071795864769;
using Clock = std::chrono::steady_clock;

struct TimedScene {
    Frame frame;
    ObjectPicks picks;
    const bw::World& world;
    const bw::Actor& actor;
    Camera camera;
    Gait pose;
    bw::Point selected;

    double draw() {
        const auto start = Clock::now();
        drawLandscape(frame, world, actor, camera, selected, {}, &pose, &picks);
        return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    }
};

// Measure painted pixels after the clock stops. A black scene or a missing
// pick surface should never produce a successful receipt.
struct Coverage {
    int actorPixels = 0;
    int objectPixels = 0;
    int actorHeight = 0;
};

Coverage coverage(const TimedScene& scene) {
    const auto& mask = scene.picks;
    if (mask.height != scene.frame.height || mask.width != scene.frame.width)
        throw std::runtime_error("Pick surface dimensions do not match the scene");
    int top = mask.height, bottom = -1;
    Coverage result;
    for (int y = 0; y < mask.height; ++y) {
        for (int x = 0; x < mask.width; ++x) {
            const auto owner = mask.read(x, y);
            if (owner == ObjectPicks::self) {
                ++result.actorPixels;
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            } else if (owner != 0) {
                ++result.objectPixels;
            }
        }
    }
    if (bottom >= top)
        result.actorHeight = bottom - top + 1;
    if (!result.actorPixels || !result.objectPixels)
        throw std::runtime_error("Scene lacks visible actor or object pixels");
    return result;
}

void run(const char* fixture, int windowWidth, int windowHeight, const std::string& endpoint) {
    if (windowWidth <= 0 || windowHeight <= 0 || (endpoint != "near" && endpoint != "far"))
        throw std::runtime_error("Supply a positive width and height and a far or near endpoint");
    std::ifstream input(fixture);
    if (!input)
        throw std::runtime_error("Cannot open world fixture");
    std::ostringstream data;
    data << input.rdbuf();
    const auto world = bw::restore(data.str());
    const auto& actor = world.actors.at(bw::SETTLER);
    const double x = actor.player.x, y = actor.player.y;
    const double startYaw = 113.0 * tau / 360.0;
    // The viewport and endpoint settings below use the launcher's scene geometry.
    const engine::Viewport viewport(windowWidth, windowHeight);
    const int width = viewport.width, height = viewport.height;
    Camera camera;
    camera.focusX = x;
    camera.focusY = y;
    camera.yaw = startYaw;
    camera.zoom = endpoint == "far" ? engine::OrbitCamera::minZoom : engine::OrbitCamera::maxZoom;
    const bw::Point selected{actor.player.x, actor.player.y};
    TimedScene scene{Frame(width, height), {}, world, actor, camera, {x, y, 0}, selected};
    const double first = scene.draw();
    const auto visible = coverage(scene);
    std::vector<double> elapsed;
    elapsed.reserve(frames);
    for (int i = 1; i <= frames; ++i) {
        scene.camera.yaw = std::remainder(startYaw + tau * i / frames, tau);
        elapsed.push_back(scene.draw());
    }
    auto ordered = elapsed;
    std::sort(ordered.begin(), ordered.end());
    const double median = (ordered[(frames - 1) / 2] + ordered[frames / 2]) / 2.0;
    const auto p95Index = static_cast<std::size_t>(std::ceil(.95 * frames)) - 1;
    std::cout << std::fixed << std::setprecision(4)
              << "{\"endpoint\":\"" << endpoint << "\",\"window\":[" << windowWidth << ',' << windowHeight
              << "],\"viewport\":[" << width << ',' << height << "],\"zoom\":" << camera.zoom
              << ",\"tilt_setting\":" << camera.tilt << ",\"projection_pitch\":" << camera.pitch() << ",\"actor_position\":[" << x << ',' << y
              << "],\"initial_actor_pick_pixels\":" << visible.actorPixels
              << ",\"initial_actor_pick_height_px\":" << visible.actorHeight
              << ",\"initial_other_object_pick_pixels\":" << visible.objectPixels
              << ",\"first_scene_ms\":" << first << ",\"steady_frames\":" << frames
              << ",\"median_ms\":" << median << ",\"p95_ms\":" << ordered[p95Index]
              << ",\"max_ms\":" << ordered.back() << ",\"samples_ms\":[";
    for (std::size_t i = 0; i < elapsed.size(); ++i)
        std::cout << (i ? "," : "") << elapsed[i];
    std::cout << "]}\n";
}
}

int main(int argc, char** argv) {
    if (argc != 5) {
        std::cerr << "Usage: frame-benchmark WORLD.json WINDOW_WIDTH WINDOW_HEIGHT far|near\n";
        return 2;
    }
    try {
        run(argv[1], std::stoi(argv[2]), std::stoi(argv[3]), argv[4]);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
