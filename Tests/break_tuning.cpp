#include "BilliardsCore.h"
#include <iostream>
#include <algorithm>
using namespace NBPool;
// Actual reset layout and strike; no scatter impulses or altered parameters.
int main() {
    for(double power:{.8,.9,1.}) for(double angle:{-.008,0.0,.008}) {
        Simulation s;s.reset();const auto initial=s.balls;
        s.strike({std::cos(angle),std::sin(angle)},power,0,0,0);
        int early=0;
        for(int step=0;step<480;step++) {
            s.advance(Simulation::Step);
            if(step==83) for(int i=1;i<16;i++)
                if(s.balls[i].pocketed||(s.balls[i].p-initial[i].p).length()>1) ++early;
        }
        int spread=0;double minimum=1e9;
        for(int i=1;i<16;i++) {
            double moved=(s.balls[i].p-initial[i].p).length();
            if(s.balls[i].pocketed||moved>10) ++spread;
            minimum=std::min(minimum,moved);
            if(power==1&&angle==0) std::cout<<"ball="<<i<<" displacement_cm="<<moved<<"\n";
        }
        std::cout<<"power="<<power<<" angle="<<angle<<" first_wave="<<early<<"/15 spread="<<spread
                 <<"/15 min_displacement_cm="<<minimum<<" solver_limits="<<s.shot.collisionLimitHits<<"\n";
    }
}
