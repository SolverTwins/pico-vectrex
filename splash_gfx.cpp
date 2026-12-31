// What the graphical menu says of this program (the splash screen is shown by
// the builds that do not start from pico-bootLoader)
#include "menu_gfx.h"
#if FRENS_GFX_MENU
#include "repo_code.h"
#include "meta_code.h"
extern "C" {
#include "core/machine.h"
}

void splashPage(MenuGfx::Splash &page)
{
    static const MenuGfx::Credit credits[] = {
        {"Based on", "MAME, vecx"},
        {"Emulator", "@SolverTwins"},
        {"Menu system & SD card", "@frenskefrens"},
        {"HDMI driver", "@shuichi_takano"},
        {"NES/WII controllers", "@PaintYourDragon"},
        {nullptr, "@adafruit"},
    };
    page.title = hc_name;
    page.subtitle = "Classic consoles for RP2350";
    page.credits = credits;
    page.creditCount = sizeof(credits) / sizeof(credits[0]);
    page.link = "github.com/SolverTwins/pico-bootLoader-extra";
    page.metadata = &metaCode;
    page.repo = &repoCode;
}
#endif
