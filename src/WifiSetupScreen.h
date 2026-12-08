#pragma once

#include <M5GFX.h>

#include "ObservationFeed.h"

class WifiSetupScreen {
public:
    void open();
    void close();
    void update(lgfx::LGFX_Device& display, unsigned contacts, bool pressed, int x, int y, uint32_t now);

private:
    enum class Page { networks, ssid, password, connecting, connected };
    enum class Keyboard { letters, uppercase, numbers, symbols };

    void scan();
    void tap(int x, int y);
    void draw(lgfx::LGFX_Device& display) const;

    Page page_ = Page::networks;
    Keyboard keyboard_ = Keyboard::letters;
    WifiSetupResult networks_{};
    char ssid_[wifiSsidCapacity]{};
    char password_[wifiPasswordCapacity]{};
    const char* error_ = nullptr;
    uint32_t requestId_ = 0;
    uint32_t connectedAt_ = 0;
    unsigned networkPage_ = 0;
    bool revealPassword_ = false;
    bool touchDown_ = false;
    bool dirty_ = true;
};
