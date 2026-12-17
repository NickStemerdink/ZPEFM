#pragma once

struct Loadout {
    Hash restore=0;
    DWORD checked=0, attempted=0, retry=0;

    // True keeps the original game controls active during inventory changes.
    bool pending(Ped ped, Hash current, DWORD wall, DWORD stable) {
        const bool drawn=current==zpefmWeapon;
        // Check a drawn weapon immediately, even during a grab. Other weapons
        // only need a periodic check for loss, confiscation or a failed grant.
        if (!drawn && !restore && wall-checked<500) return false;
        checked=wall;
        if (WEAPON::HAS_PED_GOT_WEAPON(ped,zpefmWeapon,0,FALSE)) {
            retry=0;
            // A phone call can defer the automatic draw. The wheel, a third
            // selection or losing the item cancels this one-time correction.
            if (!restore || !current || current==restore) return false;
            if (!drawn) {
                restore=0;
                return false;
            }
            if (wall-attempted>=400) {
                WEAPON::SET_CURRENT_PED_WEAPON(ped,restore,TRUE,0,FALSE,FALSE,0);
                restore=0;
            }
            return true;
        }

        restore=0;
        // The equipped key may still be stale just after dropping the item.
        // Wait for a real selection to preserve before giving another one.
        if (drawn || !current || stable<500 || grip || attack || wall-attempted<retry) return true;
        const auto v=camera(ped);
        alignas(16) float x[4]{},y[4]{};
        if (!v.valid() || !GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(v.eye+v.aim*10.f,
            reinterpret_cast<Any>(x),reinterpret_cast<Any>(y)) ||
            std::abs(x[0]-.5f)>.04f || std::abs(y[0]-.5f)>.04f) return true;

        // giveWeapon yields for several frames. Count an unconfirmed success
        // as an attempt too, and cap the delay between retries at 30 seconds.
        const auto serial=selectionSerial;
        const bool given=giveWeapon(ped,zpefmWeapon);
        attempted=GetTickCount();
        retry=retry ? std::min<DWORD>(retry*2,30000) : 2000;
        if (given && serial==selectionSerial && !tab && !shoulder && !cancel &&
            PLAYER::PLAYER_PED_ID()==ped && focused() && onFoot(ped)) restore=current;
        logLine(given ? "ZPEFM | melee entry requested" : "ZPEFM | melee entry unavailable");
        return true;
    }
};
