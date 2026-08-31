#define TESLA_INIT_IMPL // If you have more than one file using the tesla header, only define this in the main one
#include <tesla.hpp>    // The Tesla Header
#include "ldn.h"

// LAN Play IP-management menu, ported from LANHelper-Tesla
// (matteofo/LANHelper-Tesla). XLink Kai support (xlink.hpp) came along with
// it but its menu entry is commented out below for now.
#include "ipglobal.hpp"
#include "xlink.hpp"
#include <lanhelper.h>

enum class State {
    Uninit,
    Error,
    Loaded,
};

Service g_ldnSrv;
LdnMitmConfigService g_ldnConfig;
State g_state;
char g_version[32];

// Ported from LANHelper-Tesla's genRes -- carries a failed nifm Result across
// to GenFailureGui so it can be displayed.
Result genRes = 0;
tsl::Overlay* ovlHandle;

class EnabledToggleListItem : public tsl::elm::ToggleListItem {
public:
    EnabledToggleListItem() : ToggleListItem("Enabled", false) {
        u32 enabled;
        Result rc;

        rc = ldnMitmGetEnabled(&g_ldnConfig, &enabled);
        if (R_FAILED(rc)) {
            g_state = State::Error;
        }

        this->setState(enabled);

        this->setStateChangedListener([](bool enabled) {
            Result rc = ldnMitmSetEnabled(&g_ldnConfig, enabled);
            if (R_FAILED(rc)) {
                g_state = State::Error;
            }
        });
    }
};

class LoggingToggleListItem : public tsl::elm::ToggleListItem {
public:
    LoggingToggleListItem() : ToggleListItem("Logging", false) {
        u32 enabled;
        Result rc;

        rc = ldnMitmGetLogging(&g_ldnConfig, &enabled);
        if (R_FAILED(rc)) {
            g_state = State::Error;
        }

        this->setState(enabled);

        this->setStateChangedListener([](bool enabled) {
            Result rc = ldnMitmSetLogging(&g_ldnConfig, enabled);
            if (R_FAILED(rc)) {
                g_state = State::Error;
            }
        });
    }
};

// ---- Ported from LANHelper-Tesla's main.cpp (LAN Play IP-management screens) ----

#define CLEANUP_LABEL   "This operation will remove\nall wired and \"ghost\" (unnamed)\nnetwork connections.\n\n" \
                        "If there are any network settings\nyou'd like to save, please\ndo so now!\n\n" \
                        "To apply the changes,\nyou'll have to restart your Switch."
#define CLEANUP_DONE_LABEL  "Done. Would you like to reboot\nyour Switch now? (changes won't\nbe applied until you do.)"

class GenFailureGui : public tsl::Gui {
public:
    GenFailureGui() {}

    virtual tsl::elm::Element* createUI() override {
        auto frame = new tsl::elm::OverlayFrame("ldn_mitm", g_version);
        auto list = new tsl::elm::List();

        std::string label = "IP assign failed! Result code: " +
            std::format("0x{:x}, {}, {}", genRes, R_DESCRIPTION(genRes), R_MODULE(genRes));

        list->addItem(new tsl::elm::CategoryHeader(label), true);

        frame->setContent(list);
        return frame;
    }
};

class GenResultGui : public tsl::Gui {
public:
    GenResultGui() {}

    virtual tsl::elm::Element* createUI() override {
        int ip_int[4];
        char ip_str[15];

        genIp(ip_str, ip_int);

        auto frame = new tsl::elm::OverlayFrame("ldn_mitm", g_version);
        auto list = new tsl::elm::List();

        std::string titleLabel = "Your LAN Play IP address:";

        // Text layout from:
        // https://github.com/averne/Fizeau/blob/master/overlay/src/gui.cpp
        auto* drawer = new tsl::elm::CustomDrawer([titleLabel, ip_str](tsl::gfx::Renderer *renderer, s32 x, s32 y, s32 w, s32 h) {
            renderer->drawString(titleLabel.c_str(), false, x, y + 20, 24, renderer->a(0xffff));
            renderer->drawString(ip_str, false, x, y + 48, 26, renderer->a(0xffff));
        });

        list->addItem(drawer, 70);

        auto* doneButton = new tsl::elm::ListItem("Apply!");
        doneButton->setClickListener([ip_int](u64 keys) {
            if (keys & HidNpadButton_A) {
                Result res = setIp(ip_int);

                if (R_SUCCEEDED(res)) {
                    ovlHandle->close();
                } else {
                    genRes = res;
                    tsl::changeTo<GenFailureGui>();
                }

                return true;
            }

            return false;
        });

        list->addItem(doneButton);

        frame->setContent(list);
        return frame;
    }
};

// XLink Kai support ported alongside "Use Lan Play" but not wired into the
// menu yet -- see the commented-out entry in MainGui below. Kept here (and
// xlink.cpp/.hpp kept compiling) so it's a quick uncomment away later.
class XLinkGenResultGui : public tsl::Gui {
public:
    XLinkGenResultGui() {}

    virtual tsl::elm::Element* createUI() override {
        ipglobal::mac_addr hwaddr = ipglobal::getMacAddress();

        if (hwaddr.p1 == 0) {
            tsl::changeTo<GenFailureGui>();
        }

        std::string ipstr = xlink::getIPString(hwaddr);

        auto frame = new tsl::elm::OverlayFrame("ldn_mitm", g_version);
        auto list = new tsl::elm::List();

        std::string titleLabel = "Your XLink Kai IP address:";

        auto* drawer = new tsl::elm::CustomDrawer([titleLabel, ipstr](tsl::gfx::Renderer *renderer, s32 x, s32 y, s32 w, s32 h) {
            renderer->drawString(titleLabel.c_str(), false, x, y + 20, 24, renderer->a(0xffff));
            renderer->drawString(ipstr.c_str(), false, x, y + 48, 26, renderer->a(0xffff));
        });

        list->addItem(drawer, 70);

        auto* doneButton = new tsl::elm::ListItem("Apply!");
        doneButton->setClickListener([hwaddr](u64 keys) {
            if (keys & HidNpadButton_A) {
                Result res = xlink::setIPAddress(hwaddr);

                if (R_SUCCEEDED(res)) {
                    ovlHandle->close();
                } else {
                    genRes = res;
                    tsl::changeTo<GenFailureGui>();
                }

                return true;
            }

            return false;
        });

        list->addItem(doneButton);
        frame->setContent(list);
        return frame;
    }
};

class CleanupDoneGui : public tsl::Gui {
public:
    CleanupDoneGui() {}

    virtual tsl::elm::Element* createUI() override {
        auto frame = new tsl::elm::OverlayFrame("ldn_mitm", g_version);
        auto list = new tsl::elm::List();

        Result res = ipglobal::cleanup();
        if (R_FAILED(res)) {
            std::string message = std::format("Failed to clean up\nnetwork interfaces! (error code 0x{:x})", R_DESCRIPTION(res));

            auto* drawer = new tsl::elm::CustomDrawer([message](tsl::gfx::Renderer *renderer, s32 x, s32 y, s32 w, s32 h) {
                renderer->drawString(message.c_str(), false, x, y + 20, 20, renderer->a(0xffff));
            });

            list->addItem(drawer, 30);
            frame->setContent(list);

            return frame;
        }

        auto* drawer = new tsl::elm::CustomDrawer([](tsl::gfx::Renderer *renderer, s32 x, s32 y, s32 w, s32 h) {
            renderer->drawString(CLEANUP_DONE_LABEL, false, x, y + 20, 20, renderer->a(0xffff));
        });

        auto yesButton = new tsl::elm::ListItem("Reboot now");
        yesButton->setClickListener([](u64 keys) {
            if (keys & HidNpadButton_A) {
                spsmShutdown(true);
                return true;
            }

            return false;
        });

        auto noButton = new tsl::elm::ListItem("Reboot later");
        noButton->setClickListener([](u64 keys) {
            if ((keys & HidNpadButton_A) || (keys & HidNpadButton_B)) {
                ovlHandle->close();
                return true;
            }

            return false;
        });

        list->addItem(drawer, 80);
        list->addItem(yesButton);
        list->addItem(noButton);

        frame->setContent(list);
        return frame;
    }
};

class CleanupGui : public tsl::Gui {
public:
    CleanupGui() {}

    virtual tsl::elm::Element* createUI() override {
        auto frame = new tsl::elm::OverlayFrame("ldn_mitm", g_version);
        auto list = new tsl::elm::List();

        // Text layout from:
        // https://github.com/averne/Fizeau/blob/master/overlay/src/gui.cpp
        auto* drawer = new tsl::elm::CustomDrawer([](tsl::gfx::Renderer *renderer, s32 x, s32 y, s32 w, s32 h) {
            renderer->drawString("Warning!", false, x, y + 24, 30, renderer->a(0xffff));
            renderer->drawString(CLEANUP_LABEL, false, x, y + 60, 20, renderer->a(0xffff));
        });

        auto button = new tsl::elm::ListItem("Continue");
        button->setClickListener([](u64 keys) {
            if (keys & HidNpadButton_A) {
                tsl::changeTo<CleanupDoneGui>();
                return true;
            }

            return false;
        });

        list->addItem(drawer, 270);
        list->addItem(button);

        frame->setContent(list);
        return frame;
    }
};

// ---- end ported LANHelper-Tesla section ----

class MainGui : public tsl::Gui {
public:
    MainGui() { }

    virtual tsl::elm::Element* createUI() override {
        auto frame = new tsl::elm::OverlayFrame("ldn_mitm", g_version);

        auto list = new tsl::elm::List();

        if (g_state == State::Error) {
            list->addItem(new tsl::elm::ListItem("ldn_mitm is not loaded."));
        } else if (g_state == State::Uninit) {
            list->addItem(new tsl::elm::ListItem("wrong state"));
        } else {
            list->addItem(new EnabledToggleListItem());
            list->addItem(new LoggingToggleListItem());
        }

        // ---- ported from LANHelper-Tesla ----
        auto* generateButton = new tsl::elm::ListItem("Use Lan Play");
        generateButton->setClickListener([](u64 keys) {
            if (keys & HidNpadButton_A) {
                tsl::changeTo<GenResultGui>();
                return true;
            }
            return false;
        });
        list->addItem(generateButton);

        // XLink Kai support was ported alongside "Use Lan Play" (see
        // XLinkGenResultGui/xlink.cpp above) but is disabled for now --
        // uncomment to re-enable it.
        // auto* generateXLinkButton = new tsl::elm::ListItem("Use XLink Kai");
        // generateXLinkButton->setClickListener([](u64 keys) {
        //     if (keys & HidNpadButton_A) {
        //         tsl::changeTo<XLinkGenResultGui>();
        //         return true;
        //     }
        //     return false;
        // });
        // list->addItem(generateXLinkButton);

        auto* resetButton = new tsl::elm::ListItem("Reset IP Config (DHCP + 90DNS)");
        resetButton->setClickListener([](u64 keys) {
            if (keys & HidNpadButton_A) {
                defaultIP();
                ovlHandle->close();
                return true;
            }
            return false;
        });
        list->addItem(resetButton);

        auto* cleanupButton = new tsl::elm::ListItem("Clean up networks");
        cleanupButton->setClickListener([](u64 keys) {
            if (keys & HidNpadButton_A) {
                tsl::changeTo<CleanupGui>();
                return true;
            }
            return false;
        });
        list->addItem(cleanupButton);

        frame->setContent(list);

        return frame;
    }

    // Called once every frame to update values
    virtual void update() override {

    }

    // Called once every frame to handle inputs not handled by other UI elements
    virtual bool handleInput(u64 keysDown, u64 keysHeld, const HidTouchState &touchPos, HidAnalogStickState joyStickPosLeft, HidAnalogStickState joyStickPosRight) {
        return false;
    }
};

class Overlay : public tsl::Overlay {
public:
    virtual void initServices() override {
        g_state = State::Uninit;
        // tsl::loop<Overlay>() already wraps this ENTIRE initServices() call
        // in its own tsl::hlp::doWithSmSession (see tesla.hpp) -- sm: is
        // already alive for the whole function. This used to additionally
        // wrap just the ldn:u fetch in its own nested doWithSmSession, whose
        // smExit() at the end left sm: torn down for everything below it,
        // including the nifmInitialize()/etc. calls this port added. That
        // combination is what actually crashed the console on real
        // hardware -- removed the redundant nesting entirely.
        [&] {
            Result rc;

            rc = smGetService(&g_ldnSrv, "ldn:u");
            if (R_FAILED(rc)) {
                g_state = State::Error;
                return;
            }

            rc = ldnMitmGetConfigFromService(&g_ldnSrv, &g_ldnConfig);
            if (R_FAILED(rc)) {
                g_state = State::Error;
                return;
            }

            rc = ldnMitmGetVersion(&g_ldnConfig, g_version);
            if (R_FAILED(rc)) {
                strcpy(g_version, "Error");
            }

            g_state = State::Loaded;
        }();

        // Ported from LANHelperOverlay::initServices() -- required by the
        // LAN Play IP-management screens above (ipglobal.cpp, lanhelper.h,
        // xlink.cpp). Missing this was the actual bug: every nifm/setsys/
        // setcal/spsm call in this file was running on an uninitialized
        // service session, which is what failed the IP switch and crashed
        // the console on reset.
        nifmInitialize(NifmServiceType_Admin);
        setsysInitialize();
        setcalInitialize();
        spsmInitialize();
    }
    virtual void exitServices() override {
        serviceClose(&g_ldnConfig.s);
        serviceClose(&g_ldnSrv);

        nifmExit();
        setsysExit();
        setcalExit();
        spsmExit();
    }

    virtual void onShow() override {}    // Called before overlay wants to change from invisible to visible state
    virtual void onHide() override {}    // Called before overlay wants to change from visible to invisible state

    virtual std::unique_ptr<tsl::Gui> loadInitialGui() override {
        return initially<MainGui>();  // Initial Gui to load. It's possible to pass arguments to it's constructor like this
    }
};

int main(int argc, char **argv) {
    return tsl::loop<Overlay>(argc, argv);
}
