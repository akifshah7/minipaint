#include <SDL.h>

#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>

#include "core/png.h"
#include "ui/app.h"

namespace {

bool show(SDL_Window* window, minipaint::PixelBuffer& buffer) {
    // Fetched every time: SDL replaces the window surface when the window is resized.
    SDL_Surface* screen = SDL_GetWindowSurface(window);
    if (screen == nullptr) {
        return false;
    }
    SDL_Surface* image = SDL_CreateRGBSurfaceWithFormatFrom(
        buffer.pixels.data(), buffer.width, buffer.height, 32, buffer.width * 4, SDL_PIXELFORMAT_XRGB8888);
    if (image == nullptr) {
        return false;
    }
    const bool ok = SDL_BlitSurface(image, nullptr, screen, nullptr) == 0 && SDL_UpdateWindowSurface(window) == 0;
    SDL_FreeSurface(image);
    return ok;
}

bool our_button(Uint8 sdl_button, minipaint::MouseButton& button) {
    switch (sdl_button) {
    case SDL_BUTTON_LEFT:
        button = minipaint::MouseButton::Left;
        return true;
    case SDL_BUTTON_MIDDLE:
        button = minipaint::MouseButton::Middle;
        return true;
    case SDL_BUTTON_RIGHT:
        button = minipaint::MouseButton::Right;
        return true;
    default:
        return false;
    }
}

bool our_key(SDL_Keycode sdl_key, minipaint::Key& key) {
    switch (sdl_key) {
    case SDLK_DELETE:
        key = minipaint::Key::Delete;
        return true;
    case SDLK_c:
        key = minipaint::Key::C;
        return true;
    case SDLK_s:
        key = minipaint::Key::S;
        return true;
    case SDLK_v:
        key = minipaint::Key::V;
        return true;
    case SDLK_x:
        key = minipaint::Key::X;
        return true;
    case SDLK_y:
        key = minipaint::Key::Y;
        return true;
    case SDLK_z:
        key = minipaint::Key::Z;
        return true;
    default:
        return false;
    }
}

int fail(const char* what) {
    std::fprintf(stderr, "minipaint: %s: %s\n", what, SDL_GetError());
    SDL_Quit();
    return 1;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc > 2) {
        std::fprintf(stderr, "usage: minipaint [file.png]\n");
        return 2;
    }

    // The picture comes from the file named on the command line, and Ctrl+S
    // writes it back there. A file that does not exist yet is a new picture.
    // One that is there and cannot be read stops the program before any
    // window opens: a blank canvas in its place could be saved over the file
    // that could not be read.
    minipaint::App app;
    if (argc == 2) {
        const std::string path = argv[1];
        std::error_code cannot_tell;
        if (std::filesystem::exists(path, cannot_tell) || cannot_tell) {
            std::string error;
            if (!minipaint::load_png(path, app.canvas(), error)) {
                std::fprintf(stderr, "minipaint: %s\n", error.c_str());
                return 1;
            }
        }
        app.set_file(path);
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        return fail("cannot start SDL");
    }

    SDL_Window* window = SDL_CreateWindow("minipaint", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                          app.window_width(), app.window_height(), SDL_WINDOW_RESIZABLE);
    if (window == nullptr) {
        return fail("cannot open the window");
    }

    // The window system may not have given us the size we asked for.
    int width = 0;
    int height = 0;
    SDL_GetWindowSize(window, &width, &height);
    app.handle(minipaint::Event::window_resized(width, height));

    minipaint::PixelBuffer buffer;
    bool screen_is_stale = true;
    bool running = true;
    while (running) {
        if (app.needs_repaint()) {
            app.paint(buffer);
            screen_is_stale = true;
        }
        if (screen_is_stale) {
            if (!show(window, buffer)) {
                return fail("cannot draw the window");
            }
            screen_is_stale = false;
        }

        SDL_Event event;
        if (SDL_WaitEvent(&event) == 0) {
            return fail("cannot read events");
        }
        do {
            minipaint::MouseButton button;
            minipaint::Key key;
            if (event.type == SDL_QUIT) {
                running = false;
            } else if (event.type == SDL_MOUSEMOTION) {
                app.handle(minipaint::Event::mouse_move(event.motion.x, event.motion.y));
            } else if (event.type == SDL_MOUSEBUTTONDOWN && our_button(event.button.button, button)) {
                app.handle(minipaint::Event::mouse_down(event.button.x, event.button.y, button));
            } else if (event.type == SDL_MOUSEBUTTONUP && our_button(event.button.button, button)) {
                app.handle(minipaint::Event::mouse_up(event.button.x, event.button.y, button));
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 && our_key(event.key.keysym.sym, key)) {
                app.handle(minipaint::Event::key_down(key, (event.key.keysym.mod & KMOD_CTRL) != 0));
                // There is nowhere in the window to say that a save failed.
                const std::string complaint = app.take_save_error();
                if (!complaint.empty()) {
                    std::fprintf(stderr, "minipaint: %s\n", complaint.c_str());
                }
            } else if (event.type == SDL_WINDOWEVENT) {
                if (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                    app.handle(minipaint::Event::window_resized(event.window.data1, event.window.data2));
                    screen_is_stale = true;
                } else if (event.window.event == SDL_WINDOWEVENT_EXPOSED) {
                    screen_is_stale = true;
                }
            }
        } while (SDL_PollEvent(&event) != 0);
    }

    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
