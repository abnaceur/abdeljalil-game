#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// UE axes, metres, radians, seconds. Positive yaw turns to the right.
namespace td {
constexpr float pi = 3.141592654f, tau = 2.f*pi, deg = pi/180.f;
constexpr float clamp(float x,float lo,float hi) { return x<lo ? lo : x>hi ? hi : x; }
constexpr float sat(float x) { return clamp(x,0,1); }
constexpr float sq(float x) { return x*x; }
constexpr float smooth(float x) { x=sat(x); return x*x*(3-2*x); }
inline float follow(float rate,float dt) { return 1-std::exp(-rate*dt); }
inline float wrap(float x) { return std::remainder(x,tau); }
inline float approach(float x,float target,float delta) { return x+clamp(target-x,-delta,delta); }
inline float turn(float a,float b,float t) { return wrap(a+wrap(b-a)*t); }
inline float signum(float a) { return a>=0 ? 1.f : -1.f; }
template<class T> inline T mix(T a,T b,float t) { return a+(b-a)*t; }

struct V {
    float x=0,y=0,z=0;
    constexpr V()=default;
    constexpr V(float X,float Y,float Z=0) : x(X),y(Y),z(Z) {}
    V operator+(V b) const { return {x+b.x,y+b.y,z+b.z}; }
    V operator-(V b) const { return {x-b.x,y-b.y,z-b.z}; }
    V operator-() const { return {-x,-y,-z}; }
    V operator*(float s) const { return {x*s,y*s,z*s}; }
    V operator/(float s) const { return *this*(1/s); }
    V& operator+=(V b) { return *this=*this+b; }
    V& operator-=(V b) { return *this=*this-b; }
    V& operator*=(float s) { return *this=*this*s; }
    float dot(V b) const { return x*b.x+y*b.y+z*b.z; }
    float cross2(V b) const { return x*b.y-y*b.x; }
    V cross(V b) const { return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x}; }
    float len2() const { return dot(*this); }
    float length() const { return std::sqrt(len2()); }
    V unit() const { const float l=length(); return l>.00001f ? *this/l : V(); }
    V xy() const { return {x,y,0}; }
    V right() const { return {-y,x,0}; }
    float angle() const { return std::atan2(y,x); }
    bool finite() const { return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z); }
};
inline V dir(float yaw,float pitch=0) {
    return {std::cos(yaw)*std::cos(pitch),std::sin(yaw)*std::cos(pitch),std::sin(pitch)};
}
inline V up(float z=1) { return {0,0,z}; }
inline float distance(V a,V b) { return (b-a).length(); }
inline float distance2(V a,V b) { return (b-a).len2(); }
struct Pose { V p; float yaw=0; };
struct Camera { V eye; float yaw=0,pitch=0,fov=64; }; // Vertical fov in degrees.
using Bytes=std::vector<std::uint8_t>;

// No alignment assumptions or exceptions. Check the result before committing the data.
class Reader {
    const std::uint8_t* ptr;
    size_t left;
public:
    bool ok=true;
    Reader(const void* start,size_t n) : ptr(static_cast<const std::uint8_t*>(start)),left(n) {}
    explicit Reader(const Bytes& data) : Reader(data.data(),data.size()) {}
    bool read(void* dest,size_t n) {
        if(!ok||n>left) {ok=false;return false;}
        if(n) {std::memcpy(dest,ptr,n);ptr+=n;left-=n;}
        return true;
    }
    bool tag(const char* magic) {
        char b[4];
        ok=read(b,4)&&std::memcmp(b,magic,4)==0;
        return ok;
    }
    template<class T> T get() {T v{};read(&v,sizeof v);return v;}
    int count(int limit) {
        const int v=get<std::int32_t>();
        if(!ok||v<0||v>limit) {ok=false;return 0;}
        return v;
    }
    V vec() {
        const V v=get<V>();
        if(!v.finite()) ok=false;
        return v;
    }
    std::string name() {
        std::string s(count(512),' ');
        read(s.data(),s.size()); return s;
    }
    bool done() const {return ok&&left==0;}
    size_t remaining() const {return left;}
};
static_assert(sizeof(V)==12);
} // namespace td
