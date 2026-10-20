#include "BilliardsCore.h"
#include <iostream>
#include <cstdlib>
#include <algorithm>
using namespace NBPool;
int main(int argc,char** argv) {
    PhysicsParameters p;
    if(argc>1) p.slidingFriction=std::atof(argv[1]);
    if(argc>2) p.rollingFriction=std::atof(argv[2]);
    if(argc>3) p.cushionFriction=std::atof(argv[3]);
    std::cout<<"PARAM slide="<<p.slidingFriction<<" roll="<<p.rollingFriction<<" rail="<<p.cushionFriction<<"\n";
    for(double power:{.3,.5}) for(double distance:{40.,100.}) for(double follow:{-1.,-.5,0.,.5,1.}) {
        Simulation s;s.reset();s.physics=p;s.rules.breaking=false;
        for(int i=1;i<16;i++) s.balls[i].pocketed=true;
        s.balls[0].p={-distance,0};s.balls[1]=Ball{};
        s.strike({1,0},power,0,follow,0);
        for(int i=0;i<2400&&s.active&&s.shot.first<0;i++) s.advance(Simulation::Step);
        if(s.shot.first<0) {std::cout<<"NO_HIT power="<<power<<" distance="<<distance<<" follow="<<follow<<"\n";continue;}
        const auto contact=s.balls[0];
        for(int i=0;i<120&&s.active;i++) s.advance(Simulation::Step);
        std::cout<<"DRAW power="<<power<<" distance="<<distance<<" follow="<<follow
                 <<" contact_spin="<<contact.omega.y*Simulation::Radius<<" dx_0.5s="<<s.balls[0].p.x-contact.p.x<<"\n";
    }
    for(double side:{-1.,0.,1.}) {
        Simulation s;s.reset();s.physics=p;s.rules.breaking=false;
        for(int i=1;i<16;i++) s.balls[i].pocketed=true;
        s.balls[0].p={30,0};s.strike({0,1},.5,side,0,0);
        for(int i=0;i<2400&&s.shot.cushionContacts==0;i++) s.advance(Simulation::Step);
        std::cout<<"RAIL side="<<side<<" angle_deg="<<std::atan2(s.balls[0].v.x,-s.balls[0].v.y)*180/std::acos(-1.)<<"\n";
    }
    Simulation s;s.reset();s.physics=p;s.strike({1,0},1,0,0,0);
    for(int i=0;i<480;i++) s.advance(Simulation::Step);
    int count=0;double minimum=1e9;
    for(int i=1;i<16;i++) {if(s.shot.maxDisplacement[i]>10) ++count;minimum=std::min(minimum,s.shot.maxDisplacement[i]);}
    std::cout<<"BREAK spread="<<count<<"/15 min_travel="<<minimum<<"\n";
}
