#pragma once
// SI-derived rigid-sphere equations, expressed in cm/s and rad/s.
#include <cmath>
#include <algorithm>
namespace NBPool {
struct Vec3 {
    double x=0,y=0,z=0;
    Vec3 operator+(Vec3 b) const {return {x+b.x,y+b.y,z+b.z};}
    Vec3 operator-(Vec3 b) const {return {x-b.x,y-b.y,z-b.z};}
    Vec3 operator*(double s) const {return {x*s,y*s,z*s};}
    Vec3& operator+=(Vec3 b) {x+=b.x;y+=b.y;z+=b.z;return *this;}
    double dot(Vec3 b) const {return x*b.x+y*b.y+z*b.z;}
    double length() const {return std::sqrt(dot(*this));}
    Vec3 cross(Vec3 b) const {return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
};
struct Orientation {
    double x=0,y=0,z=0,w=1;
    void rotate(Vec3 omega,double dt) {
        double speed=omega.length();if(speed<1e-10) return;
        double half=speed*dt*.5,s=std::sin(half)/speed,c=std::cos(half);
        Vec3 a=omega*s,b{x,y,z},v=a*w+b*c+a.cross(b);
        double nw=c*w-a.dot(b),norm=std::sqrt(v.dot(v)+nw*nw);
        x=v.x/norm;y=v.y/norm;z=v.z/norm;w=nw/norm;
    }
};
struct PhysicsParameters {
    double ballMass=.17,cueMass=.50,maxTipOffset=.50;
    double gravity=981, slidingFriction=.18, rollingFriction=.010, spinFriction=.010;
    double ballRestitution=.96, ballFriction=.06;
    double cushionRestitution=.82, cushionFriction=.20, cushionNoseAboveCenter=.20;
    double pocketJawRestitution=.60;
};
}
