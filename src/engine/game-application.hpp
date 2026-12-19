 #pragma once
#define VULKAN_NO_PROTOTYPES
#include <iostream>
#include <stdexcept>
#include <cstdlib>
#include <format>
#include <set>
#include "helper/file-helper.hpp"
#include "graphics/vulkan.hpp"
#include "graphics/mesh.hpp"
#include "engine/input.hpp"
#include "helper/string-helper.hpp"
#include "helper/random.hpp"
#include "graphics/camera.hpp"
#include "graphics/skybox.hpp"
#include "world.hpp"
#include "actor/actors-all.hpp"
#include "engine/registry.hpp"
#include "engine/loader.hpp"
#include "sol/sol.hpp"
#include "interface/interface.hpp"
#include "helper/clock.hpp"
#include "terrain-loader.hpp"
#include <thread>
#include <chrono>

#include "interface/actor/player-widget.hpp"
#include "interface/block/furnace-widget.hpp"

#include "item/items-all.hpp"
#include "item/recipe.hpp"

#include "physics/jolt-layers.hpp"


#include "imgui/imgui.h"
#include "persistance/data-world.hpp"
#include "persistance/save-helper.hpp"
#include "persistance/data-loader-impl.hpp"

#include "interface/debug/cheats-menu.hpp"

#include "engine/window.hpp"

#include "api/type-info.hpp"
#include "interface/debug/asset-menu.hpp"
#include "interface/debug/issues-menu.hpp"

#include "soloud/include/soloud.h"
#include "soloud/include/soloud_wav.h"

JPH_SUPPRESS_WARNINGS

using std::string;
using std::unique_ptr, std::shared_ptr;


struct DebugChunkInfo {

    float time = {};
    ivec3 pos = {};
    int layer = {};
    int childrenLoaded = {};

};

struct data_GameSave {
    data_World world;
    ActorID playerID;
};

class GameApplication {

    public:
        GameApplication() {
            
            window = new Window("Super Space Miner 2000",1280,720);

            vulkan = new Vulkan("SpaceGame Vulkan Instance",window);

        }

        enum class State {
            Menu,
            Playing,
            Paused
        } state = State::Menu;

        ~GameApplication() {
            
            delete vulkan;
            delete window;
        }
        string name;
        uint32_t windowWidth = 1280;
        uint32_t windowHeight = 720;
        void run() {

            setup();

            //loadScene();

            terrainLoader.start(world.get());
            
            
            while (!window->shouldClose()) {
                input = window->pollInput();
                loop();

                // if(input.getKey(GLFW_KEY_ESCAPE)) {
                //     break;
                // }
            }
            
            
            terrainLoader.stop();
            vulkan->waitIdle();

        }

        
        
        private:

        std::unique_ptr<World> world = nullptr;

        Registry registry;

        Loader loader;
        
        sol::state lua;

        Window* window = nullptr;   
        
        Vulkan* vulkan;

        Input input;

        std::vector<float> frameTimes;

        ActorID playerID = Invalid_ActorID;

        Interface interface;

        Font font;

        TerrainLoader terrainLoader;

        Terrain* terrain = {};

        AudioEngine audioEngine;

        // AudioClip footStepClip;

        AudioEvent* footstepEvent; // One wave f i l 

        float upTime = 0;

        float maxPlayerDistance = 5000; //the max distance the player can move before the origin gets shifted over


        Material terrainMaterial = Material::none;
        Material terrainMaterialDebug = Material::none;

        Skybox skybox;

        std::atomic<bool> closing = false;
        std::atomic<bool> chunkLoadPaused = false;

        float frametimes[60];
        int currentFrameTimeIndex = 0;

        bool debugUIOpen = false;
        char consoleBuffer[1024] = ""; //temp


        char saveFileBuffer[1024] = ""; //temp


        // debug menu
        DebugMenu::AssetViewer assetViewer;


        DebugChunkInfo chunkInfo;

        std::vector<string> saveFiles;

        std::vector<string> scenarios;
        

        float lastTime = 0; //tells how long its been since the last update

        static void errorCallback(int error, const char* description) {
            std::cout << std::format("GLFW Error: {}\n {}",error,description) << std::endl;
        }

        static void framebufferResizeCallback(GLFWwindow* window, int width, int height) {
            auto app = reinterpret_cast<GameApplication*>(glfwGetWindowUserPointer(window));
            //app->vulkan->setFrameBufferResized();
        }

        static void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods)
        {
            auto app = reinterpret_cast<GameApplication*>(glfwGetWindowUserPointer(window));
            auto& input = app->input;
            if(action == GLFW_PRESS) {
                input.keys[key] = true;
                input.keysPressed[key] = true;
            }
            if(action == GLFW_RELEASE) {
                input.keys[key] = false;
                input.keysReleased[key] = true;
            }
        }

        static void characterCallback(GLFWwindow* window, unsigned int codepoint)
        {
            auto app = reinterpret_cast<GameApplication*>(glfwGetWindowUserPointer(window));
            auto& input = app->input;
            input.textInput += (char)codepoint;
        }



        static void mouseCallback(GLFWwindow* window, double xposIn, double yposIn)
        {
            auto app = reinterpret_cast<GameApplication*>(glfwGetWindowUserPointer(window));
            auto& input = app->input;
            #if __APPLE__
                input.currentMousePosition = vec2(xposIn,yposIn)* 2.0f; //retina bs. Doesn't actually detect retina so itll probably not work on macs that have no retina
            #else
                input.currentMousePosition = vec2(xposIn,yposIn);
            #endif
        }

        static void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods)
        {
            auto app = reinterpret_cast<GameApplication*>(glfwGetWindowUserPointer(window));
            auto& input = app->input;
            if(action == GLFW_PRESS) {
                input.mouseButtons[button] = true;
                input.mouseButtonsPressed[button] = true;
            }
            if(action == GLFW_RELEASE) {
                input.mouseButtons[button] = false;
                input.mouseButtonsReleased[button] = true;
            }
        }

        void initWindow();

        void spawnPlayer(vec3 pos = vec3(0,0,0));

        void spawnPlanetScene();

        void spawnAsteroidScene();

        void spawnTestScene();

        void clearWorld();

        void setup();

        void loadScenario(string scenario);

        void debugUI(float dt);

        void reload();

        void exitToTitleScreen();

        void loop();

        void loopPlaying();

        void loopPaused();

        void loopTitlescreen();

        void updateScenarioList();

        Character* handlePlayer(Camera& camera,DrawContext& context);

        float handleTimeAndGetDt();

        void pause() {
            state = State::Paused;
        }

        void play() {
            state = State::Playing;
        }

        void quit() {
            state = State::Menu;
        }

        Camera& handleCamera(float dt);

        void handleTerrainLoader(Camera& camera,float dt);

        void loadClip(string name,string path) {
            auto clipPtr = registry.addAny(name,AudioClip());
            clipPtr->loadFile(path);
        }

        void loadFile(string path);

        data_GameSave save();

        void load(data_GameSave data);
        
};