// Background music (replaces MSS redbook CD audio). The original played CD tracks 2..14;
// tools/import_assets.sh puts them in media/music/TrackNN.{mp3,m4a} with the original numbering.
#pragma once
#include <memory>
#include <string>

namespace pax {

class Music {
public:
    Music();
    ~Music();
    void setDirectory(const std::string& dir) { dir_ = dir; }
    bool playTrack(int cdTrack, bool loop = true);  // cdTrack: 2..14
    void stop();
    void setVolume(float v);
    int currentTrack() const { return track_; }

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::string dir_;
    int track_ = 0;
};

}  // namespace pax
