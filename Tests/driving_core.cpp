#include "../Source/NightBlock/DrivingCore.h"
#include <cstdlib>
#include <iostream>
#include <array>

int main() {
    int checks=0;
    auto check=[&](bool value,const char* text) {++checks;if(!value) {std::cerr<<"FAIL "<<text<<'\n';std::exit(1);}};
    auto accelerate=[](double dt) {NBDrive::State s;for(int i=0;i<int(std::round(10/dt));++i)s.step({1,0,false},dt);return s;};
    const auto a=accelerate(1./30),b=accelerate(1./120);
    check(b.speed>2800&&b.speed<4500,"progressive 0-100 acceleration");
    check(std::abs(a.speed-b.speed)<1,"30/120 fps acceleration agreement");
    auto coast=b;for(int i=0;i<120;++i) coast.step({},1./60);
    check(coast.speed>0&&coast.speed<b.speed,"coasting slows naturally");
    auto stop=b;for(int i=0;i<120;++i) stop.step({-1,0,false},1./60);
    check(stop.speed<b.speed*.45&&stop.speed>=0,"S brakes before reversing");
    for(int i=0;i<240;++i) stop.step({-1,0,false},1./60);
    check(stop.speed<0&&stop.gear==-1,"holding S reverses after stopping");
    NBDrive::State capped;capped.limitKmh=60;
    for(int i=0;i<1800;++i)capped.step({1,0,false},1./60);
    check(capped.speed*.036<60.1&&capped.speed*.036>57,"speed limiter under throttle");
    capped.limitKmh=30;for(int i=0;i<600;++i)capped.step({1,0,false},1./60);
    check(capped.speed*.036<30.1,"lowering limit brakes smoothly");
    NBDrive::State cruise;cruise.speed=2000;cruise.cruise=true;cruise.cruiseKmh=72;
    for(int i=0;i<1200;++i)cruise.step({},1./60);
    check(std::abs(cruise.speed*.036-72)<2,"cruise holds selected speed");
    cruise.step({-1,0,false},1./60);check(!cruise.cruise,"brake cancels cruise");
    NBDrive::State low,fast;low.speed=300;fast.speed=4000;
    for(int i=0;i<60;++i){low.step({0,1,false},1./60);fast.step({1,1,false},1./60);}
    check(std::abs(fast.yawRate*fast.speed)<=951,"high speed cornering acceleration capped");
    check(low.yawRate>0&&fast.yawRate>0,"right steer consistent at both speeds");
    fast.step({0,0,true},.5);check(std::isfinite(fast.speed)&&fast.speed>=0,"handbrake remains finite");
    NBDrive::State slide;slide.speed=2300;
    for(int i=0;i<60;++i)slide.step({1,.8,true},1./60);
    const auto held=slide;
    check(slide.slip<-.3&&slide.slip>-.93&&slide.yawRate>0,"handbrake turn creates bounded outward slip");
    check(slide.speed>1800,"drift entry retains useful forward momentum");
    for(int i=0;i<24;++i)slide.step({1,-.65,false},1./60);
    check(std::abs(slide.slip)<std::abs(held.slip)*.65,"countersteer catches the slide");
    for(int i=0;i<180;++i)slide.step({1,0,false},1./60);
    check(std::abs(slide.slip)<.015&&std::abs(slide.yawRate)<.01,"released handbrake and steering recover grip");
    auto driftRun=[](double dt) {
        NBDrive::State s;s.speed=2300;double x=0,y=0,yaw=0;
        for(int i=0;i<int(std::round(3/dt));++i) {
            double t=i*dt;s.step({1,t<1?.8:t<1.5?-.5:0,t<1},dt);
            x+=std::cos(yaw)*s.moveX-std::sin(yaw)*s.moveY;
            y+=std::sin(yaw)*s.moveX+std::cos(yaw)*s.moveY;yaw+=s.yawDelta;
        }
        return std::array<double,5>{x,y,yaw,s.speed,s.slip};
    };
    const auto d30=driftRun(1./30),d120=driftRun(1./120);
    check(std::hypot(d30[0]-d120[0],d30[1]-d120[1])<1&&std::abs(d30[2]-d120[2])<.001,"drift trajectory agrees at 30/120 fps");
    NBDrive::State straight;straight.speed=2500;
    for(int i=0;i<300;++i)straight.step({1,0,true},1./60);
    check(straight.speed==0&&straight.slip==0&&straight.yawRate==0,"straight handbrake stops without spontaneous spin");
    NBDrive::State reverse;reverse.speed=-800;
    for(int i=0;i<60;++i)reverse.step({-1,.8,false},1./60);
    check(reverse.yawRate<0&&std::abs(reverse.slip)<.2,"reverse steering remains stable");
    const auto unchanged=held;slide=held;slide.step({},0);slide.step({},-1);
    check(slide.speed==unchanged.speed&&slide.slip==unchanged.slip,"nonpositive time cannot advance dynamics");
    std::cout<<"Drift entry "<<held.slip*180/3.141592653589793<<" degrees, "<<held.speed*.036<<" km/h\n";
    std::cout<<checks<<" driving checks PASS\n";
}
