#include "media/Movie.h"

#import <AVFoundation/AVFoundation.h>
#import <QuartzCore/QuartzCore.h>

#include <atomic>

namespace pax {

struct Movie::Impl {
    AVPlayer* player = nil;
    AVPlayerItem* item = nil;
    AVPlayerItemVideoOutput* output = nil;
    id endObserver = nil;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* texture = nullptr;
    int texW = 0, texH = 0;
    std::shared_ptr<std::atomic<bool>> done = std::make_shared<std::atomic<bool>>(false);

    ~Impl() { reset(); }
    void reset() {
        if (endObserver) [[NSNotificationCenter defaultCenter] removeObserver:endObserver];
        endObserver = nil;
        [player pause];
        player = nil; item = nil; output = nil;
        if (texture) SDL_DestroyTexture(texture);
        texture = nullptr;
        texW = texH = 0;
        done->store(false);
    }
};

Movie::Movie() : impl_(std::make_unique<Impl>()) {}
Movie::~Movie() = default;

bool Movie::open(const std::string& path, SDL_Renderer* renderer) {
    @autoreleasepool {
        impl_->reset();
        impl_->renderer = renderer;
        NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path.c_str()]];
        if (![[NSFileManager defaultManager] fileExistsAtPath:url.path]) return false;
        impl_->item = [AVPlayerItem playerItemWithURL:url];
        NSDictionary* attrs = @{(id)kCVPixelBufferPixelFormatTypeKey : @(kCVPixelFormatType_32BGRA)};
        impl_->output = [[AVPlayerItemVideoOutput alloc] initWithPixelBufferAttributes:attrs];
        [impl_->item addOutput:impl_->output];
        impl_->player = [AVPlayer playerWithPlayerItem:impl_->item];
        auto done = impl_->done;
        // queue:nil delivers on the posting thread, so no main run loop is needed.
        impl_->endObserver = [[NSNotificationCenter defaultCenter]
            addObserverForName:AVPlayerItemDidPlayToEndTimeNotification
                        object:impl_->item
                         queue:nil
                    usingBlock:^(NSNotification*) { done->store(true); }];
        return true;
    }
}

void Movie::play() { [impl_->player play]; }

void Movie::stop() { impl_->reset(); }

bool Movie::finished() const {
    if (!impl_->player) return true;
    if (impl_->item.status == AVPlayerItemStatusFailed) return true;
    return impl_->done->load();
}

void Movie::setVolume(float v) { impl_->player.volume = v; }

void Movie::render(const SDL_FRect& area) {
    if (!impl_->output) return;
    @autoreleasepool {
        CMTime t = [impl_->output itemTimeForHostTime:CACurrentMediaTime()];
        if ([impl_->output hasNewPixelBufferForItemTime:t]) {
            CVPixelBufferRef pb = [impl_->output copyPixelBufferForItemTime:t itemTimeForDisplay:nullptr];
            if (pb) {
                const int w = int(CVPixelBufferGetWidth(pb)), h = int(CVPixelBufferGetHeight(pb));
                if (!impl_->texture || w != impl_->texW || h != impl_->texH) {
                    if (impl_->texture) SDL_DestroyTexture(impl_->texture);
                    impl_->texture = SDL_CreateTexture(impl_->renderer, SDL_PIXELFORMAT_ARGB8888,
                                                       SDL_TEXTUREACCESS_STREAMING, w, h);
                    SDL_SetTextureScaleMode(impl_->texture, SDL_SCALEMODE_LINEAR);
                    impl_->texW = w;
                    impl_->texH = h;
                }
                CVPixelBufferLockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
                SDL_UpdateTexture(impl_->texture, nullptr, CVPixelBufferGetBaseAddress(pb),
                                  int(CVPixelBufferGetBytesPerRow(pb)));
                CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
                CVPixelBufferRelease(pb);
            }
        }
    }
    if (!impl_->texture) return;
    const float h = area.w * impl_->texH / impl_->texW;
    const SDL_FRect dst{area.x, area.y + (area.h - h) * 0.5f, area.w, h};
    SDL_RenderTexture(impl_->renderer, impl_->texture, nullptr, &dst);
}

}  // namespace pax
