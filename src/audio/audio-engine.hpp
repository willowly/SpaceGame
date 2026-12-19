#pragma once

#include <stdexcept>

#include "soloud.h"
#include "soloud_wav.h"

#include "helper/random.hpp"

#include <string>

#define WITH_MINIAUDIO

using std::string;

class AudioEngine;


struct AudioPlaybackSettings {
    float volume = 1;


};

class AudioClip
{

    friend AudioEngine;
    SoLoud::Wav wav;



    public:
        void loadFile(string path)
        {

            wav.load(path.c_str());

        }
        AudioClip() {};
};

struct AudioEvent {

    std::vector<AudioClip*> clips;

    float volume = 1;
    bool spatial;

};

class AudioEngine
{

    SoLoud::Soloud soloud{};

public:
    AudioEngine()
    {
        soloud.init(SoLoud::Soloud::MINIAUDIO);
    }

    ~AudioEngine() {
        soloud.deinit();
    }

    AudioEngine(AudioEngine& engine) = delete;


    void setListenerPosition(vec3 position) {
        soloud.set3dListenerPosition(position.x,position.y,position.z);
    }

    void update3D() {
        soloud.update3dAudio();
    }

    void playClip(AudioClip* clip,AudioPlaybackSettings settings = {}) {
        if(clip == nullptr) return; // sound is null, just get out of there


        soloud.play(clip->wav,settings.volume);
    }

    void playClip3D(AudioClip* clip,vec3 position,AudioPlaybackSettings settings = {}) {
        if(clip == nullptr) return; // sound is null, just get out of there
        


        soloud.play3d(clip->wav,position.x,position.y,position.z,0,0,0,settings.volume);
    }

    void playEvent(AudioEvent* event,vec3 position = {}) {

        if(event == nullptr) return;

        auto clip = Random::element<AudioClip*>(event->clips);

        AudioPlaybackSettings settings = {
                .volume = event->volume
            };

        if(event->spatial) {
            playClip3D(clip,position,settings);
        } else {
            playClip(clip,settings);
        }
    }


};