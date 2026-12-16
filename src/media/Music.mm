#include "media/Music.h"

#import <AVFoundation/AVFoundation.h>

#include <cstdio>

namespace pax {

struct Music::Impl {
    AVAudioPlayer* player = nil;
    float volume = 0.8f;
};

Music::Music() : impl_(std::make_unique<Impl>()) {}
Music::~Music() { stop(); }

bool Music::playTrack(int cdTrack, bool loop) {
    @autoreleasepool {
        stop();
        for (const char* ext : {"mp3", "m4a"}) {
            char name[32];
            snprintf(name, sizeof name, "/Track%02d.%s", cdTrack, ext);
            NSString* path = [NSString stringWithUTF8String:(dir_ + name).c_str()];
            if (![[NSFileManager defaultManager] fileExistsAtPath:path]) continue;
            NSError* err = nil;
            impl_->player = [[AVAudioPlayer alloc] initWithContentsOfURL:[NSURL fileURLWithPath:path] error:&err];
            if (!impl_->player) continue;
            impl_->player.numberOfLoops = loop ? -1 : 0;
            impl_->player.volume = impl_->volume;
            [impl_->player play];
            track_ = cdTrack;
            return true;
        }
        return false;
    }
}

void Music::stop() {
    [impl_->player stop];
    impl_->player = nil;
    track_ = 0;
}

void Music::setVolume(float v) {
    impl_->volume = v;
    impl_->player.volume = v;
}

}  // namespace pax
