#pragma once
#include "type-info.hpp"
#include "audio/audio-engine.hpp"


namespace TypeInfoLoader {

    inline void loadAudio(Registry& registry) {

        TypeInfo* audioEvent = registry.addTypeInfo<AudioEvent>("audio_event");
        audioEvent->addConstProperty("volume",&AudioEvent::volume);
        audioEvent->addConstProperty("clips",&AudioEvent::clips);
        audioEvent->setFolderName("audio/events");

        TypeInfo* audioClip = registry.addTypeInfo<AudioClip>("audio_clip");
        
    }

}