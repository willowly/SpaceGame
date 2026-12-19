#include "helper/random.hpp"
#include "helper/terrain-helper.hpp"
#include "graphics/mesh.hpp"
#include <shared_mutex>
#include <vector>
#include "glm/glm.hpp"
#include "item/item-stack.hpp"
#include "item/item.hpp"
#include "SimplexNoise.h"
#include "terrain/terrain-structs.hpp"
#include <mutex>
#include "helper/clock.hpp"

#include <map>

#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>

#include <physics/jolt-terrain-shape.hpp>
#include <physics/jolt-userdata.hpp>

#include "FastNoiseLite.h"

#include "persistance/actor/data-terrain.hpp"


#define SURFACE_LVL 0.5

struct DitherExtraPushData {
    glm::ivec4 ditherFadeDistances; // x = close fade start y = close fade end, z = far fade start, w = far fade end
};

class TerrainChunk {

    public:
        static const int LODscaleFactor = 4;

    private:

    ivec3 offset = {}; //offset in overall terrain cell-space

    std::vector<VoxelData> terrainData;
    std::vector<VoxelMeshData> voxelMeshData; // relates voxels to triangles
    MeshData<TerrainVertex> meshData;
    int meshState = -1;
    MeshBuffer meshBuffer[FRAMES_IN_FLIGHT];
    bool gpuMeshOutOfDate = false;
    bool physicsMeshOutOfDate = false;
    std::vector<TerrainType> terrainTypes;
    std::atomic<bool> meshOutOfDate;

    std::vector<glm::mat4> debris;
    Buffer debrisBuffer[FRAMES_IN_FLIGHT];
    int debrisBufferSize[FRAMES_IN_FLIGHT];

    VoxelMeshShape* physicsShape = nullptr;

    TerrainSettings* settings = {};

    unsigned int id = 0;
    int size = 15;
    float cellSize = 1.0f;

    bool isEmpty = false;

   

    unsigned int seed = 0;

    std::shared_timed_mutex mtx;
    std::atomic<bool> readyToRender = false;
    std::atomic<bool> childrenReadyToRender = false;

    JPH::Body* body = nullptr;

    bool bodyInWorld = false;

    ActorUserData physicsUserData;

    // TerrainChunk(const TerrainChunk& chunk) = delete;
    // TerrainChunk& operator=(const TerrainChunk& chunk) = delete;

    static int getPointIndexGeneric(int x,int y,int z,int size) {
        x = std::clamp(x,0,size-1);
        y = std::clamp(y,0,size-1);
        z = std::clamp(z,0,size-1);
        return x + y * size + z * size * size;
    }

    int getPointIndex(int x,int y,int z) {
        return getPointIndexGeneric(x,y,z,size+1);
    }

    float getPoint(int x,int y,int z) {

        std::shared_lock lock(mtx);
        return getPointUnsafe(x,y,z);
    }

    float getPointUnsafe(int x,int y,int z) {

        if(!isDataLoaded) {
            return 0;
        }
        if(x < 0) {
            x = 0;
        }
        if(x >= size+1) {
            x = size;
        }

        if(y < 0) {
            y = 0;
        }
        if(y >= size+1) {
            y = size;
        }

        if(z < 0) {
            z = 0;
        }
        if(z >= size+1) {
            z = size;
        }
        // if(x < 0 || x >= chunkSize) return 0;
        // if(y < 0 || y >= chunkSize) return 0;
        // if(z < 0 || z >= chunkSize) return 0;
        int index = getPointIndex(x,y,z);
        return terrainData.at(index).amount;
    }

    bool getPointInsideUnsafe(int x,int y,int z) {
        
        return getPointUnsafe(x,y,z) > SURFACE_LVL;
    }

    vec3 getCellLocalPos(ivec3 cell) {
        vec3 cellPos = (vec3)cell + vec3(0.5) + (vec3)offset;
        cellPos = cellPos*cellSize;
        return cellPos;
    }

    ivec3 localToCellPos(vec3 local) {
        local /= cellSize;
        local -= offset;
        return (ivec3)glm::floor(local);
    }

    vec3 getTerrainLocalOffset() {
        return ((vec3)offset)*cellSize;
    }

    // TerrainChunk* posX = nullptr;
    // TerrainChunk* posZ = nullptr;
    // TerrainChunk* posY = nullptr;

    //std::array<TerrainChunk*,LODscaleFactor*LODscaleFactor*LODscaleFactor> children = {};



    public:

        bool render = false; //only modified on the main thread

        std::atomic<bool> isPlaceHolder = true;
        std::atomic<bool> isDataLoaded = false;

        static TerrainChunk makePlaceHolder() {
            return TerrainChunk();
        }

        bool isReadyToRender() {
            return readyToRender;
        }

        int vertexCount() {
            return meshData.vertices.size();
        }

        // 
        bool isAvailable() {
            std::shared_lock lock(mtx,std::defer_lock);
            if(!lock.try_lock()) {
                return false;
            }
            if(cellSize == 0) {
                return true;
            }
            return false;
        }

        void enableRender() {
            render = true;
        }

        void updateLOD(vec3 terrainPosition,vec3 cameraPosition,int lODLayer,float LODDistance,float LODFadeDistance) {

            if(isPlaceHolder) return;
            if(isEmpty) return;

            std::shared_lock lock(mtx,std::defer_lock);
            if(!lock.try_lock()) {
                return;
            }

            vec3 center = getWorldCenter(terrainPosition);
            vec3 delta = cameraPosition - center;
            vec3 halfSize = vec3(size*cellSize*0.5f);

            vec3 closestPoint;
            closestPoint.x = glm::clamp(delta.x,-halfSize.x,halfSize.x);
            closestPoint.y = glm::clamp(delta.y,-halfSize.y,halfSize.y);
            closestPoint.z = glm::clamp(delta.z,-halfSize.z,halfSize.z);

            
            closestPoint += center;
            
            vec3 furthestPoint = vec3(center.x-halfSize.x*sign(delta.x),center.y-halfSize.y*sign(delta.y),center.z-halfSize.z*sign(delta.z));
            


            if(glm::distance(closestPoint,cameraPosition) > (LODDistance+LODFadeDistance) * cellSize) {
                render = false;
            } else {
                render = true;
                if(lODLayer > 0 && glm::distance(furthestPoint,cameraPosition) < (LODDistance-LODFadeDistance) * cellSize / LODscaleFactor) {
                    render = false;
                } else {
                    render = true;
                }
            }
        }

        TerrainChunk() : isPlaceHolder(true) {
        }

        // turns a placeholder into a chunk that can be generated and stuff
        void create(ivec3 offset,int chunkSize,float cellSize,unsigned int id,unsigned int seed,TerrainSettings& settings) {
            std::unique_lock lock(mtx,std::defer_lock);
            
            if(!lock.try_lock_for(std::chrono::seconds(3))) {
                throw std::runtime_error("timeout");
            }

            
            this->settings = &settings;
            

            isPlaceHolder = false;
            this->offset = offset;
            this->size = chunkSize;
            this->cellSize = cellSize;
            this->id = id;
            this->seed = seed;
        }

        unsigned int getID() {
            return id;
        }
        

        void generateData(GenerationSettings settings,int layer) {

            std::unique_lock lock(mtx);
            terrainTypes.clear();
            if(settings.stoneType != nullptr) {
                terrainTypes.push_back(*settings.stoneType);
            }
            if(settings.altStoneType != nullptr) {
                terrainTypes.push_back(*settings.altStoneType);
            }
            terrainData.resize((size+1)*(size+1)*(size+1)); // one extra layer
            voxelMeshData.resize(terrainData.size());


            Clock clock;

            FastNoiseLite heightNoise;
            heightNoise.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
            heightNoise.SetFractalType(FastNoiseLite::FractalType_FBm);
            heightNoise.SetFractalOctaves(settings.noiseOctaves);
            heightNoise.SetFractalGain(settings.noiseGain);
            heightNoise.SetFractalLacunarity(settings.noiseLacunarity);
            heightNoise.SetSeed(seed);

            FastNoiseLite variationNoise;
            variationNoise.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
            variationNoise.SetFractalType(FastNoiseLite::FractalType_FBm);
            variationNoise.SetFractalOctaves(settings.variationNoise.noiseOctaves);
            variationNoise.SetFractalGain(settings.variationNoise.noiseGain);
            variationNoise.SetFractalLacunarity(settings.variationNoise.noiseLacunarity);
            variationNoise.SetSeed(seed+1);

            //const SimplexNoise noise;

            // Gather noise data

            // int downSampleFactor = 2;

            // std::vector<float> noiseValues;
            // noiseValues.reserve(pow(size/downSampleFactor,3));

            // assert(downSampleFactor > 0);

            // for (int z = 0; z < size; z += downSampleFactor)
            // {
                
            //     //std::cout << "generating terrain " << percent << "%" << std::endl;
            //     for (int y = 0; y < size; y += downSampleFactor)
            //     {

            //         for (int x = 0; x < size; x += downSampleFactor)
            //         {
            //             vec3 samplePos = vec3(x,y,z);
            //             samplePos += offset;
            //             samplePos *= cellSize;
            //             vec3 noiseSamplePos = samplePos * settings.noiseScale;
            //             noiseValues.push_back(noise.GetNoise(noiseSamplePos.x,noiseSamplePos.y,noiseSamplePos.z));
            //         }
            //     }
            // }

            int i = 0;
            for (int z = 0; z < size+1; z++)
            {
                
                //std::cout << "generating terrain " << percent << "%" << std::endl;
                for (int y = 0; y < size+1; y++)
                {

                    for (int x = 0; x < size+1; x++)
                    {
                        
                        // ivec3 downSamplePos = ivec3(x,y,z)/downSampleFactor;
                        // int index = getPointIndexGeneric(downSamplePos.x,downSamplePos.y,downSamplePos.z,size/downSampleFactor);

                        // float noiseValue = noiseValues[index];



                        vec3 samplePos = vec3(x,y,z);
                        samplePos += offset;
                        samplePos *= cellSize;
                        vec3 noiseSamplePos = samplePos * settings.noiseScale;
                        float noiseValue = heightNoise.GetNoise(noiseSamplePos.x,noiseSamplePos.y,noiseSamplePos.z);

                        noiseSamplePos = samplePos * settings.variationNoise.scale;
                        float colorVariation = variationNoise.GetNoise(noiseSamplePos.x,noiseSamplePos.y,noiseSamplePos.z);

                        terrainData[i].color = ((colorVariation * settings.variationSharpness) + 0.5)*0.5f;

                        float distance = glm::length((vec3)samplePos);
                        terrainData[i].amount = (settings.radius-distance) + (noiseValue * settings.noiseFactor);
                        i++;
                    }
                }
            }
            

            int generatorIndex = 0;
            for (auto& ore : settings.oreSettings)
            {
                generateOreMultiChunk(ore,generatorIndex);
                generatorIndex++;
            }

            //generateCraters();
            //std::cout << "generation time:" << clock.getTime() << std::endl;
            meshOutOfDate = true;
            isDataLoaded = true;
            // generateOre(2,60,0.4,offset,chunk);
        }

        unsigned int getChunkSeed(ivec3 offset) {
            unsigned int h = seed
                   + (unsigned int)offset.x * 374761393U
                   + (unsigned int)offset.y * 668265263U
                   + (unsigned int)offset.z * 2147483647U;

            h = (h ^ (h >> 13)) * 1274126177U;
            return h ^ (h >> 16);
        }

        void generateOreMultiChunk(OreSettings ore,int generatorIndex) {
            for (int x = -1; x <= 1; x++)
            {
                for (int y = -1; y <= 1; y++)
                {
                    for (int z = -1; z <= 1; z++)
                    {
                        generateOre(ore,ivec3(x,y,z)*size,generatorIndex);
                    }
                }
            }
            
        }

        // generator index makes sure that ores from different types don't generate on top of each other
        void generateOre(OreSettings ore,ivec3 relativeOffset,int generatorIndex) {

            int id = terrainTypes.size();
            terrainTypes.push_back(*ore.type);

            std::random_device rd;
            std::mt19937 e2(rd());

            unsigned int chunkSeed = getChunkSeed(offset+relativeOffset)+generatorIndex;
            //std::cout << StringHelper::toString(offset+relativeOffset) << " seed: " << chunkSeed << std::endl;
            e2.seed(chunkSeed);
            std::uniform_real_distribution<> randomValue(0, 1);
            std::uniform_real_distribution<> randomPosition(0, size);
            std::uniform_real_distribution<> randomRadius(ore.minRadius, ore.maxRadius);

            for (size_t i = 0; i < ore.attempts; i++)
            {
                if(randomValue(e2) > ore.chance) {
                    continue;
                }
                
                vec3 position = {};
                position.x = randomPosition(e2);
                position.y = randomPosition(e2);
                position.z = randomPosition(e2);

                TerraformResults results;
                TerraformSettings settings;
                settings.changeTerrainType = true;
                settings.terrainTypeId = id;
                terraformSphereUnsafe(cellToLocalSpace(position+(vec3)relativeOffset),randomRadius(e2),0,results,settings);
            }
            
        }

        void generateCraters() {

            std::random_device rd;
            std::mt19937 e2(rd());
            std::uniform_real_distribution<> randomValue(0, 1);
            std::uniform_real_distribution<> randomPosition(0, size);
            std::uniform_real_distribution<> randomRadius(2, 3);

            for (size_t i = 0; i < 20; i++)
            {
                // if(randomValue(e2) > 0.5f) {
                //     continue;
                // }
                
                vec3 position = {};
                position.x = randomPosition(e2);
                position.y = randomPosition(e2);
                position.z = randomPosition(e2);

                TerraformResults results;
                TerraformSettings settings;
                terraformSphereUnsafe(cellToLocalSpace(position),randomRadius(e2),-5,results,settings);
            }
            
        }

        vec3 cellToLocalSpace(vec3 position) {
            return (position * cellSize) + ((vec3)offset * cellSize);
        }

        static vec3 getWorldCenter(vec3 terrainPosition,ivec3 pos,float worldSize) {
            return terrainPosition + ((vec3)pos + vec3(0.5f)) * worldSize;
        }

        vec3 getWorldCenter(vec3 terrainPosition) {
            return terrainPosition + (vec3)offset * cellSize + getWorldSize() * 0.5f;
        }

        vec3 getWorldSize() {
            return vec3(size*cellSize);
        }

        bool terraformSphere(vec3 pos,float radius,float change,TerraformResults& results,TerraformSettings settings = {}) {
            std::unique_lock lock(mtx);
            return terraformSphereUnsafe(pos,radius,change,results,settings);
        }

        //position is in terrain space
        bool terraformSphereUnsafe(vec3 pos,float radius,float change,TerraformResults& results,TerraformSettings settings = {}) {


            //std::unique_lock lock(mtx);
            
            auto posCellSpace = localToCellPos(pos);
            assert(cellSize > 0);
            auto radiusCellSpace = radius/cellSize;

            bool modified = false;
            // std::cout << radiusCellSpace << std::endl;
            // std::cout << posCellSpace.z-radiusCellSpace << std::endl;
            // std::cout << posCellSpace.z+radiusCellSpace << std::endl;
            for (int z = floor(std::max(0.0f,posCellSpace.z-radiusCellSpace)); z <= ceil(std::min((float)size,posCellSpace.z+radiusCellSpace)); z++)
            {
                for (int y = floor(std::max(0.0f,posCellSpace.y-radiusCellSpace)); y <= ceil(std::min((float)size,posCellSpace.y+radiusCellSpace)); y++)
                {
                    for (int x = floor(std::max(0.0f,posCellSpace.x-radiusCellSpace)); x <= ceil(std::min((float)size,posCellSpace.x+radiusCellSpace)); x++)
                    {
                        int i = getPointIndex(x,y,z);
                        
                        vec3 cellPos = getCellLocalPos(vec3(x,y,z));
                        float dist = glm::distance(cellPos,pos);
                        float influence = (radius-dist)/radius;
                        
                        if(influence > 0) {
                            float old = terrainData[i].amount;
                            terrainData[i].amount += change * influence;
                            terrainData[i].amount = std::min(std::max(terrainData[i].amount,0.0f),1.0f);
                            int terrainTypeID = terrainData[i].type;

                            auto terrainType = terrainTypes[terrainTypeID];
                            
                            if(old > SURFACE_LVL && terrainData[i].amount < SURFACE_LVL && Random::value() < terrainType.dropChance) {
                                results.addItem(ItemStack(terrainType.item,1));
                            }

                            if(settings.changeTerrainType) {
                                terrainData[i].type = settings.terrainTypeId;
                            }
                            meshOutOfDate = true;
                            modified = true;
                        }
                        i++;
                    }
                }
            }

            return modified;
        }

        //adds a physics body if needed. terrain pointer is stored in userdata
        void updatePhysics(World* world,Actor* parent,vec3 position) {

            std::unique_lock lock(mtx,std::defer_lock);
            
            if(!lock.try_lock()) {
                return; // we dont update physics today
            }

            if(body == nullptr) {

                if(meshData.vertices.size() == 0 || meshData.indices.size() == 0) {
                    physicsMeshOutOfDate = true;
                    return;
                }

                Physics::initalizePhysicsGlobal();

                VoxelMeshShapeSettings settings(meshData,voxelMeshData,size*cellSize);

                JPH::Shape::ShapeResult result;

                physicsShape = new VoxelMeshShape(settings,result);

                // we can do something please
                JPH::BodyCreationSettings bodySettings(physicsShape, Physics::toJoltVec(position), JPH::Quat::sIdentity(), JPH::EMotionType::Static, Layers::NON_MOVING);

                physicsUserData.actor = parent;
                physicsUserData.component = id;
                bodySettings.mUserData = ActorUserData::encode(&physicsUserData);

                if(result.HasError()) {
                    throw std::runtime_error((string)result.GetError());
                }

                body = world->physics_system.GetBodyInterface().CreateBody(bodySettings);
                world->physics_system.GetBodyInterface().AddBody(body->GetID(),JPH::EActivation::Activate);

                bodyInWorld = true;

                physicsMeshOutOfDate = false;

            } else {
                if(physicsShape != nullptr && physicsMeshOutOfDate) {
                    physicsShape->UpdateMesh(meshData,voxelMeshData); //copy over the data :3
                    physicsMeshOutOfDate = false;
                }
                if(!render) {
                    if(bodyInWorld) {
                        world->physics_system.GetBodyInterface().RemoveBody(body->GetID());
                        bodyInWorld = false;
                    }
                } else {
                    if(!bodyInWorld) {
                        world->physics_system.GetBodyInterface().AddBody(body->GetID(),JPH::EActivation::DontActivate);
                        bodyInWorld = true;
                    }
                }
             }

            
            

            
        }
        
        void destroy(World* world) {
            if(body != nullptr) {
                world->physics_system.GetBodyInterface().RemoveBody(body->GetID());
                world->physics_system.GetBodyInterface().DestroyBody(body->GetID());
            }
            isEmpty = true;
        }

        data_TerrainChunk save(ivec3 location) {
            std::shared_lock lock(mtx);
            data_TerrainChunk data;
            data.location.set(location);
            data.terrainData.reserve(terrainData.size());
            for (size_t i = 0; i < terrainData.size(); i++)
            {
                data.terrainData.push_back(terrainData[i]);
            }
            for (size_t i = 0; i < terrainTypes.size(); i++)
            {
                data.terrainTypes.push_back(terrainTypes[i].name);
            }
            return data;
        }

        void load(data_TerrainChunk data) {
            std::unique_lock lock(mtx);
            //offset = 
        }

        string getDebugInfo() {
            string r;
            r += std::format("\tchunk {}\n",id);
            r += std::format("\t\tv {}\n",meshData.vertices.size());
            r += std::format("\t\ti {}\n",meshData.indices.size());
            r += std::format("\t\to {}\n",StringHelper::toString(offset));
            return r;
        }
        

        void addDebrisRenderables(Vulkan* vulkan,vec3 chunkPosition,DitherExtraPushData push,RenderingSettings renderSettings) {
            //if(debris.size() == 0) return;
            std::shared_lock lock(mtx,std::defer_lock);

            if(lock.try_lock()) {
                if(meshState == -1) return;
                if(debrisBuffer[meshState].buffer == VK_NULL_HANDLE) return; //this shouldn't happen but whatever
                if(settings != nullptr && settings->debrisMesh != nullptr && settings->debrisMaterial != nullptr && debrisBufferSize[meshState] > 0) {
                    vulkan->addMeshInstanced<DitherExtraPushData>(settings->debrisMesh->meshBuffer,settings->debrisMaterial->material,push,renderSettings,debrisBuffer[meshState],debrisBufferSize[meshState]);
                }
            }
        }

        void updateBuffers(Vulkan* vulkan) {
            std::shared_lock lock(mtx,std::defer_lock);

            if(lock.try_lock()) {
                if(meshState == -1) {
                    if(meshData.vertices.size() == 0 || meshData.indices.size() == 0) return;
                    meshBuffer[0] = vulkan->createMeshBuffers(meshData.vertices,meshData.indices);
                    if(debris.size() > 0) debrisBuffer[0] = vulkan->createArrayBuffer(debris);
                    debrisBufferSize[0] = debris.size();
                    //meshBuffer[1] = vulkan->createMeshBuffers(meshData.vertices,meshData.indices);
                    gpuMeshOutOfDate = false;
                    meshState = 0;
                } else {
                    if(gpuMeshOutOfDate) {
                        meshState++;
                        if(meshState >= FRAMES_IN_FLIGHT) meshState = 0;
                        vulkan->updateMeshBuffer(meshBuffer[meshState],meshData.vertices,meshData.indices);
                        if(debris.size() > 0) {
                            vulkan->updateArrayBuffer(debrisBuffer[meshState],debris);
                        }
                        debrisBufferSize[meshState] = debris.size();
                        gpuMeshOutOfDate = false;
                    }
                }
                lock.unlock();
            }
        }

        DitherExtraPushData getDitherPushData(int layer,vec3 chunkPosition) {

            float LODdistance = settings->LODdistance * cellSize;
            DitherExtraPushData extraPushData;
            extraPushData.ditherFadeDistances = glm::ivec4(0,0,99999999,99999999);

            if(layer < settings->LODlayers-1) {
                extraPushData.ditherFadeDistances.z = LODdistance;
                extraPushData.ditherFadeDistances.w = LODdistance+settings->LODfadeDistance*cellSize;
            }

            if(layer > 0) {
                LODdistance /= LODscaleFactor;
                extraPushData.ditherFadeDistances.x = LODdistance;
                extraPushData.ditherFadeDistances.y = LODdistance+settings->LODfadeDistance*(cellSize/LODscaleFactor);
            }

            return extraPushData;
        }

        RenderingSettings getRenderingSettings(vec3 chunkPosition) {
            RenderingSettings settings = {};
            settings.frustumCulling = true;
            settings.boundsMin = chunkPosition;
            settings.boundsMax = settings.boundsMin + size*cellSize;

            return settings;
        }

        void addRenderables(Vulkan* vulkan,float dt,glm::mat4 matrix,int layer,Material material) {
            if(!readyToRender) return;

            if(!render) return;

            
            glm::mat chunkMatrix = matrix*glm::translate(glm::mat4(1.0f),(vec3)offset*cellSize);
            vec3 chunkPosition = chunkMatrix[3];
            
            float LODdistance = settings->LODdistance * cellSize;
            
            DitherExtraPushData extraPushData = getDitherPushData(layer,chunkPosition);
            
            auto settings = getRenderingSettings(chunkPosition);
            
            
            addDebrisRenderables(vulkan,chunkPosition,extraPushData,settings);
            
            if(meshState != -1) {
                vulkan->addMesh<DitherExtraPushData>(meshBuffer[meshState],material,extraPushData,chunkMatrix,settings);
            }
            updateBuffers(vulkan);
        }

        void drawDebug(vec3 position) {

            std::unique_lock lock(mtx,std::defer_lock);

            if(!lock.try_lock()) {
                return;
            }

            auto totalOffset = position+((vec3)offset*cellSize);
            for (size_t i = 0; i+2 < meshData.indices.size(); i += 3)
            {
                size_t indexA = meshData.indices[i];
                size_t indexB = meshData.indices[i+1];
                size_t indexC = meshData.indices[i+2];
                //std::cout << indexA << " " << shape2->terrain->vertices.size() << " " << &shape2->terrain->vertices << std::endl;
                vec3 a = meshData.vertices[indexA].pos + totalOffset;
                vec3 b = meshData.vertices[indexB].pos + totalOffset;
                vec3 c = meshData.vertices[indexC].pos + totalOffset;
                Debug::drawLine(a,b);
                Debug::drawLine(b,c);
                Debug::drawLine(c,a);
                if(i > 1000) {
                    return;
                }
            }

        }

        // force
        void generateMesh(vec3 terrainPosition,bool force = false) {


            if(terrainData.size() == 0) {
                return; // if this somehow tries to generate before its data is loaded
            }
            if(!meshOutOfDate && !force) {
                return;
            }
            
            std::unique_lock lock(mtx);
            
            float clock = (float)glfwGetTime();
            meshData.vertices.clear();
            meshData.indices.clear();
            debris.clear();


            int i = 0;
            for (int z = 0; z < size; z++)
            {
                int percent = ((float)z/size)*100;
                //std::cout << "generating mesh " << percent << "%" << std::endl;
                for (int y = 0; y < size; y++)
                {
                    
                    for (int x = 0; x < size; x++)
                    {
                        int config = 0;
                        if(getPointInsideUnsafe(x,y,z)) config |= 1;
                        if(getPointInsideUnsafe(x+1,y,z)) config |= 2;
                        if(getPointInsideUnsafe(x+1,y,z+1)) config |= 4;
                        if(getPointInsideUnsafe(x,y,z+1)) config |= 8;
                        if(getPointInsideUnsafe(x,y+1,z)) config |= 16;
                        if(getPointInsideUnsafe(x+1,y+1,z)) config |= 32;
                        if(getPointInsideUnsafe(x+1,y+1,z+1)) config |= 64;
                        if(getPointInsideUnsafe(x,y+1,z+1)) config |= 128;
                        addCellUnsafe(config,vec3(x,y,z));
                        
                        i++;
                    }
                }
            }

            
            //randomizeNormals();
            smoothNormals();

            if(meshData.vertices.size() == 0) {
                isEmpty = true;
            }

            if(!isEmpty && cellSize <= 2.0f) {
                generateDebris(terrainPosition);
            }
            
            //std::cout << "chunk ready to render " << std::endl;
            readyToRender = true;
            meshOutOfDate = false;
            if(!isEmpty) {
                gpuMeshOutOfDate = true;
                physicsMeshOutOfDate = true;
            }
        }

        void generateDebris(vec3 terrainPosition) {
            if(settings == nullptr) {
                Debug::warn("no terrain settings when generating mesh");
                return;
            }
            debris.clear();
            std::random_device rd;
            std::mt19937 e2(rd());
            std::uniform_real_distribution<> randomValue(0, 1);
            std::normal_distribution<> debrisSizeDist(settings->generationSettings.debrisSize,settings->generationSettings.debrisSizeVariance);
            
            for (size_t i = 2; i < meshData.indices.size(); i += 2)
            {
                int aIndex = meshData.indices[i-2];
                int bIndex = meshData.indices[i-1];
                int cIndex = meshData.indices[i];
                TerrainVertex& aVert = meshData.vertices[aIndex];
                TerrainVertex& bVert = meshData.vertices[bIndex];
                TerrainVertex& cVert = meshData.vertices[cIndex];
                vec3 debrisPosition = (aVert.pos + bVert.pos + cVert.pos)/3.0f;
                e2.seed(debrisPosition.x*100 + debrisPosition.y*6380 + debrisPosition.z*12361);
                if(randomValue(e2) < settings->generationSettings.debrisChance) {
                   
                    auto scale = debrisSizeDist(e2);
                    auto rotation = glm::quat(glm::radians(vec3(randomValue(e2),randomValue(e2),randomValue(e2))*360.0f));
                    debris.push_back(MathHelper::getTransformMatrix(((vec3)offset*cellSize)+terrainPosition+debrisPosition,rotation,vec3(scale)));
                }
            }
            
        }

        void generateEdges() {
            std::scoped_lock lock(mtx);

            
        }

        void randomizeNormals() {
            std::minstd_rand rnd;

            rnd.seed(seed);
            for (size_t i = 2; i < meshData.vertices.size(); i += 3)
            {
                vec3 n = vec3(rnd()/(float)rnd.max(),rnd()/(float)rnd.max(),rnd()/(float)rnd.max());
                meshData.vertices[i].normal = n;
                meshData.vertices[i-1].normal = n;
                meshData.vertices[i-2].normal = n;
            }
            
        }

        void smoothNormals() {

            //consolodate normals
            std::vector<TerrainVertex> newVertices;
            std::unordered_map<vec3,std::vector<TerrainVertex*>> vertexMap;
            for(auto& i : meshData.indices) {
                auto& vertex = meshData.vertices[i];
                if(!vertexMap.contains(vertex.pos)) {
                    vertexMap[vertex.pos] = std::vector<TerrainVertex*>();
                }
                vertexMap[vertex.pos].push_back(&vertex); //we can't resize the vector un
            }

            // smooth normals
            for (auto p : vertexMap)
            {
                auto& verticesAtPoint = p.second;
                vec3 normal = vec3(0);
                //average the normals at that point
                for(auto v : verticesAtPoint) {
                    normal += v->normal;
                }
                normal /= verticesAtPoint.size();
                // reapply the averaged normal
                for(auto v : verticesAtPoint) {
                    v->normal = normal;
                }
            }
        }

        void addCellUnsafe(int config,vec3 cellPos) {
            if(config < 0) {
                //std::cout << "out of range " << config << std::endl;
                return;
            }
            if(config > 255) {
                //std::cout << "out of range " << config << std::endl;
                return;
            }

            const int* tris = TerrainHelper::triTable[config];
            int i = 0;
            int startIndex = meshData.indices.size();
            int cellIndex = getPointIndex(cellPos.x,cellPos.y,cellPos.z);
            voxelMeshData[cellIndex].verticesStart = startIndex;
            int face[3];
            ivec4 textureIDVec = ivec4(0);

            std::minstd_rand rnd;

            rnd.seed(seed+cellIndex);
            

            while(i < 100) //break out if theres a problem lol
            {
                int edge = tris[i];
                if(edge == -1) break;
                vec3 aPos = getEdgePos(edge,0)+cellPos;
                vec3 bPos = getEdgePos(edge,1)+cellPos;
                float a = getPointUnsafe((int)aPos.x,(int)aPos.y,(int)aPos.z);
                float b = getPointUnsafe((int)bPos.x,(int)bPos.y,(int)bPos.z);
                
                
                
                float t = (SURFACE_LVL - a)/(b-a);
                t = std::min(std::max(t,0.0f),1.0f);
                if(t < 0.0001f) { //hopefully this smooshes the unfavorable degen tris
                    t = 0.0f;
                }
                if(t > 9.9999f) {
                    t = 1.0f;
                }

                
                int closestCellIndex;
                if(a > b) {
                    closestCellIndex = getPointIndex((int)aPos.x,(int)aPos.y,(int)aPos.z);
                } else {
                    closestCellIndex = getPointIndex((int)bPos.x,(int)bPos.y,(int)bPos.z);
                }
                int vertIndex = i % 3;

                TextureID texture = terrainTypes[terrainData[closestCellIndex].type].texture;

                // std::cout << vertIndex << std::endl;
                
                auto vertex = TerrainVertex((getEdgePos(edge,t) + cellPos)*cellSize);
                
                textureIDVec[vertIndex] = texture;
                vertex.oreBlend[vertIndex] = 1;
                vertex.oreBlend.w = terrainData[closestCellIndex].color;

                #ifdef TERRAIN_DEBUG_CHECKER
                    ivec3 chunkPos = offset/size;
                    textureIDVec[vertIndex] = (chunkPos.x+chunkPos.y+chunkPos.z) % 2 ? 1 : 0;
                    vertex.oreBlend[vertIndex] = 1;
                #endif
                
                meshData.vertices.push_back(vertex);
                face[vertIndex] = meshData.vertices.size()-1;
                //std::cout << (meshData.vertices.size()-1) << std::endl;
                assert(meshData.vertices.size()-1 < std::numeric_limits<uint16_t>().max());
                assert(meshData.vertices.size()-1 >= 0);
                meshData.indices.push_back(meshData.vertices.size()-1);
                if(vertIndex == 2) {

                    //remove "degenerate" triangles
                    if(isDegenerate(face)) {
                        meshData.vertices.erase(meshData.vertices.end()-3,meshData.vertices.end());
                        meshData.indices.erase(meshData.indices.end()-3,meshData.indices.end());
                    } else {
                    
                        int aIndex = face[0];
                        int bIndex = face[1];
                        int cIndex = face[2];
                        TerrainVertex& aVert = meshData.vertices[aIndex];
                        TerrainVertex& bVert = meshData.vertices[bIndex];
                        TerrainVertex& cVert = meshData.vertices[cIndex];
                        vec3 normal = MathHelper::normalFromPlanePoints(aVert.pos,bVert.pos,cVert.pos);
                        aVert.normal = normal;
                        aVert.textureID = textureIDVec;
                        bVert.normal = normal;
                        bVert.textureID = textureIDVec;
                        cVert.normal = normal;
                        cVert.textureID = textureIDVec;

                        

                        getPointIndex(cellPos.x,cellPos.y,cellPos.z);

                        
                    }
                }
                i++;
            }
            voxelMeshData[cellIndex].verticesEnd = meshData.indices.size();
            //meshData.indices.clear();
            
            
        }

        bool isDegenerate(int face[3]) {
            vec3 a = meshData.vertices[face[0]].pos;
            vec3 b = meshData.vertices[face[1]].pos;
            vec3 c = meshData.vertices[face[2]].pos;

            return glm::length2(glm::cross((b - a),(c - a))) <= 1.0e-11f;
        }

        // void connectPosX(TerrainChunk* chunk) {

        //     std::unique_lock lock(mtx);

        //     if(posX != chunk) {
        //         posX = chunk;
        //         meshOutOfDate = true;
        //         //generateMesh();
        //     }
        // }

        // void connectPosZ(TerrainChunk* chunk) {

        //     std::unique_lock lock(mtx);

        //     if(posZ != chunk) {
        //         posZ = chunk;
        //         meshOutOfDate = true;
        //         //generateMesh();
        //     }
        // }

        // void connectPosY(TerrainChunk* chunk) {

        //     std::unique_lock lock(mtx);
            
        //     if(posY != chunk) {
        //         posY = chunk;
        //         meshOutOfDate = true;
        //         //generateMesh();
        //     }
        // }

        int getChildIndex(ivec3 pos) {
            return pos.x + (pos.y * LODscaleFactor) + (pos.z * LODscaleFactor * LODscaleFactor);
        }

        // void setChild(TerrainChunk* chunk,ivec3 pos) {

        //     std::unique_lock lock(mtx);

        //     int index = getChildIndex(pos);
        //     assert(index >= 0 && index < children.size());
        //     if(children[index] != nullptr) {
        //         Debug::warn("hi");
        //     }
        //     children[index] = chunk;
        //     childrenReadyToRender = allChildrenReadyUnsafe();
        // }

        // bool allChildrenReadyUnsafe() {
        //     for (auto child : children) {
        //         if(child == nullptr) return false;
        //     }
        //     return true;
        // }

        // int loadedChildCount() {
        //     std::shared_lock lock(mtx);
        //     int count = 0;
        //     for (auto child : children) {
        //         if(child != nullptr) count++;
        //     }
        //     return count;
        // }

        vec3 getEdgePos(int index,float t) {
            switch(index) {
                case 0:
                    return vec3(t,0,0);
                case 1:
                    return vec3(1,0,t);
                case 2:
                    return vec3(t,0,1);
                case 3:
                    return vec3(0,0,t);
                case 4:
                    return vec3(t,1,0);
                case 5:
                    return vec3(1,1,t);
                case 6:
                    return vec3(t,1,1);
                case 7:
                    return vec3(0,1,t);
                case 8:
                    return vec3(0,t,0);
                case 9:
                    return vec3(1,t,0);
                case 10:
                    return vec3(1,t,1);
                case 11:
                    return vec3(0,t,1);

            }
            return vec3(0,0,0);
        }

public:
    
};