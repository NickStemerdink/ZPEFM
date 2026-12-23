#pragma once

// Lowercase JOAAT of the input names in Kerosene 0.14.2's src/restricted.cpp.
// Suppress the game's on-foot actions each tick, including actions mapped to
// the same triggers in close combat. Keep movement, looking and the wheel live.
inline void blockToolActions() {
    constexpr Hash INPUT_ATTACK=0x07CE1E61u, INPUT_ATTACK2=0x0283C582u;
    constexpr Hash INPUT_AIM=0xF84FA74Fu, INPUT_ACCURATE_AIM=0x406ADFAEu;
    constexpr Hash INPUT_MELEE_ATTACK=0xB2F377E8u, INPUT_MELEE_BLOCK=0xB5EEEFB7u;
    constexpr Hash INPUT_MELEE_ATTACK_LIGHT=0x215BD5F2u, INPUT_MELEE_ATTACK_HEAVY=0x72C288E6u;
    constexpr Hash INPUT_MELEE_GRAPPLE=0x2277FAE9u, INPUT_MELEE_GRAPPLE_ATTACK=0xADEAF48Cu;
    constexpr Hash INPUT_MELEE_COUNTER=0xEF3A81B7u, INPUT_INTERACT_HIT_CARRIABLE=0x0522B243u;
    constexpr Hash INPUT_THROW=0xA2CADE62u, INPUT_THROW_GRENADE=0x0AF99998u;
    constexpr Hash actions[]={
        INPUT_ATTACK, INPUT_ATTACK2, INPUT_AIM, INPUT_ACCURATE_AIM,
        INPUT_MELEE_ATTACK, INPUT_MELEE_BLOCK, INPUT_MELEE_ATTACK_LIGHT, INPUT_MELEE_ATTACK_HEAVY,
        INPUT_MELEE_GRAPPLE, INPUT_MELEE_GRAPPLE_ATTACK, INPUT_MELEE_COUNTER,
        INPUT_INTERACT_HIT_CARRIABLE, INPUT_THROW, INPUT_THROW_GRENADE
    };
    for (Hash action:actions) PAD::DISABLE_CONTROL_ACTION(0,action,TRUE);
}
