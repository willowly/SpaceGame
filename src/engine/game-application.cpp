#include "interface/actor/player-widget.hpp"
#define GLM_ENABLE_EXPERIMENTAL
#include "game-application.hpp"

void GameApplication::spawnPlayer(vec3 pos) {
    auto actorPrototype = registry.getActor("player");
    auto playerPrototype = dynamic_cast<Character*>(actorPrototype);

    if(playerPrototype != nullptr) {
        playerID = world->spawn(Character::makeInstance(playerPrototype,pos))->id;
    }

    lua["player"] = world->getActor<Character>(playerID);
}

void GameApplication::spawnPlanetScene()  {
    spawnPlayer(vec3(0,10,0));

    std::minstd_rand rnd;

    rnd.seed(1);

    
    auto terrainMaterial = registry.getMaterial(Loader::DEFAULT_TERRAIN_MATERIAL_KEY);
    auto dustSettings = registry.getPtr<TerrainSettings>("dust");
    auto moonSettings = registry.getPtr<TerrainSettings>("moon");

    if(dustSettings == nullptr) {
        return;
    }

    // for (size_t i = 0; i < 10; i++)
    // {
    //     std::uniform_real_distribution<> dist(-3000, 3000);
    //     vec3 postion = vec3(dist(rnd),dist(rnd),dist(rnd));
    //     std::cout << "spawning terrain at position " << StringHelper::toString(postion) << std::endl;
    //     auto terrain = world->spawn(Terrain::makeInstance(terrainMaterial,settings,rnd(),postion));
    //     terrainLoader.addTerrain(terrain->id);
    // }

    terrain = world->spawn(Terrain::makeInstance(terrainMaterial,*dustSettings,rnd(),vec3(0,-dustSettings->generationSettings.radius,0)));
    terrainLoader.addTerrain(terrain->id);
    // terrain = world->spawn(Terrain::makeInstance(terrainMaterial,*moonSettings,rnd(),vec3(0,5000,0)));
    // terrainLoader.addTerrain(terrain->id);
}

void GameApplication::spawnAsteroidScene()  {
    spawnPlayer(vec3(0,10,0));

    std::minstd_rand rnd;

    rnd.seed(1);

    
    auto terrainMaterial = registry.getMaterial(Loader::DEFAULT_TERRAIN_MATERIAL_KEY);
    auto asteroidSettings = registry.getPtr<TerrainSettings>("asteroid");

    if(asteroidSettings == nullptr) {
        return;
    }

    for (size_t i = 0; i < 10; i++)
    {
        std::uniform_real_distribution<> dist(-5000, 5000);
        vec3 position = vec3(dist(rnd),dist(rnd),dist(rnd));
        std::cout << "spawning terrain at position " << StringHelper::toString(position) << std::endl;
        auto terrain = world->spawn(Terrain::makeInstance(terrainMaterial,*asteroidSettings,rnd(),position));
        terrainLoader.addTerrain(terrain->id);
    }

    terrain = world->spawn(Terrain::makeInstance(terrainMaterial,*asteroidSettings,rnd(),vec3(0,-asteroidSettings->generationSettings.radius,0)));
    terrainLoader.addTerrain(terrain->id);
    // terrain = world->spawn(Terrain::makeInstance(terrainMaterial,*moonSettings,rnd(),vec3(0,5000,0)));
    // terrainLoader.addTerrain(terrain->id);
}

void GameApplication::spawnTestScene() {
    spawnPlayer(vec3(0,0,0));

    auto actorPrototype = registry.getActor<PropActor>("test_box");
    if(actorPrototype) {
        world->spawn(PropActor::makeInstance(actorPrototype,vec3(0,0,-5)));
    }
}

// void GameApplication::collectSaveFiles() {
//     saveFiles.clear();
// }

inline void my_panic(sol::optional<std::string> maybe_msg) {
	std::cerr << "Lua is in a panic state and will now abort() the application" << std::endl;
	if (maybe_msg) {
		const std::string& msg = maybe_msg.value();
		std::cerr << "\terror message: " << msg << std::endl;
	}
	// When this function exits, Lua will exhibit default behavior and abort()
}

void GameApplication::setup() {
    
    lua = sol::state(sol::c_call<decltype(&my_panic), &my_panic>);
            // Load
    lua.open_libraries(sol::lib::base, sol::lib::package);
    API::loadAPIAll(lua);
    
    // load from files and lua scripts
    loader.loadAll(registry,lua,vulkan);

    input.clearInputBuffers(); // reset mouse position;

    Debug::loadRenderResources(*vulkan);
    interface.loadRenderResources(*vulkan);

    Debug::setLogInfoEnabled(true);

    lastTime = (float)glfwGetTime();

    //vulkan->ambientLight = Color::black;

    SkyboxMaterialData skyboxMaterial;
    skyboxMaterial.top = registry.getTexture("space_up");
    skyboxMaterial.bottom = registry.getTexture("space_dn");
    skyboxMaterial.left = registry.getTexture("space_lf");
    skyboxMaterial.right = registry.getTexture("space_rt");
    skyboxMaterial.front = registry.getTexture("space_ft");
    skyboxMaterial.back = registry.getTexture("space_bk");

    skybox.loadResources(*vulkan,skyboxMaterial);
    
    // wowie
    world = std::make_unique<World>();

    lua["spawnTerrain"] = [&] (TerrainSettings settings,vec3 position) {
        auto terrainMaterial = registry.getMaterial(Loader::DEFAULT_TERRAIN_MATERIAL_KEY);
        terrain = world->spawn(Terrain::makeInstance(terrainMaterial,settings,0,position));
        TerrainLoader* loader = lua["terrainLoader"];
        if(loader != nullptr && terrain != nullptr) {
            loader->addTerrain(terrain->id);
        }
    };

    lua["spawnPlayer"] = [&](vec3 position) {
        spawnPlayer(position);
    };


    world->setAudioEngine(&audioEngine);

    world->constructionMaterial = vulkan->createMaterial<LitMaterialData,ConstructionVertex>("construction",LitMaterialData(registry.getTexture("rock")));

    assetViewer.registry = &registry;
    assetViewer.vulkan = vulkan;

}

void GameApplication::loadScenario(string scenario) {
    //spawnAsteroidScene();

    lua["world"] = world.get();

    lua["terrainLoader"] = &terrainLoader;

    auto result = lua.do_file("assets/scripts/scenarios/"+scenario+".lua");
    if(!result.valid()) {
        sol::error error = result;
        Debug::lua("exception: " + (string)error.what()); 
    }
}

void GameApplication::debugUI(float dt) {
    
    if(input.getKeyPressed(GLFW_KEY_F1)) {
        debugUIOpen = !debugUIOpen;
    }

    // do even if the debugUI isn't open :)
    DebugMenu::issuesMenu();

    if(!debugUIOpen) return;
    //imgui commands

    auto player = world->getActor<Character>(playerID);

    ImGui::Begin("Info");
        ImGui::Text("FPS: %8.1f",1.0f/dt);
        if(player != nullptr) {
            auto playerPos = player->getPosition();
            ImGui::Text("position: <%.1f,%.1f,%.1f>",playerPos.x,playerPos.y,playerPos.z);
        }
        ImGui::Text("Scroll: %8.1f",input.currentMouseScrollDelta);
        if(ImGui::CollapsingHeader("Physics System")) {
            JPH::BodyIDVector vector;
            world->physics_system.GetBodies(vector);
            for(auto body : vector) {
                auto rawUserData = world->physics_system.GetBodyInterface().GetUserData(body);
                string actorName = "unknown";
                if(rawUserData != 0) {
                    auto userData = ActorUserData::decode(rawUserData);
                    if(userData->actor != nullptr) {
                        actorName = userData->actor->name;
                    }
                }
                ImGui::Text("Body: %i Actor: %s",body,actorName.c_str());
            }
        }
        ImGui::Text("Draw Calls: %i / %i", vulkan->renderedDrawCalls, vulkan->totalDrawCalls);
    ImGui::End();

    
    ImGui::Begin("Console");
        if(ImGui::InputText("##",consoleBuffer,IM_ARRAYSIZE(consoleBuffer),ImGuiInputTextFlags_EnterReturnsTrue)) {
            Debug::lua("> " + (string)consoleBuffer);
            auto result = lua.do_string("return " + (string)consoleBuffer);
            if(result.valid()) {
                lua["print"](result);
            } else {
                auto result = lua.do_string(consoleBuffer);
                if(!result.valid()) {
                    sol::error error = result;
                    Debug::lua("exception: " + (string)error.what()); 
                }
            }

        }
        auto consoleLines = Debug::getluaConsole();
        for(int i = 1;i < 50;i++) {
            int index = static_cast<int>(consoleLines.size())-i;
            if(index < 0) break;
            auto& line = consoleLines[index];
            ImGui::Text(line.c_str());
        }
    ImGui::End();

    if(player != nullptr && world != nullptr) {
        DebugMenu::cheatsMenu(*player,*world,registry);
    }

    assetViewer.display();

    ImGui::ShowDemoWindow();
    
    if(terrain == nullptr) {
        return;
    }

    ImGui::Begin("TerrainLoader");

        int totalChunksLoaded = 0;
        for (size_t i = 0; i < terrainLoader.chunksLoaded.size(); i++)
        {
            int chunksLoaded = terrainLoader.chunksLoaded[i];
            ImGui::Text("Layer %i chunks Loaded: %i",i,chunksLoaded);
            totalChunksLoaded += chunksLoaded;
        }

        ImGui::Text("Total Chunks Loaded: %i",totalChunksLoaded);
        ImGui::Text("Chunks Loaded Per Second: %f",totalChunksLoaded/upTime);

        static int currentTerrainLayer = 0;

        ImGui::InputInt("Lowest Layer",&terrain->lowestLOD);
        ImGui::InputInt("Highest Layer",&terrain->highestLOD);

        if(glfwGetTime() - chunkInfo.time > 0.5f) {
            currentTerrainLayer++;
        }

        if(currentTerrainLayer < 0) {
            currentTerrainLayer = 0;
        }
        if(currentTerrainLayer > 5) {
            currentTerrainLayer = 5;
        }
        
        
        auto terrain = world->getActorOfType<Terrain>();

        // auto chunk = terrain->tryGetChunkAtWorldPosition(player->getPosition(),currentTerrainLayer);
        // if(chunk != nullptr) {
        //     chunkInfo.time = glfwGetTime();
        //     chunkInfo.layer = currentTerrainLayer;
        //     //chunkInfo.childrenLoaded = chunk->loadedChildCount();
        //     chunkInfo.pos = terrain->worldToChunkPos(player->getPosition(),currentTerrainLayer);
        // }
        // ImGui::Text("Info From: %fs ago",glfwGetTime() - chunkInfo.time);
        // ImGui::Text("Layer: %i",currentTerrainLayer);
        // ImGui::Text("Children Loaded:  %i",chunkInfo.childrenLoaded);
        // ImGui::Text("Pos: <%i,%i,%i>",chunkInfo.pos.x,chunkInfo.pos.y,chunkInfo.pos.z);
        // terrainLoader.renderDebug();
        for (int i = 0; i < TerrainLoader::terrainJobCount; i++)
        {
            //auto address = terrainLoader.getJobChunk(i);
            
            // float size = terrain->getChunkWorldSize(address.layer);
            // vec3 center = TerrainChunk::getWorldCenter(terrain->getPosition(),address.pos,size);
            ImGui::PushID(i);
            std::ostringstream stream;
            switch(terrainLoader.getJobState(i)) {
                case TerrainJobState::FINISHED:
                    ImGui::Text("FINISHED: %i",terrainLoader.getJobWorker(i));
                    break;
                case TerrainJobState::IN_PROGRESS:
                    stream << "IN PROGRESS:" << terrainLoader.getJobWorker(i);
                    ImGui::Text(stream.str().c_str());
                    break;
                case TerrainJobState::WAITING:
                    ImGui::Text("WAITING:");
                    break;
            }
            ImGui::PopID();
        }
        

    ImGui::End(); 

    


}

void GameApplication::clearWorld() {
    //terrainLoader.stop();
    terrainLoader.clear();
    world->clear();
    //terrainLoader.start(world.get());
}

void GameApplication::reload() {
    
    if(world == nullptr) {
        std::cout << "world is null" << std::endl;
        return;
    }
    
    terrainLoader.stop();
    auto data = save();
    clearWorld();

    registry.clear();
    vulkan->clearBuffers();
    vulkan->clearTextures();

    assetViewer.reload();

    window->setCursorMode(CursorMode::Normal);
    
    
    vulkan->waitIdle(); // we can probably change this later, but for now its fine. just makes sure we finish using all the resources we have before they potentially get modified
    setup();
    load(data);
    terrainLoader.start(world.get());
    lua["player"] = playerID;

}

Character* GameApplication::handlePlayer(Camera& camera,DrawContext& drawContext) {
    auto player = world->getActor<Character>(playerID);

    if(player != nullptr) {
        player->alwaysRender = false;
        player->setCamera(camera,world->getInterpolationTime());
        player->processInput(input);
        

        vec3 playerPosition = player->getPosition();

        if(abs(playerPosition.x) > maxPlayerDistance || abs(playerPosition.y) > maxPlayerDistance || abs(playerPosition.z) > maxPlayerDistance) {
            world->moveOrigin(playerPosition);
            player->handleCamera(world.get());
            player->updateLastCameraPosition();
        }
    }

    //HotKeys
        if(input.getKeyPressed(GLFW_KEY_F4)) {
            if(player != nullptr) {
                player->creativeMode = !player->creativeMode;
            }
        }

    return player;
}

float GameApplication::handleTimeAndGetDt() {
    float dt = (float)glfwGetTime() - lastTime;
    lastTime = glfwGetTime();
    upTime += dt;
    frametimes[currentFrameTimeIndex] = dt;
    currentFrameTimeIndex++;
    if(currentFrameTimeIndex >= 60) {
        currentFrameTimeIndex = 0;
    }
    return dt;
}

Camera& GameApplication::handleCamera(float dt) {
    ivec2 frameSize = window->getFrameBufferSize();

    auto& camera = world->getCamera();

    camera.setAspect(frameSize.x,frameSize.y);

    camera.rotate(vec3(0,dt*-10,0));

    return camera;
}

void GameApplication::handleTerrainLoader(Camera& camera,float dt) {
    static float chunkDeleteTimer = 0;

    chunkDeleteTimer += dt;
    
    if(chunkDeleteTimer > 1) {
        chunkDeleteTimer -= 1;
        //terrainLoader.runDeletion(10);
    }

    terrainLoader.setCameraPosition(camera.position);
}

// save and load 
// if(input.getKeyPressed(GLFW_KEY_F6)) {
//     std::cout << "saving" << std::endl;
//     SaveHelper::save(save(),"save.dat");
// }


void GameApplication::loadFile(string path) {
    auto dataOpt = SaveHelper::load<data_GameSave>(path);
    if(dataOpt) {
        playerID = Invalid_ActorID;
        DataLoaderImpl dataLoader(registry);
        terrainLoader.stop();
        terrainLoader.clear();
        load(dataOpt.value());
        terrainLoader.start(world.get());
    }
}

void GameApplication::loopPlaying() {
    if(input.getKeyPressed(GLFW_KEY_ESCAPE)) {
        pause();
    }
}

void GameApplication::loopPaused() {
    if(input.getKeyPressed(GLFW_KEY_ESCAPE)) {
        play();
    }
    if(ImGui::Begin("Paused")) {
        if(ImGui::Button("Resume")) {
            play();
        }

        ImGui::InputText("File",saveFileBuffer,1024);

        if(ImGui::Button("Save")) {
            SaveHelper::save(save(),"saves/"+ (string)saveFileBuffer + ".dat");
        }

        if(ImGui::Button("Return to Title")) {
            exitToTitleScreen();
        }

        ImGui::End();
    }
}

void GameApplication::exitToTitleScreen() {
    terrainLoader.stop();
    SaveHelper::save(save(),"saves/autosave_0.dat");
    clearWorld();
    state = State::Menu;
    terrainLoader.start();
}

void GameApplication::updateScenarioList() {
    scenarios.clear();
    string path = "assets/scripts/scenarios";
    if(!std::filesystem::exists(path)) {
        return;
    }
    for (auto file : std::filesystem::directory_iterator(path))
    {
        scenarios.push_back(file.path().stem().string());
    }
}

void GameApplication::loopTitlescreen() {

    if(ImGui::Begin("Super Space Miner 2000")) {
        if(ImGui::Button("New World")) {

            ImGui::OpenPopup("New World");
            updateScenarioList();

        }

        if(ImGui::BeginPopup("New World")) {
            
            for(auto file : scenarios) {
                if(ImGui::Selectable(file.c_str())) {
                    clearWorld();
                    loadScenario(file);
                    play();
                }
            }
            ImGui::EndPopup();
        }

        if(ImGui::Button("Load")) {
            saveFiles = SaveHelper::getFiles();
            ImGui::OpenPopup("Load");
        }

        if(ImGui::BeginPopup("Load")) {
            
            for(auto file : saveFiles) {
                if(ImGui::Selectable(file.c_str())) {
                    loadFile(file);
                    strcpy(saveFileBuffer,file.c_str());
                    play();
                }
            }
            ImGui::EndPopup();
        }

        ImGui::End();
    }
}

void GameApplication::loop() {


    if(world == nullptr) {
        std::cout << "world is null" << std::endl;
        return;
    }

    // just for showing the framerate
    float averageTime = 0;
    for (size_t i = 0; i < 60; i++)
    {
        averageTime += frametimes[i];
    }
    averageTime /= 60.0f;


    ZoneScoped;

    vulkan->imguiNewFrame();


    // Hotkeys
        if(input.getKeyPressed(GLFW_KEY_F5)) { // work in progress
            reload();
        }


        
    // Get time (return time)
        float dt = handleTimeAndGetDt();

    // camera handling (return camera)
        auto& camera = handleCamera(dt);

    // Terrain Loader
        handleTerrainLoader(camera,dt);

    // Get UI context
        DrawContext drawContext(interface,*vulkan,input);
        Rect screenRect = Rect(drawContext.getScreenSize());

    //Handle Player
        auto player = handlePlayer(camera,drawContext);
    
    // Handle world
        if(state != State::Paused) {
            world->frame(vulkan,dt);
        } else {
            world->frame(vulkan,0);
        }
        skybox.addRenderables(*vulkan,camera); // draw before UI

    // Draw playerUI
        if(player != nullptr) {
            if(state == State::Paused) {
                window->setCursorMode(CursorMode::Normal);
                drawContext.disableClicks();
            } else if(player->inMenu) 
            {
                window->setCursorMode(CursorMode::Normal);
            }
            else 
            {
                window->setCursorMode(CursorMode::Locked);
                drawContext.disableClicks();
            } 
            if(player->widget != nullptr) player->widget->draw(drawContext,*world,*player);
        }

        drawContext.enableClicks();

    //Menus
        switch(state) {
            case State::Menu:
                loopTitlescreen();
                break;
            case State::Paused:
                loopPaused();
                break;
            case State::Playing:
                loopPlaying();
                break;  
        }

    // Misc
        vulkan->mainLight.direction = glm::quat(glm::radians(vec3(0,1 * dt,0))) * vulkan->mainLight.direction;

        Debug::addRenderables(*vulkan);

        debugUI(dt);
    
    // Render stuff
        vulkan->render(camera);
        vulkan->clearObjects();



    // End Frame Cleanup

        Debug::clearDebugShapes();

        input.clearInputBuffers();

    FrameMark;
    

}

data_GameSave GameApplication::save() {

    data_GameSave data;
    data.world = world->save();
    data.playerID = playerID;

    return data;

}

void GameApplication::load(data_GameSave data) {

    DataLoaderImpl dataLoader(registry,&terrainLoader);
    world->load(data.world,dataLoader);
    playerID = data.playerID;
    lua["player"] = playerID;

}