#pragma once
// Engine-independent core. Units: centimetres / seconds. No third-party assets.
#include <array>
#include <vector>
#include <cmath>
#include <string>
#include <cstdint>
#include <optional>
#include "BilliardsPhysics.h"

namespace NBPool {
struct Vec {
    double x=0, y=0;
    Vec operator+(Vec b) const { return {x+b.x,y+b.y}; }
    Vec operator-(Vec b) const { return {x-b.x,y-b.y}; }
    Vec operator*(double s) const { return {x*s,y*s}; }
    Vec& operator+=(Vec b) { x+=b.x; y+=b.y; return *this; }
    double dot(Vec b) const { return x*b.x+y*b.y; }
    double length() const { return std::sqrt(dot(*this)); }
    Vec unit() const { double n=length(); return n>1e-9?*this*(1/n):Vec{1,0}; }
};
struct Ball {
    Vec p,v; double side=0, follow=0; bool pocketed=false;
    Vec3 omega; Orientation orientation;
};
enum class Group { Open, Low, High };
struct Shot {
    int first=-1, blackPocket=-1, calledPocket=-1;
    bool scratch=false, railAfterContact=false, breakShot=false, breakBoost=false;
    int ballContacts=0, cushionContacts=0;
    int collisionLimitHits=0;
    double elapsed=0;
    double firstContactTime=-1,firstCushionTime=-1;
    Vec firstCushionVelocity;
    std::array<Vec,16> startPositions{};
    std::array<double,16> maxDisplacement{};
    std::array<bool,16> before{};
    std::vector<int> potted;
};
struct Outcome { bool foul=false, keepTurn=false, rerack=false; int winner=-1; std::string message; };
class Rules {
public:
    int turn=0, winner=-1;
    bool breaking=true, ballInHand=false;
    std::array<Group,2> groups{Group::Open,Group::Open};
    std::string message="Your break";
    bool legal(int id, const std::array<Ball,16>& balls) const;
    Outcome resolve(const Shot& shot, const std::array<Ball,16>& balls);
};
struct Aim { Vec direction{1,0}; double power=.55; int pocket=0; };
struct Cushion { Vec a,b; double radius=2; };
struct ShotPreview {
    std::vector<Vec> cuePath, objectPath;
    int target=-1, pocket=-1;
    bool completed=false;
};
struct AimGuide {
    Vec start,end,objectStart,objectEnd;
    int target=-1;
    bool valid=false, objectLine=false;
};
class Simulation {
public:
    // 254 x 126 cm bed and 57.15 mm balls. Relaxed 95 mm pocket throats for playability.
    static constexpr double HalfX=127, HalfY=63, Radius=2.8575, Step=1.0/240.0;
    static constexpr double PocketWidth=9.5, DropRadius=PocketWidth*.5, JawRadius=2;
    // Middle jaws turn smoothly from the rail into the pocket throat.
    // Curve radii are a photo-based approximation, not unpublished JOY tooling data.
    static constexpr double MiddleJawRadius=5.5, MiddleJawDepth=4;
    static const std::array<Cushion,6>& straightCushions();
    static const std::array<std::vector<Vec>,4>& middleJawCurves();
    static const std::vector<Cushion>& cushions();
    std::array<Ball,16> balls{};
    std::array<Vec,6> pockets{{{-HalfX-1.5,-HalfY-1.5},{0,-HalfY-5},{HalfX+1.5,-HalfY-1.5},{-HalfX-1.5,HalfY+1.5},{0,HalfY+5},{HalfX+1.5,HalfY+1.5}}};
    Shot shot;
    PhysicsParameters physics;
    Rules rules;
    bool active=false;
    void reset();
    bool isRacked() const;
    bool strike(Vec direction,double power,double side,double follow,int calledPocket);
    bool advance(double dt); // true once, after a shot has come to rest
    bool placeCue(Vec p);
    bool canPlaceCue(Vec p) const;
    std::optional<Vec> suggestCuePlacement(Vec preferred) const;
    bool segmentClear(Vec a,Vec b,int ignoreA,int ignoreB) const;
    Aim computerAim() const;
    ShotPreview preview(Vec direction,double power,double side,double follow,int calledPocket) const;
    AimGuide aimGuide(Vec direction,double power=.55,double side=0,double follow=0) const;
private:
    double accumulator=0, settled=0;
    void step();
    void cloth(Ball& ball,double dt);
    void collideBalls(Ball& a,Ball& b,Vec normal);
    void collideCushion(Ball& ball,Vec normal,bool pocketJaw=false);
};
}
