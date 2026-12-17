// Pax Imperia: Eminent Domain — native macOS port (work in progress).
//
// Flow, as in the original (FUN_0045da60): Mix_LOGOS → Pax2 intro → main menu (screen 1).
// F12 toggles the developer asset browser.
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
#include "ui/DesignerScreen.h"
#include "ui/BridgeScreen.h"
#include "ui/SectorScreen.h"
#include "core/Settings.h"
#include "game/Universe.h"
#include "game/Game.h"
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
    int stringsDump = -1;  // --strings LIST: print a STR# list and exit
    int viewDump = -1;     // --view-dump ID: print the pane tree and exit
    std::vector<int> newGame;  // --newgame SEED STARS OPPONENTS DIFFICULTY SPECIES: print the new game and exit
    int viewPalette = 0;
    bool debug = false;
    bool soundCheck = false;
    bool speciesDump = false;
    int galaxySeed = -1, galaxyStars = 20, previewSeed = -1;
    int simMs = 0;         // --sim-ms N: advance animations N ms before a --shot
    int mouseX = -1, mouseY = -1;
    int clickX = -1, clickY = -1;  // --click X Y: with --newgame … --shot, a click at the start (640×480)  // --mouse X Y: with --newgame … --shot, the mouse position (640×480)
    std::string select;    // --select star|fleet: with --newgame … --shot, select the home star or first fleet
    int gameScreen = 11;   // --screen N: with --newgame … --shot, the screen to render (11 bridge, 12 sector)
    bool custom = false;   // --custom: species screen starts in custom mode (tests)
    int tube = -1;         // --tube N: hover species tube N at sim time 2000 ms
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
        else if (a == "--strings") o.stringsDump = std::atoi(next().c_str());
        else if (a == "--view-dump") o.viewDump = std::atoi(next().c_str());
        else if (a == "--newgame") for (int k = 0; k < 5; ++k) o.newGame.push_back(std::atoi(next().c_str()));
        else if (a == "--vpal") o.viewPalette = std::atoi(next().c_str());
        else if (a == "--debug") o.debug = true;
        else if (a == "--sound-check") {
            o.soundCheck = true;
        }
        else if (a == "--species-dump") o.speciesDump = true;
        else if (a == "--galaxy") { o.galaxySeed = std::atoi(next().c_str()); o.galaxyStars = std::atoi(next().c_str()); }
        else if (a == "--preview-dump") o.previewSeed = std::atoi(next().c_str());
        else if (a == "--sim-ms") o.simMs = std::atoi(next().c_str());
        else if (a == "--select") o.select = next();
        else if (a == "--click") { o.clickX = std::atoi(next().c_str()); o.clickY = std::atoi(next().c_str()); }
        else if (a == "--mouse") { o.mouseX = std::atoi(next().c_str()); o.mouseY = std::atoi(next().c_str()); }
        else if (a == "--screen") o.gameScreen = std::atoi(next().c_str());
        else if (a == "--tube") o.tube = std::atoi(next().c_str());
        else if (a == "--custom") o.custom = true;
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

void DumpPanes(const std::vector<Pane>& panes, int depth) {
    for (const Pane& p : panes) {
        std::printf("%*s%5d id %6u  (%3d,%3d %3dx%3d)%s%s ", depth * 2, "", p.cls, p.id, p.rect.x, p.rect.y, p.rect.w,
                    p.rect.h, p.visible ? "" : " hidden", p.enabled ? "" : " disabled");
        if (p.button) std::printf(" img %u str %u/%u font %u snd %u", p.button->image, p.button->strList, p.button->strIndex, p.button->font, p.button->sound);
        else if (p.sprite) std::printf(" frames %u+%u fps %u loop %u", p.sprite->firstImage, p.sprite->frames, p.sprite->fps, p.sprite->loop);
        else if (p.caption) std::printf(" str %u/%u font %u col %u", p.caption->strList, p.caption->strIndex, p.caption->font, p.caption->color);
        else if (p.picture) std::printf(" img %u", p.picture->image);
        else { for (uint8_t b : p.data) std::printf(" %02x", b); }
        std::printf("\n");
        DumpPanes(p.children, depth + 1);
    }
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

    if (opt.stringsDump >= 0) {
        const uint32_t list = uint32_t(opt.stringsDump);
        for (size_t i = 0; i < assets.strings().count(list); ++i)
            std::printf("%u/%zu \"%s\"\n", list, i, assets.strings().get(list, uint32_t(i)).c_str());
        return 0;
    }

    if (opt.viewDump >= 0) {
        std::string verr;
        auto v = LoadView(assets.viewData(), uint32_t(opt.viewDump), &verr);
        if (!v) { std::fprintf(stderr, "%s\n", verr.c_str()); return 1; }
        std::printf("view %u \"%s\" bg %u (%d,%d %dx%d)\n", v->id, v->name.c_str(), v->background, v->rect.x, v->rect.y, v->rect.w, v->rect.h);
        DumpPanes(v->panes, 1);
        return 0;
    }
    if (!opt.newGame.empty() && opt.shot.empty()) {
        NewGameSettings ng;
        ng.seed = uint32_t(opt.newGame[0]);
        ng.stars = opt.newGame[1];
        ng.opponents = opt.newGame[2];
        ng.difficulty = opt.newGame[3];
        ng.design = assets.species()[size_t(opt.newGame[4])];
        Rng& rng = GameRng();
        std::vector<uint32_t> trace;
        if (std::getenv("PAX_RNG_TRACE")) rng.trace = &trace;
        const Game g = Game::New(ng, assets.species(), assets.strings(), rng);
        int contacts = 0;
        for (const auto& row : g.relation) for (int r : row) contacts += r == 1;
        std::printf("selected star %d planet %d contacts %d player first contacts %zu\n", g.selectedStar, g.selected.kind == Selection::Kind::Planet ? g.selected.index : -1,
                    contacts, g.pendingFirstContacts.size());
        for (const Empire& e : g.empires) {
            const Planet& p = g.universe.stars[size_t(e.homeStar)].planets[size_t(e.homePlanet)];
            std::printf("empire %d %s flag %d fleet %d temp %d tol %d home star %d slot %d pt %d atm %d val %.1f img %u  %s (%s)\n",
                        e.index, e.human ? "human" : "ai   ", e.flag, e.fleetStyle, e.species.temperature, e.species.tolerance,
                        e.homeStar, p.slot, p.temperature, p.atmosphere, p.value208, p.image, e.name.c_str(), e.species.name.c_str());
            for (const Fleet& f : e.fleets)
                std::printf("    fleet ships %zu angle %.1f speed %+.4f\n", f.ships.size(), f.angle, f.angularSpeed);
            for (auto o = e.officers.rbegin(); o != e.officers.rend(); ++o)
                std::printf("    officer role %d star %d img %d r %g %g %g %g\n", o->role, o->star, o->image, o->rating[0], o->rating[1],
                            o->rating[2], o->rating[3]);
        }
        std::printf("rng universe %u state at homes %u, calls after universe %u final state %u\n", g.rngCallsUniverse, g.rngStateAfterUniverse, g.rngCallsAfterUniverse, rng.state());
        if (rng.trace) { for (uint32_t n : trace) std::printf("%u ", n); std::printf("\n"); }
        return 0;
    }
    if (opt.previewSeed >= 0) {
        for (const auto& p : Universe::Preview(uint32_t(opt.previewSeed), GameRng())) std::printf("%d %d %d\n", p.pos.x, p.pos.y, p.type);
        return 0;
    }
    if (opt.galaxySeed >= 0 && opt.shot.empty()) {
        const Universe u = Universe::Generate(uint32_t(opt.galaxySeed), opt.galaxyStars, assets.strings(), GameRng());
        for (const Star& st : u.stars) {
            std::printf("star %2d %-10s type %d at (%3d,%3d)  gates:", st.index, st.name.c_str(), st.type, st.pos.x, st.pos.y);
            for (const Gate& g : st.gates) std::printf(" ->%d(%.0f)", g.toStar, g.angle);
            std::printf("\n");
            for (const Planet& p : st.planets)
                std::printf("    %-14s slot %d r %3d temp %4d class %d atm %d f204 %d moons %d val %.0f img %u angle %.1f speed %+.3f\n",
                            p.name.c_str(), p.slot, p.orbitRadius, p.temperature, p.planetClass, p.atmosphere, p.field204,
                            p.moons, p.value208, p.image, p.angle, p.angularSpeed);
        }
        return 0;
    }
    if (opt.speciesDump) {
        for (const auto& sp : assets.species()) {
            std::printf("%-11s pic %2d temp %3d tol %d cost %2d  atm", sp.name.c_str(), sp.portrait, sp.temperature, sp.tolerance, sp.cost());
            for (bool b : sp.atmosphere) std::printf(" %d", b);
            std::printf("  phys");
            for (bool b : sp.physical) std::printf(" %d", b);
            std::printf("  cult");
            for (bool b : sp.cultural) std::printf(" %d", b);
            std::printf("  char");
            for (int v : sp.characteristics) std::printf(" %+d", v);
            std::printf("  res");
            for (int v : sp.research) std::printf(" %+d", v);
            std::printf("\n");
        }
        return 0;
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
    DesignerScreen designer;
    Game game;
    BridgeScreen bridge;
    bool inBridge = false;
    SectorScreen sector;
    bool inSector = false;
    bool inDesigner = false;
    const std::string specDataPath = opt.dataDir + "/SpecData";
    auto openSpecies = [&] {  // screen 8; FUN_00488530 → FUN_00485620(3)
        if (!species.init(assets, opt.shot.empty() ? &sound : nullptr, specDataPath)) { std::fprintf(stderr, "failed to load species window\n"); return; }
        inSpecies = true;
        inDesigner = false;
        SDL_StopTextInput(window);
        if (opt.shot.empty()) music.playTrack(3);
    };
    auto openSetup = [&] {  // screen 10; FUN_00441da0
        if (!setup.init(assets, opt.shot.empty() ? &sound : nullptr, settings, newGame)) { std::fprintf(stderr, "failed to load game setup\n"); return; }
        if (inSpecies) species.leave();
        inSpecies = false;
        inDesigner = false;
        inSetup = true;
        SDL_StartTextInput(window);
    };
    auto leaveSetup = [&] {
        if (!inSetup) return;
        setup.leave();
        inSetup = false;
        SDL_StopTextInput(window);
    };
    auto openDesigner = [&](const SpeciesDesign& templ, int editing) {  // screen 9; FUN_00486970
        if (!designer.init(assets, opt.shot.empty() ? &sound : nullptr, templ, editing)) { std::fprintf(stderr, "failed to load designer\n"); return; }
        if (inSpecies) species.leave();
        inSpecies = false;
        inDesigner = true;
        SDL_StartTextInput(window);
    };
    auto backToMenu = [&] {
        if (inSpecies) species.leave();
        leaveSetup();
        if (inBridge) bridge.leave();
        if (inSector) sector.leave();
        inSpecies = inSubScreen = inDesigner = inBridge = inSector = false;
        SDL_StopTextInput(window);
        if (opt.shot.empty()) music.playTrack(2);
    };
    // Screen 11, the bridge (FUN_00449c80): music track 14 (FUN_0044a0a0 → FUN_00485620(0xe)).
    auto leaveGameScreens = [&] {
        if (inBridge) bridge.leave();
        if (inSector) sector.leave();
        inBridge = inSector = false;
    };
    auto openBridge = [&] {
        leaveGameScreens();
        if (!bridge.init(assets, opt.shot.empty() ? &sound : nullptr, game)) { std::fprintf(stderr, "failed to load the bridge\n"); return; }
        inBridge = true;
        SDL_StopTextInput(window);
        if (opt.shot.empty() && music.currentTrack() != 14) music.playTrack(14);
    };
    // Screen 12, the Sector Display (FUN_0049a760): music track 14 (FUN_0049ab70).
    auto openSector = [&] {
        leaveGameScreens();
        if (!sector.init(assets, opt.shot.empty() ? &sound : nullptr, game)) { std::fprintf(stderr, "failed to load the sector display\n"); return; }
        inSector = true;
        SDL_StopTextInput(window);
        if (opt.shot.empty() && music.currentTrack() != 14) music.playTrack(14);
    };
    // FUN_0045e720 for the in-game screens; the ones not ported yet only report.
    auto openGameScreen = [&](int screenId) {
        static const char* names[] = {"Sector Display", "Research", "Planetary Surface", "Ship Design",
                                      "Domestic Policy", "Fleet Command", "Foreign Affairs", "Game Options"};
        if (screenId == 11) openBridge();
        else if (screenId == 12) openSector();
        else if (screenId == 19) backToMenu();  // Game Options is not ported yet: back to the main menu
        else if (screenId >= 13 && screenId <= 18)
            std::fprintf(stderr, "screen %d (%s) is not ported yet\n", screenId, names[screenId - 12]);
    };
    if (!opt.newGame.empty() && !opt.shot.empty()) {  // --newgame ... --shot: render the bridge of a new game
        newGame.seed = uint32_t(opt.newGame[0]);
        newGame.stars = opt.newGame[1];
        newGame.opponents = opt.newGame[2];
        newGame.difficulty = opt.newGame[3];
        newGame.design = assets.species()[size_t(opt.newGame[4])];
        game = Game::New(newGame, assets.species(), assets.strings(), GameRng());
        if (opt.select == "star") game.selected = {Selection::Kind::Star, game.selectedStar};
        else if (opt.select == "fleet") game.selected = {Selection::Kind::Fleet, 0, game.player};
        openGameScreen(opt.gameScreen);
        for (int t = 0; t <= opt.simMs; t += 16) {
            if (inBridge) bridge.update(uint64_t(t));
            if (inSector) sector.update(uint64_t(t));
            if (opt.clickX >= 0 && t == 0 && inSector) {
                sector.mouseDown(opt.clickX, opt.clickY, 1);
                sector.mouseUp(opt.clickX, opt.clickY);
            }
            if (opt.mouseX >= 0 && t == 0) {
                if (inBridge) bridge.mouseMove(opt.mouseX, opt.mouseY);
                if (inSector) sector.mouseMove(opt.mouseX, opt.mouseY);
            }
        }
    }
    if (opt.view == 11000) openSpecies();
    else if (opt.view == 10000) openSetup();
    else if (opt.view == 11300) openDesigner(assets.species().empty() ? SpeciesDesign{} : assets.species()[0], -1);
    else if (opt.view >= 0) openView(uint32_t(opt.view), opt.viewPalette);
    if (inSpecies)
        for (int t = 0; t <= opt.simMs; t += 16) {
            if (t == 2000 && opt.tube >= 0) species.hoverTube(opt.tube);
            if (t == 0 && opt.custom) species.setCustomMode(true);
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
                else if (k == SDLK_F12) showBrowser = !showBrowser;
                else if (k == SDLK_D && !showBrowser) debugOverlay = !debugOverlay;
                else if (inBridge && !showBrowser) {
                    if (const int sc = bridge.key(k)) openGameScreen(sc);
                }
                else if (inSector && !showBrowser) {
                    if (const int sc = sector.key(k)) openGameScreen(sc);
                }
                else if ((inSubScreen || inSpecies || inSetup || inDesigner) && k == SDLK_ESCAPE) backToMenu();
                else if (inSetup) setup.key(k);
                else if (inDesigner) designer.key(k);
                else if (k == SDLK_M && showBrowser) music.playTrack(music.currentTrack() >= 14 ? 2 : music.currentTrack() + 1);
                else if (showBrowser) browser.key(k, e.key.mod, screen);
                else if (!inSubScreen && !inSpecies) act = menu.key(k);
            } else if (e.type == SDL_EVENT_TEXT_INPUT && (inSetup || inDesigner)) {
                if (inSetup) setup.textInput(e.text.text);
                else designer.textInput(e.text.text);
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
                            else if (a == SpeciesScreen::Action::Design)  // FUN_00488bb0 → screen 9
                                openDesigner(species.chosen(), species.customIndex());
                            else if (a == SpeciesScreen::Action::Accept) {  // FUN_00488720
                                newGame.species = species.customIndex() >= 0 ? -1 : species.selected();
                                newGame.design = species.chosen();
                                sound.play(37100);  // "Species selected"
                                openSetup();
                            }
                        }
                    } else if (inDesigner) {
                        if (e.type == SDL_EVENT_MOUSE_MOTION) designer.mouseMove(gx, gy);
                        else if (left && e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) designer.mouseDown(gx, gy);
                        else if (left) {
                            const auto a = designer.mouseUp(gx, gy);
                            if (a == DesignerScreen::Action::Cancel) openSpecies();  // FUN_004873f0: 0x2c25 → screen 8
                            else if (a == DesignerScreen::Action::Accept) {        // 0x2c27: save, then screen 10
                                auto list = SpeciesDesign::LoadSpecData(specDataPath);
                                const int ed = designer.editing();
                                if (ed >= 0 && ed < int(list.size())) list[ed] = designer.design();
                                else list.push_back(designer.design());
                                SpeciesDesign::SaveSpecData(specDataPath, list);
                                newGame.species = -1;
                                newGame.design = designer.design();
                                openSetup();
                            }
                        }
                    } else if (inSetup) {
                        if (e.type == SDL_EVENT_MOUSE_MOTION) setup.mouseMove(gx, gy);
                        else if (left && e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) setup.mouseDown(gx, gy);
                        else if (left) {
                            const auto a = setup.mouseUp(gx, gy);
                            if (a == GameSetupScreen::Action::Back) { leaveSetup(); openSpecies(); }  // screen 8
                            else if (a == GameSetupScreen::Action::Start) {
                                // FUN_004423f0 → FUN_0045e5c0 → FUN_0043ebf0 (empires, universe, home systems) → screen 11
                                game = Game::New(newGame, assets.species(), assets.strings(), GameRng());
                                leaveSetup();
                                openBridge();
                                std::fprintf(stderr, "START: species '%s' (%d), name '%s', stars %d, opponents %d, difficulty %d, fleet %d, flag %d\n",
                                             newGame.design.name.c_str(), newGame.species, newGame.empireName.c_str(), newGame.stars, newGame.opponents,
                                             newGame.difficulty, newGame.fleet, newGame.flag);
                            }
                        }
                    } else if (inBridge) {
                        if (e.type == SDL_EVENT_MOUSE_MOTION) bridge.mouseMove(gx, gy);
                        else if (left && e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) bridge.mouseDown(gx, gy, e.button.clicks);
                        else if (left) {
                            if (const int sc = bridge.mouseUp(gx, gy)) openGameScreen(sc);
                        }
                    } else if (inSector) {
                        if (e.type == SDL_EVENT_MOUSE_MOTION) sector.mouseMove(gx, gy);
                        else if (left && e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) sector.mouseDown(gx, gy, e.button.clicks);
                        else if (left) {
                            if (const int sc = sector.mouseUp(gx, gy)) openGameScreen(sc);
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
                     "F12 menu  <-/-> image (shift x50)  up/dn archive  P palette  A auto  F filter  M music", ts);
        } else {
            ViewScreen& vs = inSpecies ? species.view() : inSetup ? setup.view() : inDesigner ? designer.view()
                           : inBridge ? bridge.view() : inSector ? sector.view() : inSubScreen ? subScreen : menu.view();
            if (inBridge) bridge.update(opt.shot.empty() ? SDL_GetTicks() : uint64_t(opt.simMs));
            if (inSector) sector.update(opt.shot.empty() ? SDL_GetTicks() : uint64_t(opt.simMs));
            if (inDesigner) designer.update(SDL_GetTicks());
            if (inSpecies && opt.shot.empty()) species.update(SDL_GetTicks());
            if (inSetup) setup.update(SDL_GetTicks());
            vs.draw(screen, ((inBridge || inSector) && !opt.shot.empty()) ? uint64_t(opt.simMs) : SDL_GetTicks());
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
