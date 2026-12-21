#pragma once
#include "DriveTypes.h"
namespace td::maryah {
// Capture positions in UE metres, in atlas order. Street-level captures are
// outside the glazing. Higher anchors avoid stretching over the roofline.
inline constexpr std::array<V,16> probes{{
    {-106,99,4.38f}, {-50,0,5.64f}, {36,-47.5f,12.64f}, {51,44,12.62f},
    {145,1,12.5f}, {189,1,12.53f}, {80,-374,4.39f}, {302,-86,12.16f},
    {-186,-4,45.2f}, {52,-1,70}, {141,-106,54.8f}, {138,-804,8},
    {136,482,12.3f}, {137,689,52}, {-42,203,12.42f}, {138,112,12.58f}
}};
}
