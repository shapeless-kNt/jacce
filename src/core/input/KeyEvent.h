#pragma once

enum class InputMode { Navigation, TextInput };
enum class InputSource : unsigned char { Keyboard, Wheel, Trackball };

struct KeyEvent {
    char character = 0;
    bool ctrl = false;
    bool shift = false;
    bool fn = false;
    bool alt = false;
    bool opt = false;
    bool enter = false;
    bool del = false;
    bool tab = false;
    bool space = false;
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    InputSource source = InputSource::Keyboard;
    bool repeat = false;
};

static_assert(sizeof(KeyEvent) == 16, "Deck/Pager semantic input budget");
