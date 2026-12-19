#include <chrono>
#include <stdexcept>
#include <thread>
#define TRACY_ENABLE 1
#include "tracy/Tracy.hpp"
#define GLM_FORCE_DEPTH_ZERO_TO_ONE

#include "engine/game-application.hpp"
// #include "networking/net-test-app.hpp"
 #include "engine/test-app.hpp"
#include <iostream>
#include <print>

#include "soloud.h"
#include "soloud_wav.h"
#include "audio/audio-engine.hpp"

#include <thread>
//#pragma comment(linker, "/SUBSYSTEM:windows /ENTRY:mainCRTStartup")

using std::string;
int main() {

    

    // engine.loadAudioFile()

    try {

        GameApplication app;
        
        // AudioEngine engine;

        // AudioClip clip;

        // engine.loadAudioFile("assets/sounds/stepstone_1.wav",clip);

        // engine.playAudioClip(&clip);

        app.run();

    } catch (std::exception error) {
        std::cout << error.what() << std::endl;
    } catch (...) {
        std::cout << "Caught a non-std::exception object" << std::endl;
    }
}
