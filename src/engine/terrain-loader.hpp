#pragma once
#include "actor/terrain.hpp"

#include "glm/glm.hpp"

using glm::vec3;

enum class TerrainJobState {
    FINISHED,
    WAITING,
    IN_PROGRESS
};

class TerrainJob {

    std::shared_mutex mutex;
    ActorID terrain;
    ChunkAddress address;
    TerrainJobState state = TerrainJobState::FINISHED;

    // debug info
    vec3 center;
    float size;
    Color color;
    public:
        std::atomic<std::thread::id> worker;

        // ChunkAddress getAddress() {
        //     return address;
        // }

        TerrainJobState getJobState() {
            std::shared_lock lock(mutex,std::defer_lock);
            
            if(lock.try_lock()) {
                return state;
            }
            return TerrainJobState::WAITING;
        }

        void tryDrawDebug() {
            std::shared_lock lock(mutex,std::defer_lock);
            
            if(lock.try_lock()) {
                Debug::drawCube(center,vec3(size),glm::identity<quat>(),color,0.02f);
            }
        }
        
        // sets up the job
        bool trySetJob(Terrain* terrain,ChunkAddress address) {

            std::unique_lock lock(mutex,std::defer_lock);
            
            if(lock.try_lock()) {
                if(state != TerrainJobState::FINISHED) return false;
                this->address = address;
                this->terrain = terrain->id;
                terrain->addPlaceholder(address);
                size = terrain->getChunkWorldSize(address.layer);
                center = TerrainChunk::getWorldCenter(terrain->getPosition(),address.pos,size);
                color = Color::yellow;
                state = TerrainJobState::WAITING;
                return true;
            }
            return false;
        }

        //shared_ptr is null if it failed
        std::pair<ActorID,ChunkAddress> tryGetJob() {

            
            
            std::unique_lock lock(mutex,std::defer_lock);

            
            if(lock.try_lock()) {
                if(state != TerrainJobState::WAITING) return std::pair<ActorID,ChunkAddress>(Invalid_ActorID,ChunkAddress());
                state = TerrainJobState::IN_PROGRESS;
                color = Color::blue;
                worker = std::this_thread::get_id();
                return std::pair<ActorID,ChunkAddress>(terrain,address);
            }
            return std::pair<ActorID,ChunkAddress>(Invalid_ActorID,ChunkAddress());
        }

        void finishJob() {
            std::unique_lock lock(mutex);
            color = Color::green;
            state = TerrainJobState::FINISHED;
        }
};

class TerrainLoader {

    public:
        static const int terrainJobCount = 16;
        std::array<std::atomic<int>,16> chunksLoaded;

        // ChunkAddress getJobChunk(int index) {
        //     return terrainJobs.at(index).getAddress();//terrainJobs.at(index).getJobState();
        // } 
        TerrainJobState getJobState(int index) {
            return terrainJobs.at(index).getJobState();
        } 
        std::thread::id getJobWorker(int index) {
            return terrainJobs.at(index).worker;
        } 

    private:

    std::thread mainThread;
    std::vector<ActorID> terrains;
    World* world;
    std::mutex terrainMutex;
    std::atomic<bool> stopSignal;

    

    std::vector<std::thread> workerThreads;

    
    std::array<TerrainJob,terrainJobCount> terrainJobs;
    
    std::mutex cameraPositionMutex;
    vec3 cameraPosition = {};
    

    

    void mainTask() {
        int jobIndex = 0;
        while(!stopSignal) {
            // if(getTerrainVectorSize() == 0) {
            //     std::this_thread::sleep_for(std::chrono::milliseconds(100));
            // }
            for (int i = 0; i < getTerrainVectorSize(); i++)
            {
                auto terrain = getTerrain(i);
                auto pos = getCameraPosition();
                if(terrain != nullptr) {

                    int layers = terrain->getSettings().LODlayers;

                    for (size_t j = 0; j < layers; j++)
                    {
                        auto addressOpt = terrain->getNextChunkToload(pos,j);
                        if(addressOpt == std::nullopt) { // theres no next chunk
                            continue;
                        }
                        auto address = addressOpt.value();
                        for (size_t k = 0; k < terrainJobCount; k++)
                        {
                            static_assert(terrainJobCount > 0);
                            //std::cout << "MAIN: checking job" << jobIndex << std::endl;
                            jobIndex = getNextJob(jobIndex);
                            if(terrainJobs.at(jobIndex).trySetJob(terrain,address)) {
                                //std::cout << "MAIN: setting job" << jobIndex << std::endl;
                                break;
                            };
                        }

                        // auto furthestOpt = terrain->getNextChunkToDestroy(pos,i);

                        // if(furthestOpt) {
                        //     terrain->removeChunk(furthestOpt.value());
                        // }

                    }
                    
                    
                }
            }
        }
    }

    

    void deletionIteration() {
        for (int i = 0; i < getTerrainVectorSize(); i++)
        {
            auto terrain = getTerrain(i);
            auto pos = getCameraPosition();
            if(terrain != nullptr) {

                int layers = terrain->getSettings().LODlayers;

                for (size_t i = 0; i < layers-1; i++)
                {
                    auto furthestOpt = terrain->getNextChunkToDestroy(pos,i);

                    if(furthestOpt) {
                        terrain->removeChunk(furthestOpt.value(),world);
                        chunksLoaded.at(i)--;
                    }
                }
            }
        }
    }

    // safely loops around the circular buffer 
    int getNextJob(int currentIndex) {
        currentIndex++;
        if(currentIndex >= terrainJobCount) {
            currentIndex = 0;
        }
        return currentIndex;
    }

    void workerTask() {
        ZoneScoped
        int jobIndex = 0;
        while(!stopSignal) {
            for (size_t i = 0; i < terrainJobCount; i++)
            {
                
                static_assert(terrainJobCount > 0);
                jobIndex = getNextJob(jobIndex);
                auto pair = (terrainJobs.at(jobIndex).tryGetJob());
                auto terrain = world->getActor<Terrain>(pair.first);
                if(terrain != nullptr) {
                    //std::cout << "loading chunk at" << StringHelper::toString(pair.second.pos) << " layer " << pair.second.layer << std::endl; 
                    terrain->addChunk(pair.second);
                    terrainJobs.at(jobIndex).finishJob();
                    if(pair.second.layer < chunksLoaded.size()) {
                        chunksLoaded[pair.second.layer]++;
                    }
                    //std::cout << std::this_thread::get_id() << "WORKER: done job" << jobIndex << std::endl;
                }
            }
        }
    }

    vec3 getCameraPosition() {
        std::scoped_lock lock(cameraPositionMutex);
        return cameraPosition;
    }



    ActorID getTerrainID(int index) {
        ZoneScoped
        std::scoped_lock lock(terrainMutex);
        assert(index >= 0);
        if(static_cast<int>(terrains.size()) <= index) {
            return Invalid_ActorID;
        }
        return terrains.at(index);
    }

    Terrain* getTerrain(int index) {
        return world->getActor<Terrain>(getTerrainID(index));
    }

    int getTerrainVectorSize() {
        ZoneScoped
        std::scoped_lock lock(terrainMutex);
        return static_cast<int>(terrains.size());
    }

    public:
        void addTerrain(ActorID terrain) {
            ZoneScoped
            std::scoped_lock lock(terrainMutex);
            terrains.push_back(terrain);
        }

        void start(World* world) {
            assert(world != nullptr);
            
            this->world = world;

            start();
        }

        void start() {

            if(workerThreads.size() > 0) {
                throw std::runtime_error("tried to start terrain loader when its already going!");
            }

            int allowedThreads = std::thread::hardware_concurrency();
            std::cout << allowedThreads << " threads are allowed" << std::endl;
            int allowedWorkerThreads = allowedThreads / 2;

            if(allowedWorkerThreads <= 0) {
                throw std::runtime_error("not enough threads " + std::to_string(allowedThreads));
            }

            if(allowedWorkerThreads > 8) {
                allowedWorkerThreads = 8;
            }
            //allowedWorkerThreads = 1;

            stopSignal = false;
            mainThread = std::thread(&TerrainLoader::mainTask,this);
            for (size_t i = 0; i < allowedWorkerThreads; i++)
            {
                workerThreads.push_back(std::thread(&TerrainLoader::workerTask,this));
            }
            
            //mainThread = std::thread(&TerrainLoader::mainTask,this);
        }

        void runDeletion(int iterations) {
            assert(world != nullptr);
            stop();

            for(int i = 0;i < iterations;i++) {
                deletionIteration();
            }

            start();
        }

        void setCameraPosition(vec3 position) {
            std::scoped_lock lock(cameraPositionMutex);
            cameraPosition = position;
        }

        void clear() {
            std::scoped_lock lock(terrainMutex);
            terrains.clear();
            clearJobs();
            
            
        }

        void clearJobs() {
            for (auto& job : terrainJobs)
            {
                job.finishJob();
            }
        }

        void stop() {
            stopSignal = true;
            
            mainThread.join();
            for (auto& workerThread : workerThreads)
            {
                workerThread.join();
            }
            workerThreads.clear();

            clearJobs();
        }

        void renderDebug() {
            for (int i = 0; i < TerrainLoader::terrainJobCount; i++)
            {
                terrainJobs[i].tryDrawDebug();
            }
            
        }
    
    
};