#pragma once
#include "DriveTypes.h"

namespace td::boulevard {
// Only the upper street alongside the Galleria. The road continues below
// other buildings and there is also a lower deck at the same coordinates.
constexpr float start = 29.f, end = 229.f;
constexpr float west = 115.5f, east = 163.f;
constexpr int sections = 5;
// Centrelines of the sidewalk furniture. All dimensions in metres.
constexpr std::array<V,6> bins{{
    {122.80f,49.254f},{122.80f,218.345f},
    {151.08f,49.254f},{151.08f,91.526f},{151.08f,176.072f},{151.08f,218.345f}
}};
constexpr std::array<V,2> directories{{{122.8f,151.78f},{151.08f,190.86f}}};
constexpr V cycleRack{150.94f,162.18f};
// Keep the original plantings on the far side of the junctions. Each new
// bed replaces the two old flower clumps 2.2 metres from its tree.
inline bool replacedShrub(V p) {
    return (std::abs(p.x-122.80f)<.06f||std::abs(p.x-151.08f)<.06f)
        &&p.y>38.f&&p.y<229.f&&std::abs(p.z-10.56f)<.08f;
}
inline bool replacedPalm(V p) {
    return (std::abs(p.x-122.80f)<.06f||std::abs(p.x-151.08f)<.06f)
        &&p.y>start&&p.y<end&&std::abs(p.z-10.61f)<.04f;
}
inline float weight(V p) {
    const float along = std::min(p.y-start,end-p.y);
    const float side = std::min(p.x-west,east-p.x);
    const float deck = std::min(p.z-8.f,18.f-p.z);
    return smooth(along/15.f)*smooth(side/5.f)*smooth(deck/1.8f);
}
// Only soften the background on close views that actually frame the player.
// A free camera pointed down the road should retain the distant detail.
inline float focusDepth(const Camera& camera,V foot) {
    const V toSubject=foot+up(1.24f)-camera.eye;
    const float depth=toSubject.dot(dir(camera.yaw,camera.pitch));
    if(depth<1.15f||depth>5.35f||toSubject.len2()>sq(depth)*1.15f)return 0;
    return depth;
}
}
