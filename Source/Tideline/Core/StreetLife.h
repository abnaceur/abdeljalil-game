#pragma once
#include "DriveGame.h"

namespace td {
struct CommuterVertex { V position,normal,color; };
static_assert(sizeof(CommuterVertex)==36);
class StreetLife {
    struct FaceVertex {V position,normal,tint;float scalp,beard;};
    struct Face {
        V eye;
        std::vector<FaceVertex> mesh;
        std::vector<std::uint16_t> corners;
    };
    struct Outfit {
        struct Vertex {V point,normal,tint;float blend;};
        std::array<V,14> joints;
        std::vector<Vertex> mesh;
        std::vector<std::array<std::uint8_t,3>> binding;
        std::vector<std::uint16_t> corners;
    };
    std::vector<Outfit> wardrobe;
    std::vector<CommuterVertex> posed;
    std::vector<Face> faces;
public:
    bool loadFaces(Reader input);
    std::vector<Pedestrian> walkers;
    std::vector<CommuterVertex> triangles;
    void gather(const DriveGame& game);
    void drawPerson(Pedestrian walker,float metres);
};
}
