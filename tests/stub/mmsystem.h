#pragma once
enum { SND_RESOURCE=1, SND_ASYNC=2, SND_NODEFAULT=4 };
inline BOOL PlaySoundA(const char* name,HMODULE module,DWORD flags) {
    if (name) {
        assert(module==&sim::world);
        assert(flags==(SND_RESOURCE|SND_ASYNC|SND_NODEFAULT));
    } else assert(!module && !flags);
    sim::world.cue=name ? name : "";
    return TRUE;
}
