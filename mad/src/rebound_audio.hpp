#pragma once
#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#include <cstring>
#include <new>
#else
#include <natives.h>
#endif

namespace zpefm::mad {

// PlaySound has one shared slot for MAD and ZPEFM. Give rebounds their
// own asynchronous outputs so a strike cannot silence a charging throw.
struct ReboundAudio {
#ifdef _WIN32
private:
    static constexpr WAVEFORMATEX format{WAVE_FORMAT_PCM,1,48000,96000,2,16,0};

    struct Clip {
        WAVEHDR header{};
        char samples[48000]; // Half a second of mono 16-bit audio.

        bool prepare(HMODULE module,HWAVEOUT output,bool hard) {
            const auto resource=FindResourceW(module,hard ? L"TWANG_HARD" : L"TWANG",L"WAVE");
            if (!resource) return false;
            const DWORD size=SizeofResource(module,resource);
            const auto loaded=LoadResource(module,resource);
            const auto* data=loaded ? static_cast<const BYTE*>(LockResource(loaded)) : nullptr;
            // render_sounds.py emits a 44-byte header without extra chunks.
            if (!data || size<=44 || size%2 || size-44>sizeof(samples) ||
                std::memcmp(data,"RIFF",4) || std::memcmp(data+8,"WAVEfmt ",8) ||
                std::memcmp(data+20,&format,16) || std::memcmp(data+36,"data",4)) return false;
            DWORD length=0;
            std::memcpy(&length,data+40,sizeof(length));
            if (length!=size-44) return false;
            std::memcpy(samples,data+44,length);
            header.lpData=samples;
            header.dwBufferLength=length;
            return waveOutPrepareHeader(output,&header,sizeof(header))==MMSYSERR_NOERROR;
        }
    };

    struct Voice {
        HWAVEOUT output{};
        Clip* clips[2]{};
        bool unavailable=false;

        bool play(HMODULE module,bool hard) {
            if (unavailable) return false;
            for (auto* clip : clips)
                if (clip && (clip->header.dwFlags&WHDR_INQUEUE)) return false;
            if (!output && waveOutOpen(&output,WAVE_MAPPER,&format,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR) {
                output=nullptr;
                unavailable=true;
                return false;
            }
            auto*& clip=clips[hard ? 1 : 0];
            if (!clip) {
                clip=new(std::nothrow) Clip;
                if (!clip || !clip->prepare(module,output,hard)) {
                    delete clip;
                    clip=nullptr;
                    unavailable=true;
                    return false;
                }
            }
            return waveOutWrite(output,&clip->header,sizeof(WAVEHDR))==MMSYSERR_NOERROR;
        }

        void stop() {
            if (output) {
                waveOutReset(output);
                for (auto* clip : clips) {
                    // The header and PCM share a heap allocation. If a
                    // broken driver retains it, never free its live buffer.
                    if (clip && waveOutUnprepareHeader(output,&clip->header,sizeof(WAVEHDR))==MMSYSERR_NOERROR)
                        delete clip;
                }
                waveOutClose(output);
            }
            *this={};
        }
    } voices[2]{};

public:
    ReboundAudio()=default;
    ReboundAudio(const ReboundAudio&)=delete;
    ReboundAudio& operator=(const ReboundAudio&)=delete;

    void play(HMODULE module,bool hard) {
        if (!module) return;
        // Drop excess impacts rather than queueing late sound effects.
        for (auto& voice : voices) if (voice.play(module,hard)) break;
    }

    // Called by ViceHook's unload handler outside the loader lock.
    void stop() { for (auto& voice : voices) voice.stop(); }
#else
    unsigned softCount=0, hardCount=0;
    void play(HMODULE,bool hard) { ++(hard ? hardCount : softCount); }
    void stop() { softCount=hardCount=0; }
#endif
};
}
