#pragma once

namespace minipaint {

enum class MouseButton { Left, Middle, Right };

// Input in our own plain types, so nothing in ui/ needs SDL.
struct Event {
    enum class Type { WindowResized, MouseDown, MouseMove, MouseUp };

    Type type;

    // WindowResized: the new window size.
    int width = 0;
    int height = 0;

    // Mouse events: the position in window pixels, and for down and up the button.
    int x = 0;
    int y = 0;
    MouseButton button = MouseButton::Left;

    static Event window_resized(int width, int height) {
        Event event{Type::WindowResized};
        event.width = width;
        event.height = height;
        return event;
    }

    static Event mouse_down(int x, int y, MouseButton button) { return mouse(Type::MouseDown, x, y, button); }
    static Event mouse_move(int x, int y) { return mouse(Type::MouseMove, x, y, MouseButton::Left); }
    static Event mouse_up(int x, int y, MouseButton button) { return mouse(Type::MouseUp, x, y, button); }

private:
    static Event mouse(Type type, int x, int y, MouseButton button) {
        Event event{type};
        event.x = x;
        event.y = y;
        event.button = button;
        return event;
    }
};

}  // namespace minipaint
