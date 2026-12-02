// Converts the files of NVIDIA's "Human Head" demo (GPU Gems 3, chapter 14) into plain in-memory data that any renderer can upload:
//   geo_Skin1.nmb  ->  triangle meshes with interleaved vertices
//   *.tga          ->  RGBA8 mip chains
//   cube_*.exr     ->  a half-float RGBA cube map with a mip chain (from the OpenEXR vertical cross)
// The converter does not depend on a graphics API. Every function throws std::runtime_error when a file cannot be read.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct NvidiaVertex
{
    float Position[3];
    float Normal[3];             // zero when the shape has no normals
    float TextureCoordinate[2];  // zero when the shape has no texture coordinates
};

struct NvidiaMesh
{
    std::string Name;
    std::vector<NvidiaVertex> Vertices;
    std::vector<uint32_t> Indices;   // a triangle list; strips are expanded and degenerate triangles dropped. Relative to this mesh's vertices.
};

// One mip level of a 2D texture, or one face and mip level of a cube map.
struct NvidiaTextureLevel
{
    uint32_t Width = 0;
    uint32_t Height = 0;
    uint32_t BytesPerPixel = 0;
    std::vector<uint8_t> Bytes;   // tightly packed rows; for the 2D textures the bottom row comes first (OpenGL order)
};

struct NvidiaCubeMap
{
    uint32_t FaceSize = 0;
    uint32_t MipLevels = 0;
    std::vector<NvidiaTextureLevel> Levels;   // 16-bit float RGBA, alpha 1; face-major (+X, -X, +Y, -Y, +Z, -Z), then mip level
};

// All shapes of a .nmb geometry file.
std::vector<NvidiaMesh> LoadNvidiaGeometry(const std::string& path);

// An uncompressed 24 or 32 bit .tga with a box-filtered mip chain (RGBA8, level 0 first).
std::vector<NvidiaTextureLevel> LoadNvidiaTexture(const std::string& path);

// An OpenEXR environment map stored as a 3 x 4 vertical cross (+Y on top, -X +Z +X in the middle, -Y below, -Z last and rotated by 180 degrees).
NvidiaCubeMap LoadNvidiaEnvironment(const std::string& path);
