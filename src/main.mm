// Pax Imperia: Eminent Domain — native macOS port (work in progress).
//
// Flow, as in the original (FUN_0045da60): Mix_LOGOS → Pax2 intro → main menu (screen 1).
// F1 toggles the developer asset browser.
#include <SDL3/SDL.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <deque>
#include <filesystem>
#include <string>

#include "core/Assets.h"
#include "gfx/Screen.h"
#include "media/Movie.h"
#include "media/Music.h"
#include "media/Sound.h"
#include "ui/AssetBrowser.h"
#include "ui/MainMenu.h"
#include "ui/SpeciesScreen.h"
#include "ui/GameSetupScreen.h"
#include "core/Settings.h"
#include "ui/ViewScreen.h"

namespace fs = std::filesystem;
using namespace pax;

namespace {

struct Options {
    std::string dataDir;
    bool skipMovies = false;
    bool browser = false;
    std::string shot;  // render one frame to this PNG and exit
    std::string archive = "Main";
    int imageId = 46000;
    int paletteId = 1005;
    int menuVariant = -1;  // -1 random like the original
    int view = -1;         // --view ID: open a layout directly (with --vpal)
    int viewPalette = 0;
    bool debug = false;
    bool soundCheck = false;
    int simMs = 0;
    int tube = -1;         // --tube N: hover species tube N at sim time 2000 ms         // --sim-ms N: advance animations N ms before a --shot
};

Options ParseArgs(int argc, char** argv) {
    Options o;
    const char* home = std::getenv("HOME");
    o.dataDir = std::string(home ? home : ".") + "/Library/Application Support/PaxImperium";
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--data") o.dataDir = next();
        else if (a == "--skip-movies") o.skipMovies = true;
        else if (a == "--browser") o.browser = true;
        else if (a == "--shot") o.shot = next();
        else if (a == "--archive") { o.archive = next(); o.browser = true; }
        else if (a == "--id") { o.imageId = std::atoi(next().c_str()); o.browser = true; }
        else if (a == "--pal") o.paletteId = std::atoi(next().c_str());
        else if (a == "--menu") o.menuVariant = std::atoi(next().c_str());
        else if (a == "--view") o.view = std::atoi(next().c_str());
        else if (a == "--vpal") o.viewPalette = std::atoi(next().c_str());
        else if (a == "--debug") o.debug = true;
        else if (a == "--sound-check") {
            o.soundCheck = true;
        }
        else if (a == "--sim-ms") o.simMs = std::atoi(next().c_str());
        else if (a == "--tube") o.tube = std::atoi(next().c_str());
        else if (a == "--help" || a == "-h") {
            std::printf("usage: PaxImperia [--data DIR] [--skip-movies] [--menu 0|1] [--browser] [--debug]\n"
                        "                  [--view ID --vpal N]\n"
                        "                  [--archive NAME --id N --pal N] [--shot out.png]\n");
            std::exit(0);
        }
    }
    return o;
}

// Debug text at window resolution (not limited to 640x480), scaled for high-DPI displays.
void DrawText(SDL_Renderer* r, float x, float y, const std::string& s, float scale) {
    SDL_SetRenderScale(r, scale, scale);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 160);
    SDL_FRect bg{x / scale - 2, y / scale - 2, s.size() * 8.0f + 4, 12};
    SDL_RenderFillRect(r, &bg);
    SDL_SetRenderDrawColor(r, 220, 230, 255, 255);
    SDL_RenderDebugText(r, x / scale, y / scale, s.c_str());
    SDL_SetRenderScale(r, 1, 1);
}

bool SaveScreenshot(SDL_Renderer* r, const std::string& path) {
    SDL_Surface* s = SDL_RenderReadPixels(r, nullptr);
    if (!s) return false;
    const bool ok = SDL_SavePNG(s, path.c_str());
    SDL_DestroySurface(s);
    return ok;
}

}  // namespace

int main(int argc, char** argv) {
    const Options opt = ParseArgs(argc, argv);
    const std::string gameDir = opt.dataDir + "/game", mediaDir = opt.dataDir + "/media";
    if (!fs::exists(gameDir + "/Image")) {
        std::fprintf(stderr, "Game data not found in %s\nRun tools/import_assets.sh --gog <your GOG game folder> first.\n",
                     gameDir.c_str());
        return 1;
    }
    Assets assets;
    std::string err;
    if (!assets.load(gameDir, err)) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    const SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY |
                                  (opt.shot.empty() ? 0 : SDL_WINDOW_HIDDEN);
    if (!SDL_CreateWindowAndRenderer("Pax Imperia: Eminent Domain", 1280, 960, flags, &window, &renderer)) {
        std::fprintf(stderr, "SDL_CreateWindowAndRenderer: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetRenderVSync(renderer, 1);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    Screen screen;
    screen.init(renderer);

    MainMenu menu;
    std::srand(unsigned(std::time(nullptr)));
    const int variant = opt.menuVariant >= 0 ? opt.menuVariant & 1 : std::rand() % 2;  // FUN_00472eb0(2)
    if (!menu.init(assets, variant)) {
        std::fprintf(stderr, "failed to load main menu view\n");
        return 1;
    }
    AssetBrowser browser;
    browser.init(assets, opt.archive, opt.imageId, opt.paletteId);
    bool showBrowser = opt.browser;
    bool debugOverlay = opt.debug;
    // Current front-end screen: the main menu, or a generic layout (e.g. screen 8, species lab).
    ViewScreen subScreen;
    bool inSubScreen = false;
    auto openView = [&](uint32_t viewId, int palette) {
        std::string verr;
        if (subScreen.load(assets, viewId, palette, &verr)) inSubScreen = true;
        else std::fprintf(stderr, "%s\n", verr.c_str());
    };
    Music music;
    music.setDirectory(mediaDir + "/music");
    Sound sound;
    if (opt.shot.empty() || opt.soundCheck) sound.init(gameDir);
    if (opt.soundCheck) return sound.checkAll() == 0 ? 0 : 1;
    menu.view().setSound(&sound);
    Settings settings;
    settings.load(opt.dataDir + "/settings.ini");
    NewGameSettings newGame;
    SpeciesScreen species;
    bool inSpecies = false;
    GameSetupScreen setup;
    bool inSetup = false;
    auto openSpecies = [&] {  // screen 8; FUN_00488530 → FUN_00485620(3)
        if (!species.init(assets, opt.shot.empty() ? &sound : nullptr)) { std::fprintf(stderr, "failed to load species window\n"); return; }
        inSpecies = true;
        if (opt.shot.empty()) music.playTrack(3);
    };
    auto openSetup = [&] {  // screen 10; FUN_00441da0
        if (!setup.init(assets, opt.shot.empty() ? &sound : nullptr, settings, newGame)) { std::fprintf(stderr, "failed to load game setup\n"); return; }
        if (inSpecies) species.leave();
        inSpecies = false;
        inSetup = true;
        SDL_StartTextInput(window);
    };
    auto leaveSetup = [&] {
        if (!inSetup) return;
        setup.leave();
        inSetup = false;
        SDL_StopTextInput(window);
    };
    auto backToMenu = [&] {
        if (inSpecies) species.leave();
        leaveSetup();
        inSpecies = inSubScreen = false;
        if (opt.shot.empty()) music.playTrack(2);
    };
    if (opt.view == 11000) openSpecies();
    else if (opt.view == 10000) openSetup();
    else if (opt.view >= 0) openView(uint32_t(opt.view), opt.viewPalette);
    if (inSpecies)
        for (int t = 0; t <= opt.simMs; t += 16) {
            if (t == 2000 && opt.tube >= 0) species.hoverTube(opt.tube);
            species.update(uint64_t(t));
        }
    Movie movie;
    std::deque<std::string> movieQueue;
    if (!opt.skipMovies && opt.shot.empty()) movieQueue = {"Mix_LOGOS", "PAX2"};
    bool playingMovie = false;
    auto startMenuMusic = [&] {
        if (music.currentTrack() == 0 && opt.shot.empty())
            music.playTrack(2);  // FUN_004415c0 → FUN_00485620(2): menu plays CD track 2
    };
    auto nextMovie = [&] {
        movie.stop();
        playingMovie = false;
        while (!movieQueue.empty() && !playingMovie) {
            const std::string path = mediaDir + "/movies/" + movieQueue.front() + ".mp4";
            movieQueue.pop_front();
            if (movie.open(path, renderer)) { movie.play(); playingMovie = true; }
            else std::fprintf(stderr, "movie missing: %s\n", path.c_str());
        }
        if (!playingMovie) startMenuMusic();
    };
    auto playMovies = [&](std::deque<std::string> q) {
        music.stop();
        movieQueue = std::move(q);
        nextMovie();
    };
    nextMovie();

    float density = SDL_GetWindowPixelDensity(window);
    bool running = true;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) { running = false; continue; }
            if (e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) density = SDL_GetWindowPixelDensity(window);
            if (playingMovie) {  // any key or click skips, like the original
                if ((e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) nextMovie();
                continue;
            }
            MainMenu::Action act = MainMenu::Action::None;
            if (e.type == SDL_EVENT_KEY_DOWN) {
                const auto k = e.key.key;
                if (k == SDLK_Q && (e.key.mod & SDL_KMOD_GUI)) running = false;
                else if ((k == SDLK_RETURN && (e.key.mod & SDL_KMOD_ALT)) || (k == SDLK_F && (e.key.mod & SDL_KMOD_GUI)))
                    SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
                else if (k == SDLK_F1) showBrowser = !showBrowser;
                else if (k == SDLK_D && !showBrowser) debugOverlay = !debugOverlay;
                else if ((inSubScreen || inSpecies || inSetup) && k == SDLK_ESCAPE) backToMenu();
                else if (inSetup) setup.key(k);
                else if (k == SDLK_M && showBrowser) music.playTrack(music.currentTrack() >= 14 ? 2 : music.currentTrack() + 1);
                else if (showBrowser) browser.key(k, e.key.mod, screen);
                else if (!inSubScreen && !inSpecies) act = menu.key(k);
            } else if (e.type == SDL_EVENT_TEXT_INPUT && inSetup) {
                setup.textInput(e.text.text);
            } else if (!showBrowser && (e.type == SDL_EVENT_MOUSE_MOTION || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
                                        e.type == SDL_EVENT_MOUSE_BUTTON_UP)) {
                int gx, gy;
                const float wx = e.type == SDL_EVENT_MOUSE_MOTION ? e.motion.x : e.button.x;
                const float wy = e.type == SDL_EVENT_MOUSE_MOTION ? e.motion.y : e.button.y;
                if (screen.toGame(wx * density, wy * density, gx, gy)) {
                    const bool left = e.type != SDL_EVENT_MOUSE_MOTION && e.button.button == SDL_BUTTON_LEFT;
                    if (inSpecies) {
                        if (e.type == SDL_EVENT_MOUSE_MOTION) species.mouseMove(gx, gy);
                        else if (left && e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) species.mouseDown(gx, gy);
                        else if (left) {
                            const auto a = species.mouseUp(gx, gy);
                            if (a == SpeciesScreen::Action::Back) backToMenu();  // FUN_00488840 → screen 1
                            else if (a == SpeciesScreen::Action::Accept && species.selected() >= 0) {  // FUN_00488720
                                newGame.species = species.selected();
                                sound.play(37100);  // "Species selected"
                                openSetup();
                            }
                        }
                    } else if (inSetup) {
                        if (e.type == SDL_EVENT_MOUSE_MOTION) setup.mouseMove(gx, gy);
                        else if (left && e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) setup.mouseDown(gx, gy);
                        else if (left) {
                            const auto a = setup.mouseUp(gx, gy);
                            if (a == GameSetupScreen::Action::Back) { leaveSetup(); openSpecies(); }  // screen 8
                            else if (a == GameSetupScreen::Action::Start)
                                std::fprintf(stderr, "START: species %d, name '%s', stars %d, opponents %d, difficulty %d, fleet %d, flag %d\n",
                                             newGame.species, newGame.empireName.c_str(), newGame.stars, newGame.opponents,
                                             newGame.difficulty, newGame.fleet, newGame.flag);
                        }
                    } else if (inSubScreen) {
                        if (e.type == SDL_EVENT_MOUSE_MOTION) subScreen.setHover(subScreen.buttonAt(gx, gy));
                    } else if (e.type == SDL_EVENT_MOUSE_MOTION) menu.mouseMove(gx, gy);
                    else if (left && e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) menu.mouseDown(gx, gy);
                    else if (left) act = menu.mouseUp(gx, gy);
                }
            }
            switch (act) {
                case MainMenu::Action::Exit: running = false; break;
                case MainMenu::Action::ReplayIntro: playMovies({"PAX2"}); break;
                case MainMenu::Action::Credits: playMovies({"Pax2Credits"}); break;
                case MainMenu::Action::NewGame: openSpecies(); break;  // screen 8, FUN_004882e0
                case MainMenu::Action::LoadGame:
                case MainMenu::Action::Multiplayer:
                    std::fprintf(stderr, "not implemented yet\n");
                    break;
                case MainMenu::Action::None: break;
            }
        }
        if (playingMovie && movie.finished()) nextMovie();
        sound.update();

        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        if (playingMovie) {
            movie.render(screen.gameRect());
        } else if (showBrowser) {
            browser.draw(screen);
            screen.present();
            const float ts = std::max(1.0f, std::round(density * 1.5f));
            DrawText(renderer, 8 * density, 8 * density, browser.status(screen), ts);
            if (music.currentTrack())
                DrawText(renderer, 8 * density, 8 * density + 14 * ts, "music: CD track " + std::to_string(music.currentTrack()), ts);
            int oh = 0;
            SDL_GetCurrentRenderOutputSize(renderer, nullptr, &oh);
            DrawText(renderer, 8 * density, oh - 16 * ts,
                     "F1 menu  <-/-> image (shift x50)  up/dn archive  P palette  A auto  F filter  M music", ts);
        } else {
            ViewScreen& vs = inSpecies ? species.view() : inSetup ? setup.view() : inSubScreen ? subScreen : menu.view();
            if (inSpecies && opt.shot.empty()) species.update(SDL_GetTicks());
            if (inSetup) setup.update(SDL_GetTicks());
            vs.draw(screen, SDL_GetTicks());
            screen.present();
            if (debugOverlay) {
                const float ts = std::max(1.0f, std::round(density));
                vs.drawDebug(renderer, screen, ts);
                DrawText(renderer, 8 * density, 8 * density,
                         "VIEW " + std::to_string(vs.view().id) + " \"" + vs.view().name + "\"  (D: hide outlines)", ts * 1.5f);
            }
        }
        if (!opt.shot.empty()) {
            const bool ok = SaveScreenshot(renderer, opt.shot);
            std::printf("%s %s\n", ok ? "saved" : "failed to save", opt.shot.c_str());
            break;
        }
        SDL_RenderPresent(renderer);
    }

    movie.stop();
    music.stop();
    sound.shutdown();
    screen.shutdown();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
