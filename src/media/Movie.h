// Full-motion video via AVFoundation (replaces SMACKW32). Plays the MP4s produced by
// tools/import_assets.sh (from the GOG 24-bit AVIs, optionally upscaled). Frames are drawn at
// window resolution, not through the 8-bit framebuffer.
#pragma once
#include <SDL3/SDL.h>

#include <memory>
#include <string>

namespace pax {

class Movie {
public:
    Movie();
    ~Movie();
    Movie(const Movie&) = delete;
    Movie& operator=(const Movie&) = delete;

    bool open(const std::string& path, SDL_Renderer* renderer);
    void play();
    void stop();
    bool finished() const;
    void setVolume(float v);
    // Draw the newest frame, fitted to `area` by width and centered (the original showed
    // 640x288 movies letterboxed inside the 640x480 screen).
    void render(const SDL_FRect& area);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace pax
