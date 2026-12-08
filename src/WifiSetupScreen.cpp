#include "WifiSetupScreen.h"

#include <algorithm>
#include <cstring>

namespace {
constexpr unsigned networksPerPage = 4;
constexpr auto background = lgfx::color565(5, 13, 23);
constexpr auto keyBackground = lgfx::color565(23, 42, 57);
constexpr auto fieldBackground = lgfx::color565(12, 34, 48);
constexpr auto accent = lgfx::color565(122, 238, 221);
constexpr auto secondary = lgfx::color565(153, 174, 191);
constexpr auto errorColor = lgfx::color565(255, 147, 120);
constexpr auto buttonColor = lgfx::color565(255, 205, 90);

struct Area {
    int x;
    int y;
    int width;
    int height;

    bool contains(int pointX, int pointY) const {
        return pointX >= x && pointX < x + width && pointY >= y && pointY < y + height;
    }
};

constexpr Area manualButton{-160, 102, 156, 52};
constexpr Area scanButton{4, 102, 156, 52};
constexpr Area previousButton{-96, 64, 64, 31};
constexpr Area nextPageButton{32, 64, 64, 31};
constexpr Area field{-171, -124, 342, 46};
constexpr Area revealButton{105, -124, 66, 46};
constexpr Area caseButton{-168, 83, 54, 41};
constexpr Area numberButton{-110, 83, 54, 41};
constexpr Area symbolButton{-52, 83, 54, 41};
constexpr Area spaceButton{6, 83, 102, 41};
constexpr Area deleteButton{112, 83, 56, 41};
constexpr Area backButton{-129, 142, 122, 44};
// Use the surrounding blank space while keeping clear of the keys and Next.
constexpr Area backHitArea{backButton.x - 10, backButton.y - 12,
                           backButton.width + 20, backButton.height + 22};
constexpr Area forwardButton{7, 142, 122, 44};

Area networkRow(unsigned row) {
    return {-165, -117 + static_cast<int>(row) * 44, 330, 40};
}

template <typename Fn>
void eachKey(unsigned keyboard, Fn fn) {
    static const char* const rows[][3] = {
        {"qwertyuiop", "asdfghjkl", "zxcvbnm"},
        {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"},
        {"1234567890", "-_@#$%&*+=", "!?.,:/()"},
        {"~`^|\\[]{}", "\"'<>;", ""},
    };
    for (int row = 0; row < 3; ++row) {
        const char* keys = rows[keyboard][row];
        const int count = std::strlen(keys);
        for (int column = 0; column < count; ++column) {
            fn(Area{column * 37 - count * 37 / 2, -62 + row * 47, 34, 43}, keys[column]);
        }
    }
}

struct WifiScreen {
    lgfx::LGFX_Device& display;
    int centerX;
    int centerY;

    void label(const char* text, int offsetX, int offsetY, float size, uint16_t color) const {
        display.setTextDatum(middle_center);
        display.setTextSize(size);
        display.setTextColor(color);
        display.drawString(text, centerX + offsetX, centerY + offsetY);
    }

    void button(Area area, const char* text, bool primary = false, float size = 2) const {
        display.fillRoundRect(centerX + area.x, centerY + area.y, area.width, area.height, 6,
                              primary ? accent : keyBackground);
        label(text, area.x + area.width / 2, area.y + area.height / 2, size,
              primary ? background : TFT_WHITE);
    }

    void networkName(Area area, const char* name, uint16_t color = TFT_WHITE,
                     const lgfx::IFont* font = &lgfx::fonts::efontJA_16, bool showEnd = false) const {
        constexpr int padding = 8;
        const int clipWidth = area.width - 2 * padding;
        display.setClipRect(centerX + area.x + padding, centerY + area.y, clipWidth, area.height);
        display.setTextDatum(middle_left);
        display.setTextSize(1);
        display.setTextColor(color);
        if (showEnd) {
            while (*name && display.textWidth(name, font) > clipWidth - 1) {
                do {
                    ++name;
                } while ((static_cast<unsigned char>(*name) & 0xc0) == 0x80);
            }
        }
        display.drawString(name, centerX + area.x + padding + 1, centerY + area.y + area.height / 2, font);
        display.clearClipRect();
    }
};

void eraseCharacter(char* text) {
    auto size = std::strlen(text);
    if (size > 0) {
        --size;
        while (size > 0 && (static_cast<unsigned char>(text[size]) & 0xc0) == 0x80) {
            --size;
        }
        text[size] = '\0';
    }
}
}  // namespace

void WifiSetupScreen::open() {
    close();
    scan();
}

void WifiSetupScreen::close() {
    std::memset(ssid_, 0, sizeof(ssid_));
    std::memset(password_, 0, sizeof(password_));
    page_ = Page::networks;
    keyboard_ = Keyboard::letters;
    networks_ = {};
    networkPage_ = 0;
    requestId_ = 0;
    revealPassword_ = false;
    touchDown_ = false;
    error_ = nullptr;
    dirty_ = true;
}

void WifiSetupScreen::scan() {
    networks_ = {};
    networkPage_ = 0;
    requestId_ = requestWifiScan();
    if (requestId_ == 0) {
        networks_.outcome = WifiSetupOutcome::scanFailed;
    }
}

void WifiSetupScreen::tap(int x, int y) {
    if (page_ == Page::networks) {
        if (manualButton.contains(x, y)) {
            page_ = Page::ssid;
            keyboard_ = Keyboard::letters;
        } else if (scanButton.contains(x, y) && requestId_ == 0) {
            scan();
        } else if (previousButton.contains(x, y) && networkPage_ > 0) {
            --networkPage_;
        } else if (nextPageButton.contains(x, y) &&
                   (networkPage_ + 1) * networksPerPage < networks_.networkCount) {
            ++networkPage_;
        } else {
            for (unsigned row = 0; row < networksPerPage; ++row) {
                const unsigned index = networkPage_ * networksPerPage + row;
                if (index < networks_.networkCount && networkRow(row).contains(x, y)) {
                    std::strcpy(ssid_, networks_.ssids[index]);
                    std::memset(password_, 0, sizeof(password_));
                    page_ = Page::password;
                    keyboard_ = Keyboard::letters;
                    revealPassword_ = false;
                    error_ = nullptr;
                    break;
                }
            }
        }
        return;
    }
    if (page_ != Page::ssid && page_ != Page::password) {
        return;
    }

    const bool isPassword = page_ == Page::password;
    char* value = isPassword ? password_ : ssid_;
    const auto capacity = isPassword ? sizeof(password_) : sizeof(ssid_);
    const auto append = [&](char key) {
        const auto length = std::strlen(value);
        if (length + 1 < capacity) {
            value[length] = key;
            value[length + 1] = '\0';
            if (!isPassword) {
                std::memset(password_, 0, sizeof(password_));
            }
            error_ = nullptr;
        } else {
            error_ = "Input is full";
        }
    };

    if (backHitArea.contains(x, y)) {
        page_ = isPassword ? Page::ssid : Page::networks;
        keyboard_ = Keyboard::letters;
        error_ = nullptr;
        revealPassword_ = false;
        if (!isPassword && requestId_ == 0 && networks_.networkCount == 0) {
            scan();
        }
    } else if (forwardButton.contains(x, y)) {
        if (!isPassword) {
            if (ssid_[0] == '\0') {
                error_ = "Enter an SSID";
                return;
            }
            page_ = Page::password;
            keyboard_ = Keyboard::letters;
            error_ = nullptr;
            revealPassword_ = false;
        } else {
            requestId_ = requestWifiConnection(ssid_, password_);
            if (requestId_ != 0) {
                page_ = Page::connecting;
                revealPassword_ = false;
                error_ = nullptr;
            } else {
                error_ = "Use 8-63 characters or 64 hex digits";
            }
        }
    } else if (isPassword && revealButton.contains(x, y)) {
        revealPassword_ = !revealPassword_;
    } else if (caseButton.contains(x, y)) {
        keyboard_ = keyboard_ == Keyboard::letters ? Keyboard::uppercase : Keyboard::letters;
    } else if (numberButton.contains(x, y)) {
        keyboard_ = Keyboard::numbers;
    } else if (symbolButton.contains(x, y)) {
        keyboard_ = Keyboard::symbols;
    } else if (spaceButton.contains(x, y)) {
        append(' ');
    } else if (deleteButton.contains(x, y)) {
        eraseCharacter(value);
        if (!isPassword) {
            std::memset(password_, 0, sizeof(password_));
        }
        error_ = nullptr;
    } else {
        eachKey(static_cast<unsigned>(keyboard_), [&](Area key, char letter) {
            if (key.contains(x, y)) {
                append(letter);
            }
        });
    }
}

void WifiSetupScreen::update(lgfx::LGFX_Device& display, unsigned contacts, bool pressed, int x, int y,
                             uint32_t now) {
    WifiSetupResult result{};
    if (readWifiSetupResult(requestId_, result)) {
        requestId_ = 0;
        if (result.outcome == WifiSetupOutcome::networks || result.outcome == WifiSetupOutcome::scanFailed) {
            networks_ = result;
        } else if (result.outcome == WifiSetupOutcome::connected) {
            page_ = Page::connected;
            connectedAt_ = now;
            std::memset(password_, 0, sizeof(password_));
        } else {
            page_ = Page::password;
            error_ = result.outcome == WifiSetupOutcome::saveFailed ? "Could not save Wi-Fi settings"
                                                                    : "Could not connect. Check password";
        }
        dirty_ = true;
    }
    if (pressed && !touchDown_ && contacts == 1) {
        keepWifiSetupOpen();
        tap(x - display.width() / 2, y - display.height() / 2);
        dirty_ = true;
    }
    touchDown_ = pressed;
    if (page_ == Page::connected && now - connectedAt_ >= 1200) {
        dismissWifiSetup();
        return;
    }
    if (dirty_) {
        draw(display);
        dirty_ = false;
    }
}

void WifiSetupScreen::draw(lgfx::LGFX_Device& display) const {
    const WifiScreen screen{display, display.width() / 2, display.height() / 2};
    display.startWrite();
    display.fillScreen(background);

    if (page_ == Page::networks) {
        screen.label("Wi-Fi Setup", 0, -169, 3, accent);
        if (requestId_ != 0) {
            screen.label("Searching for networks...", 0, -30, 2, secondary);
        } else if (networks_.networkCount == 0) {
            const char* message = networks_.outcome == WifiSetupOutcome::scanFailed ? "Scan failed"
                                                                                   : "No networks found";
            screen.label(message, 0, -30, 2, secondary);
        } else {
            for (unsigned row = 0; row < networksPerPage; ++row) {
                const auto index = networkPage_ * networksPerPage + row;
                if (index < networks_.networkCount) {
                    const auto area = networkRow(row);
                    screen.button(area, "");
                    screen.networkName(area, networks_.ssids[index], TFT_WHITE, &lgfx::fonts::efontJA_24);
                }
            }
            if (networkPage_ > 0) {
                screen.button(previousButton, "<");
            }
            if ((networkPage_ + 1) * networksPerPage < networks_.networkCount) {
                screen.button(nextPageButton, ">");
            }
        }
        screen.button(manualButton, "Enter SSID");
        screen.button(scanButton, "Scan again", requestId_ == 0);
        screen.label("Yellow button: Back", 0, 179, 1, buttonColor);
    } else if (page_ == Page::connecting || page_ == Page::connected) {
        screen.label("Wi-Fi Setup", 0, -134, 3, accent);
        screen.label(page_ == Page::connected ? "Connected" : "Connecting...", 0, -35, 3, accent);
        screen.networkName({-162, 3, 324, 36}, ssid_);
        screen.label("Yellow button: Back", 0, 114, 1, buttonColor);
    } else {
        const bool isPassword = page_ == Page::password;
        screen.label(isPassword ? "Password" : "Enter SSID", 0, -172, 3, accent);
        if (isPassword) {
            screen.networkName({-158, -151, 316, 24}, ssid_, secondary);
        }
        display.fillRoundRect(screen.centerX + field.x, screen.centerY + field.y,
                              field.width, field.height, 6, fieldBackground);

        char masked[wifiPasswordCapacity]{};
        const char* value = isPassword ? password_ : ssid_;
        if (isPassword && !revealPassword_) {
            std::memset(masked, '*', std::strlen(password_));
            value = masked;
        }
        const int textWidth = isPassword ? revealButton.x - field.x : field.width;
        if (*value) {
            screen.networkName({field.x, field.y, textWidth, field.height}, value,
                               TFT_WHITE, &lgfx::fonts::efontJA_24, true);
        } else {
            screen.label(isPassword ? "Blank for open Wi-Fi" : "Network name",
                         isPassword ? -45 : 0, -101, 2, secondary);
        }
        if (isPassword) {
            screen.button(revealButton, revealPassword_ ? "Hide" : "Show");
        }

        eachKey(static_cast<unsigned>(keyboard_), [&](Area key, char letter) {
            const char text[] = {letter, '\0'};
            screen.button(key, text, false, 2.5f);
        });
        screen.button(caseButton, keyboard_ == Keyboard::uppercase ? "abc" : "ABC");
        screen.button(numberButton, "123");
        screen.button(symbolButton, "#+=");
        screen.button(spaceButton, "Space");
        screen.button(deleteButton, "Del");
        if (error_) {
            screen.label(error_, 0, 132, 1, errorColor);
        }
        screen.button(backButton, "Back", false, 2.5f);
        screen.button(forwardButton, isPassword ? "Connect" : "Next", true, 2.5f);
    }

    display.display(0, 0, display.width(), display.height());
    display.endWrite();
    display.waitDisplay();
}
