#pragma once
#include <algorithm>
#include <cmath>

// An accessible road-car controller, not a simulation of a specific manufacturer.
// Units are centimeters, seconds, radians; integration uses bounded substeps.
namespace NBDrive {
struct Input {double throttle=0,steering=0;bool handbrake=false;};
struct State {
    double speed=0,steer=0,pedal=0,yawRate=0,rpm=900;
    // Velocity direction lags the body during a slide. Displacement is in the
    // body's frame at the START of this step, integrated with the same substeps.
    double slip=0,drift=0,yawDelta=0,moveX=0,moveY=0;
    double maxSpeed=6100,acceleration=440,wheelbase=275;
    double limitKmh=0,cruiseKmh=0;
    bool cruise=false;
    int gear=0;
    void step(Input input,double dt) {
        yawDelta=moveX=moveY=0;
        if(!std::isfinite(dt)||dt<=0) return;
        input.throttle=std::clamp(input.throttle,-1.,1.);
        input.steering=std::clamp(input.steering,-1.,1.);
        if(input.handbrake||input.throttle<-.01) cruise=false;
        double remaining=std::min(dt,.5);
        while(remaining>1e-9) {
            const double h=std::min(remaining,1./120.);remaining-=h;
            double demand=input.throttle;
            if(cruise&&std::abs(demand)<.01) demand=std::clamp((cruiseKmh/0.036-speed)/240.,-.7,1.);
            const bool braking=(speed>12&&demand<-.01)||(speed<-12&&demand>.01);
            pedal+=(demand-pedal)*(1-std::exp(-h*(braking?16:5)));
            const double drag=40+speed*speed*.000003;
            double force=0;
            if(braking) force=std::copysign(1150*std::abs(demand),demand);
            else if(std::abs(demand)>.01) {
                const double power=demand>0?acceleration:250.;
                force=power*pedal*std::max(.25,1-.65*std::pow(std::abs(speed)/maxSpeed,2));
            }
            if(limitKmh>0&&speed>0) {
                const double surplus=speed-limitKmh/.036;
                if(surplus>-30&&force>0) force*=std::clamp(-surplus/30.,0.,1.);
                if(surplus>0) force-=std::min(800.,surplus*2.);
            }
            const double before=speed;
            if(std::abs(speed)>0.001) force-=std::copysign(drag,speed);
            // Locking the rear axle at speed starts a slide without instantly
            // killing momentum; at parking speeds it remains a strong brake.
            const bool slideEntry=input.handbrake&&speed>650&&std::abs(input.steering)>.12;
            const double driftTarget=slideEntry?1.:0.;
            drift+=(driftTarget-drift)*(1-std::exp(-h*(slideEntry?7.:demand>.1?1.2:2.4)));
            if(input.handbrake&&std::abs(speed)>.001)
                force-=std::copysign((slideEntry||drift>.25)?520.:1350.,speed);
            force-=std::copysign(std::abs(slip)*110.,speed);
            speed+=force*h;
            if((input.handbrake||std::abs(demand)<.01||braking)&&before*speed<0) speed=0;
            speed=std::clamp(speed,-1150.,maxSpeed);
            if(std::abs(speed)<.5&&std::abs(demand)<.01) speed=0;
            steer+=(input.steering-steer)*(1-std::exp(-h*(std::abs(input.steering)>.01?8:10)));
            const double angle=steer*.56/(1+std::abs(speed)*.0008);
            const double limit=(950.+drift*1450.)/(std::abs(speed)+150.);
            const double targetYaw=std::clamp(speed/std::max(180.,wheelbase)*std::tan(angle)*(1+drift*1.15),-limit,limit);
            yawRate+=(targetYaw-yawRate)*(1-std::exp(-h*8.));
            yawRate=std::clamp(yawRate,-limit,limit);
            const double grip=8.*(1-drift)+.65*drift;
            slip=(slip-yawRate*h)*std::exp(-grip*h);
            slip=std::clamp(slip,-.92,.92);
            if(std::abs(speed)<300) {
                slip*=std::exp(-h*15.);
                if(std::abs(speed)<.5) {slip=drift=yawRate=0;}
            }
            const double direction=yawDelta+yawRate*h*.5+slip;
            moveX+=speed*std::cos(direction)*h;moveY+=speed*std::sin(direction)*h;
            yawDelta+=yawRate*h;
        }
        const double kmh=std::abs(speed)*.036;
        const double cuts[]={0,24,52,86,124,164,230};
        gear=speed<-5?-1:kmh<.3?0:1;
        if(gear>0) for(int i=1;i<6;++i) if(kmh>cuts[i]) gear=i+1;
        const int g=std::clamp(gear,1,6);
        rpm=std::min(6800.,900+std::clamp((kmh-cuts[g-1])/(cuts[g]-cuts[g-1]),0.,1.)*5200+std::max(0.,pedal)*(250+drift*950));
    }
};
}
