#pragma once
#include "tool_controls.hpp"

// The wheel has one melee position. Use its actual carried item, including
// the player's knife. A room-only grant can fill an empty position.
struct ToolSelection {
    // Melee items from the reviewed ViceHook weapon list and Kerosene
    // catalog. Do not bind a gun, throwable or an inventory-only item.
    static constexpr Hash weapons[]={
        zpefmWeapon,0x6B992EEEu,0xA17B7528u,0x29E48687u,0xA856495Au,
        0x304358EDu,0x8D6185FCu,0x98E79C22u,0x3BB4EDF6u,0xF59F9D17u,
        0x573FE73Au,0xD5B28DE0u,0x92B24A47u,0x4969611Cu,0xD39BACD9u,
        0xEC26DA4Au,0xBB98E9A9u,0x1F1A340Cu,0xED6E6008u,0x72E7B75Cu,
        0x2EDAFB4Bu,0xDC972F17u,0x2ADA4BA0u,0x25DCBACCu,0xFB1F3128u,
        0x57DF654Fu,0xCD41EFD4u,0x027DF103u,0x44B3E022u,0x3DEF9F33u,
        0xC64CC482u,0x8A545EC9u,0x6531E559u,0x535741A4u
    };
    Loadout inventory;
    Hash slot=0;
    Tool choice=Tool::gravity;
    Tool queued=Tool::none;
    DWORD queuedAt=0;
    DWORD checked=0, drawing=0, uncertain=0;
    bool ready=false, native=false, releasing=false, wheelOpen=false;
    bool previousLeft=false, previousRight=false;
    int32_t scroll=0;

    static Hash inHand(Ped ped) {
        alignas(16) Hash hash[4]{};
        const bool valid=WEAPON::GET_CURRENT_PED_WEAPON(ped,reinterpret_cast<Any>(hash),0,FALSE);
        return valid ? hash[0] : 0;
    }

    void refresh(Ped ped,DWORD wall,bool force) {
        if (!force && checked && wall-checked<750) return;
        checked=wall;
        if (slot && WEAPON::IS_PED_CARRYING_WEAPON(ped,slot)) return;
        slot=0;
        for (Hash id:weapons) {
            if (WEAPON::IS_PED_CARRYING_WEAPON(ped,id)) {
                slot=id;
                zpefm::log("ZPEFM | native melee slot %08x",slot);
                break;
            }
        }
    }

    static void capture() {
        // Vodka has separate paths for mouse messages and keyboard-backed triggers.
        blockGameInput(VH_BLOCK_MOUSE);
        blockGameKey(VK_LBUTTON);
        blockGameKey(VK_RBUTTON);
        PLAYER::DISABLE_PLAYER_FIRING(PLAYER::GET_PLAYER_INDEX(),TRUE);
        blockToolActions();
    }

    // ViceHook samples the physical buttons even when the game cannot see
    // them. Its keyboard poll also covers a missed mouse hook transition.
    static VhMouse readMouse(bool& grip,bool& fire) {
        VhMouse mouse{};
        mouse.size=sizeof(mouse);
        getMouseState(&mouse);
        grip=grip || (mouse.buttons & 2);
        fire=fire || (mouse.buttons & 1);
        return mouse;
    }

    void suspend() {
        queued=Tool::none;
        releasing=releasing || ready || drawing;
        ready=wheelOpen=false;
        drawing=uncertain=0;
        inventory.restore=0;
    }

    void protectReturn(Ped ped) const {
        // The script may resume before physics has a fresh tick. Never
        // hand the attack buttons back while the tool is still drawn.
        if (!native && !wheelOpen && slot && inHand(ped)==slot) capture();
    }

    void wheel(Ped ped,DWORD wall,Tool key,bool items,bool& grip,bool& fire) {
        readMouse(grip,fire);
        if (!wheelOpen) {
            suspend();
            wheelOpen=true;
            previousLeft=fire;
            previousRight=grip;
            refresh(ped,wall,true);
        }
        // Opening the wheel with a charged throw must not transfer the
        // trigger to the next weapon, or cycle the selected tool.
        if (releasing && (grip || fire)) capture();
        else releasing=false;
        if (!items && slot) {
            if (key!=Tool::none) choice=key;
            const bool focus=melee::showWheel(choice==Tool::cable);
            if (focus && !releasing) {
                if (grip || fire) capture();
                if (fire && !previousLeft) choice=Tool::cable;
                if (grip && !previousRight) choice=Tool::gravity;
            }
            native=false;
        }
        previousLeft=fire;
        previousRight=grip;
    }

    bool equipped(Ped ped,DWORD wall,DWORD stable,Tool key,bool& grip,bool& fire,bool& toggle) {
        const auto mouse=readMouse(grip,fire);
        const bool down=grip || fire;
        if (down) key=queued=Tool::none;
        if (wheelOpen) {
            wheelOpen=false;
            releasing=down;
        }
        if (!down) releasing=false;
        if (releasing) {
            capture();
            return false;
        }
        const Hash current=inHand(ped);
        const bool changed=current && current!=slot &&
            std::find(std::begin(weapons),std::end(weapons),current)!=std::end(weapons);
        if (!slot || current!=slot || key!=Tool::none)
            refresh(ped,wall,key!=Tool::none || changed);
        // A shortcut can arrive before an empty slot has been filled.
        // Retry only that request, never a click or an old wheel selection.
        if (key!=Tool::none || wall-queuedAt>=1800) queued=Tool::none;
        if (!slot && key!=Tool::none) {
            queued=key;
            queuedAt=wall;
        } else if (slot && queued!=Tool::none) {
            key=queued;
            queued=Tool::none;
        }
        if (key!=Tool::none) inventory.restore=0;
        if (!slot || inventory.restore) {
            const auto prior=inventory.attempted;
            if (!down && inventory.pending(ped,current,wall,stable)) {
                // A give yields. Recheck the actor, selection and carried
                // item on the next tick before using any input.
                if (prior!=inventory.attempted) checked=0;
                return false;
            }
            if (!slot) return false;
        }
        const bool same=current==slot;
        const bool armed=same && WEAPON::IS_PED_ARMED(ped,7);
        if (key==Tool::none && native) {
            if (current && !same) native=false;
            return false;
        }
        if (ready && (mouse.wheel!=scroll || (key==Tool::cable && choice==key))) {
            suspend();
            native=true;
            if (down) capture();
            logLine("ZPEFM | native controls");
            return false;
        }
        if (key!=Tool::none) {
            toggle=ready && key==Tool::gravity && choice==key;
            choice=key;
            native=false;
            if (!armed && !drawing) {
                ready=false;
                drawing=wall;
                capture();
                zpefm::log("ZPEFM | drawing melee %08x from %08x",slot,current);
                WEAPON::SET_CURRENT_PED_WEAPON(ped,slot,TRUE,0,FALSE,FALSE,0);
                return false;
            }
        }
        if (!armed) {
            // Keep the triggers blocked through a delayed draw or a transient
            // invalid weapon read. A confirmed switch belongs to the game.
            if (drawing && wall-drawing<1800) {
                capture();
                return false;
            }
            if (!ready && !same && !drawing) {
                uncertain=0;
                return false;
            }
            if (!uncertain) uncertain=wall;
            if ((ready || same) && (!current || same) && wall-uncertain<350) {
                capture();
                return false;
            }
            if (drawing || ready) {
                zpefm::log("ZPEFM | melee deselected, current %08x",current);
                suspend();
                if (down) capture();
            }
            return false;
        }
        drawing=uncertain=0;
        capture();
        if (!ready) {
            scroll=mouse.wheel;
            ready=true;
            zpefm::log("ZPEFM | armed with melee %08x",slot);
        }
        melee::chooseTool(choice);
        return true;
    }
};
