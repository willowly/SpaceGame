#pragma once

struct VoxelData {
    float amount = 0;
    int type;
    float color = 0;
};

struct VoxelMeshData {
    int verticesStart = 0;
    int verticesEnd = 0;
};