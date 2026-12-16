#include "media/Sound.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>

namespace pax {

namespace {
struct Entry { int id; const char* path; };
const Entry kTable[] = {
#include "media/SoundTable.inc"
};
std::string Lower(std::string s) {
    for (auto& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
}  // namespace

const char* Sound::pathFor(int id) {
    for (const auto& e : kTable)
        if (e.id == id) return e.path;
    return nullptr;
}

bool Sound::init(const std::string& gameDir) {
    gameDir_ = gameDir;
    // The table's case ("Sound/Species/Selects/Flselect.wav") differs from the files on disk
    // ("SPECIES/SELECTS/FLSELECT.WAV"), so index everything case-insensitively.
    namespace fs = std::filesystem;
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(gameDir + "/Sound", ec); it != fs::recursive_directory_iterator(); ++it) {
        if (!it->is_regular_file()) continue;
        files_[Lower(fs::relative(it->path(), gameDir).generic_string())] = it->path().string();
    }
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        std::fprintf(stderr, "audio init failed: %s\n", SDL_GetError());
        return false;
    }
    device_ = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (!device_) {
        std::fprintf(stderr, "no audio device: %s\n", SDL_GetError());
        return false;
    }
    return true;
}

int Sound::checkAll() {
    int failed = 0, n = 0;
    for (const auto& e : kTable) { ++n; if (!load(e.id)) ++failed; }
    std::printf("sound check: %d/%d loaded\n", n - failed, n);
    return failed;
}

void Sound::shutdown() {
    stopAll();
    if (device_) SDL_CloseAudioDevice(device_);
    device_ = 0;
}

std::string Sound::resolve(const std::string& rel) const {
    auto it = files_.find(Lower(rel));
    return it == files_.end() ? std::string() : it->second;
}

const Sound::Clip* Sound::load(int id) {
    if (auto it = clips_.find(id); it != clips_.end()) return it->second.data.empty() ? nullptr : &it->second;
    Clip& c = clips_[id];
    const char* rel = pathFor(id);
    const std::string path = rel ? resolve(rel) : std::string();
    if (path.empty()) {
        std::fprintf(stderr, "Can't find soundid %i\n", id);  // same message as the original
        return nullptr;
    }
    Uint8* buf = nullptr;
    Uint32 len = 0;
    if (!SDL_LoadWAV(path.c_str(), &c.spec, &buf, &len)) {
        std::fprintf(stderr, "%s: %s\n", path.c_str(), SDL_GetError());
        return nullptr;
    }
    c.data.assign(buf, buf + len);
    SDL_free(buf);
    return &c;
}

int Sound::play(int id, bool loop) {
    if (!device_) return 0;
    const Clip* clip = load(id);
    if (!clip) return 0;
    SDL_AudioStream* s = SDL_CreateAudioStream(&clip->spec, nullptr);
    if (!s) return 0;
    SDL_SetAudioStreamGain(s, id < 33000 ? fxVolume_ : voiceVolume_);
    SDL_PutAudioStreamData(s, clip->data.data(), int(clip->data.size()));
    if (!loop) SDL_FlushAudioStream(s);
    SDL_BindAudioStream(device_, s);
    const int h = nextHandle_++;
    voices_.push_back({h, clip, s, loop});
    return h;
}

void Sound::stop(int handle) {
    for (auto it = voices_.begin(); it != voices_.end(); ++it)
        if (it->handle == handle) {
            SDL_DestroyAudioStream(it->stream);
            voices_.erase(it);
            return;
        }
}

void Sound::stopAll() {
    for (auto& v : voices_) SDL_DestroyAudioStream(v.stream);
    voices_.clear();
}

void Sound::update() {
    for (auto it = voices_.begin(); it != voices_.end();) {
        const int queued = SDL_GetAudioStreamQueued(it->stream);
        if (it->loop) {
            // keep at least one more copy queued so the loop is gapless
            if (queued < int(it->clip->data.size()))
                SDL_PutAudioStreamData(it->stream, it->clip->data.data(), int(it->clip->data.size()));
            ++it;
        } else if (queued <= 0 && SDL_GetAudioStreamAvailable(it->stream) <= 0) {
            SDL_DestroyAudioStream(it->stream);
            it = voices_.erase(it);
        } else {
            ++it;
        }
    }
}

}  // namespace pax
