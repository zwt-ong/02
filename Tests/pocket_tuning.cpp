#include "BilliardsCore.h"
#include <iostream>
#include <cmath>
using namespace NBPool;
// Repeatable gameplay sample, not a human-player success-rate estimate.
int main() {
    int total=0,scored=0;
    for(int pocket=0;pocket<6;pocket++) {
        int shots=0,pots=0;
        for(double power:{.2,.45,.75}) for(double angle:{-.25,0.0,.25}) for(int offset=-4;offset<=4;offset++) {
            Simulation s;s.reset();s.rules.breaking=false;
            for(int i=1;i<16;i++) s.balls[i].pocketed=true;
            Vec center=s.pockets[pocket];
            Vec axis=Vec{center.x==0?0.0:std::copysign(1.0,center.x),std::copysign(1.0,center.y)}.unit();
            Vec d{axis.x*std::cos(angle)-axis.y*std::sin(angle),axis.x*std::sin(angle)+axis.y*std::cos(angle)};
            Vec across{-d.y,d.x};
            s.balls[1]=Ball{};s.balls[1].p=center-d*32+across*double(offset);
            s.balls[0].p=s.balls[1].p-d*30;
            s.strike(d,power,0,0,pocket);
            for(int i=0;i<2400&&s.active;i++) s.advance(Simulation::Step);
            bool correct=s.balls[1].pocketed&&(s.balls[1].p-center).length()<Simulation::DropRadius+.01;
            ++shots;if(correct) ++pots;
        }
        total+=shots;scored+=pots;
        std::cout<<"pocket="<<pocket<<" pots="<<pots<<" shots="<<shots<<"\n";
    }
    std::cout<<"TOTAL pots="<<scored<<" shots="<<total<<"\n";
}
