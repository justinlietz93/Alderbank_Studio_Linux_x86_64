#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

// CPU image used by the landscape, interface and native window presenter.
struct Frame {
    int width = 0, height = 0;
    std::vector<std::uint32_t> pixels;
    explicit Frame(int w = 0, int h = 0) { resize(w, h); }
    void resize(int w, int h) {
        width = std::max(0, w);
        height = std::max(0, h);
        pixels.resize(static_cast<std::size_t>(width) * height);
    }
    void clear(std::uint32_t color) {
        std::fill(pixels.begin(), pixels.end(), color | 0xff000000u);
    }
    void rect(int x, int y, int w, int h, std::uint32_t color) {
        const int left = std::clamp(x, 0, width), right = std::clamp(x+w, 0, width);
        if (left >= right) return;
        for (int row=std::max(0,y); row<std::min(height,y+h); ++row) {
            auto first=pixels.begin()+row*width;
            std::fill(first+left, first+right, color | 0xff000000u);
        }
    }
};
