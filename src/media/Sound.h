// Sound effects and voices (replaces the Miles "quick" API used by FUN_00485940).
// Sounds are addressed by the game's own ids; SoundTable.inc maps them to WAV files.
// Ids below 33000 use the effects volume, ids from 33000 the voice volume (as the original).
#pragma once
#include <SDL3/SDL.h>

#include <map>
#include <string>
#include <vector>

namespace pax {

class Sound {
public:
    bool init(const std::string& gameDir);
    void shutdown();

    // Play sound `id`; loop = keep repeating until stopped. Returns a handle (0 on failure).
    int play(int id, bool loop = false);
    void stop(int handle);
    void stopAll();
    // Re-queue looping sounds and reap finished ones; call once per frame.
    void update();

    void setEffectsVolume(float v) { fxVolume_ = v; }
    void setVoiceVolume(float v) { voiceVolume_ = v; }
    static const char* pathFor(int id);
    // Load every sound in the table; returns the number that failed (for --sound-check).
    int checkAll();

private:
    struct Clip { SDL_AudioSpec spec{}; std::vector<uint8_t> data; };
    struct Voice { int handle; const Clip* clip; SDL_AudioStream* stream; bool loop; };
    const Clip* load(int id);
    std::string resolve(const std::string& relPath) const;

    SDL_AudioDeviceID device_ = 0;
    std::string gameDir_;
    std::map<std::string, std::string> files_;  // lower-case relative path -> real path
    std::map<int, Clip> clips_;
    std::vector<Voice> voices_;
    int nextHandle_ = 1;
    float fxVolume_ = 0.8f, voiceVolume_ = 0.9f;
};

}  // namespace pax
