#include "BilliardsCore.h"
#include "PoolControls.h"
#include <iostream>
#include <cstdlib>
#include <algorithm>
using namespace NBPool;
static int checks=0;
static void check(bool value,const char* name) {
    ++checks;if(!value) {std::cerr<<"FAIL: "<<name<<"\n";std::exit(1);}
}
static Shot snapshot(Simulation& sim,int first) {
    Shot s;s.first=first;s.railAfterContact=true;
    for(int i=0;i<16;i++) s.before[i]=sim.balls[i].pocketed;
    return s;
}
static Simulation emptyTable() {
    Simulation s;s.reset();for(int i=1;i<16;i++) s.balls[i].pocketed=true;
    s.rules.breaking=false;return s;
}
static void finish(Simulation& s,double dt=1.0/60) {
    int frames=0;while(s.active&&frames++<30000) s.advance(dt);
    check(!s.active,"shot settles without infinite motion");
}
int main() {
    check(selectedTip(TipPreset::Follow).y==1&&selectedTip(TipPreset::Draw).y==-1,"high and low presets reach the full safe offset in one press");
    check(selectedTip(TipPreset::Left).x==-1&&selectedTip(TipPreset::Right).x==1,"left and right presets select opposite safe contact offsets");
    check(selectedTip(TipPreset::Center).length()==0,"center preset resets both spin controls");
    check(adjustTip({},20,0).x>.2&&adjustTip({},0,-20).y<-.2,"mouse spin adjustment has useful raw-input sensitivity");
    check(std::abs(adjustTip({1,0},100,100).length()-1)<1e-9,"combined spin adjustment remains inside safe contact disk");
    auto straightSpin=[](double distance,double power,double follow,double sliding=.18) {
        auto s=emptyTable();s.physics.slidingFriction=sliding;
        s.balls[0].p={-distance,0};s.balls[1]=Ball{};
        s.strike({1,0},power,0,follow,0);
        for(int i=0;i<2400&&s.active&&s.shot.first<0;i++) s.advance(Simulation::Step);
        for(int i=0;i<120&&s.active;i++) s.advance(Simulation::Step);
        return s;
    };
    {
        const auto draw=straightSpin(40,.5,-1),center=straightSpin(40,.5,0),follow=straightSpin(40,.5,1);
        check(draw.shot.first==1&&follow.shot.first==1,"realistic draw/follow fixtures actually hit the object ball");
        check(draw.balls[0].p.x+2*Simulation::Radius<-15,"safe low contact produces visible backspin draw after a full hit");
        check(follow.balls[0].p.x+2*Simulation::Radius>20,"safe high contact follows forward after a full hit");
        check(center.balls[0].p.x>draw.balls[0].p.x&&center.balls[0].p.x<follow.balls[0].p.x,"center hit lies between clear draw and follow outcomes");
        const auto slick=straightSpin(100,.5,-1,.18),sticky=straightSpin(100,.5,-1,.20);
        check(slick.balls[0].p.x<sticky.balls[0].p.x-1,"lower realistic sliding friction preserves more draw over distance");
        const auto longSoft=straightSpin(100,.3,-1);
        check(longSoft.balls[0].p.x+2*Simulation::Radius>0,"long weak draw can wear off and become follow as on real cloth");
    }
    for(double side:{-1.,1.}) {
        auto s=emptyTable();s.balls[0].p={30,0};s.strike({0,1},.5,side,0,0);
        const double speed=s.balls[0].v.length();
        check(std::abs(s.balls[0].omega.z*Simulation::Radius+1.25*speed*side)<1e-8,"safe half-radius cue offset obeys rigid-sphere angular impulse");
        for(int i=0;i<24;i++) s.advance(Simulation::Step);
        check(std::abs(s.balls[0].p.x-30)<1e-9,"level-cue pure side spin does not invent an unphysical free-flight curve");
        for(int i=0;i<2400&&s.shot.firstCushionTime<0;i++) s.advance(Simulation::Step);
        const auto v=s.shot.firstCushionVelocity;
        const double angle=std::atan2(v.x,-v.y)*180/std::acos(-1.);
        check(s.shot.firstCushionTime>0&&side*v.x<0&&std::abs(angle)>18,"realistic rail friction produces clearly different English rebound directions");
    }
    // Screen-relative ball-in-hand controls and transactional placement.
    for(double yaw:{0.,1.5707963267948966,3.141592653589793,4.71238898038469}) {
        Vec right{-std::sin(yaw),std::cos(yaw)},up{std::cos(yaw),std::sin(yaw)};
        check(placementDelta(right,up,1,0,.1).dot(right)>0,"D always moves screen-right");
        check(placementDelta(right,up,-1,0,.1).dot(right)<0,"A always moves screen-left");
        check(placementDelta(right,up,0,1,.1).dot(up)>0,"W always moves toward screen-up");
        check(placementDelta(right,up,0,-1,.1).dot(up)<0,"S always moves toward screen-down");
    }
    check(placementDelta({1,0},{0,-1},0,1,.1).y<0,"overhead W moves upward in the actual top camera");
    {
        auto s=emptyTable();s.rules.ballInHand=true;s.balls[0].pocketed=true;
        s.balls[1]=Ball{};s.balls[1].p={0,0};const auto before=s.balls[0];
        check(!s.placeCue({0,0})&&s.rules.ballInHand,"overlapping placement is rejected without losing ball in hand");
        check(s.balls[0].pocketed==before.pocketed&&(s.balls[0].p-before.p).length()==0,"rejected placement never mutates the live cue ball");
        auto suggested=s.suggestCuePlacement({0,0});
        check(suggested&&s.canPlaceCue(*suggested),"a valid default placement is found even when the old spot is occupied");
        check(s.placeCue(*suggested)&&!s.rules.ballInHand&&!s.balls[0].pocketed,"confirmation places and locks a scratched cue ball");
        Vec fixed=s.balls[0].p;
        check(!s.placeCue({-50,0})&&(s.balls[0].p-fixed).length()==0,"confirmed cue position cannot drift through later placement calls");
    }
    // Published solid-sphere cloth limits: rolling deceleration mu_r*g and
    // spinless sliding reaches rolling at 5/7 of its original speed.
    {
        auto s=emptyTable();s.strike({1,0},0,0,0,0);
        s.balls[0].p={-50,0};s.balls[0].v={100,0};s.balls[0].omega={0,100/Simulation::Radius,0};
        for(int i=0;i<240;i++) s.advance(Simulation::Step);
        const double a=s.physics.rollingFriction*s.physics.gravity;
        check(std::abs(s.balls[0].v.x-(100-a))<1e-7,"rolling speed matches analytic cloth deceleration");
        const double distance=100-.5*a;
        check(std::abs(s.balls[0].p.x-(-50+distance))<1e-6,"rolling distance matches analytic cloth solution");
        const auto q=s.balls[0].orientation;const double angle=distance/Simulation::Radius;
        check(std::abs(std::abs(q.y*std::sin(angle*.5)+q.w*std::cos(angle*.5))-1)<1e-8,"visible sphere rotation matches distance divided by radius");
    }
    {
        auto s=emptyTable();s.strike({1,0},0,0,0,0);s.balls[0].p={-50,0};s.balls[0].v={100,0};s.balls[0].omega={};
        const double transition=100/(3.5*s.physics.slidingFriction*s.physics.gravity);
        for(int i=0;i<48;i++) s.advance(Simulation::Step);
        const double expected=100.0*5/7-s.physics.rollingFriction*s.physics.gravity*(.2-transition);
        check(std::abs(s.balls[0].v.x-expected)<.001,"sliding to rolling transition follows solid-sphere 5/7 result");
        check(std::abs(s.balls[0].v.x-Simulation::Radius*s.balls[0].omega.y)<1e-7,"sliding naturally acquires no-slip rolling spin");
    }
    auto impact=[](double side) {
        auto s=emptyTable();s.physics.slidingFriction=s.physics.rollingFriction=s.physics.spinFriction=0;
        s.balls[0].p={-20,0};s.balls[1]=Ball{};s.balls[1].p={0,0};
        s.strike({1,0},.3,side,0,0);
        for(int i=0;i<1000&&s.shot.first<0;i++) s.advance(Simulation::Step);
        return s;
    };
    {
        auto left=impact(-.7),center=impact(0),right=impact(.7);
        check(std::abs(center.balls[1].v.y)<1e-8,"center head-on collision has no arbitrary sideways force");
        check(std::abs(left.balls[1].v.y)>1&&left.balls[1].v.y*right.balls[1].v.y<0,"left and right English produce opposite spin-induced throw");
        check(std::abs(left.balls[1].v.y+right.balls[1].v.y)<1e-8,"mirrored spin produces mirrored object velocities");
        check(std::abs(right.balls[1].omega.z)>0,"ball-ball friction transfers angular momentum");
        auto plain=emptyTable(),offset=emptyTable();plain.strike({1,0},.6,0,0,0);offset.strike({1,0},.6,.8,0,0);
        check(offset.balls[0].v.length()<plain.balls[0].v.length(),"off-center cue impact trades forward speed for spin at equal stroke setting");
        auto s=emptyTable();s.balls[0].p={-20,0};s.balls[1]=Ball{};s.balls[1].p={0,0};
        const auto guide=s.aimGuide({1,0},.3,.7,0);
        s.strike({1,0},.3,.7,0,0);
        for(int i=0;i<1000&&s.shot.first<0;i++) s.advance(Simulation::Step);
        check(guide.objectLine&&(guide.objectEnd-guide.objectStart).unit().dot(s.balls[1].v.unit())>.99999,"short guide includes the actual spin-induced throw direction");
    }
    {
        auto rebound=[](double side) {
            auto s=emptyTable();s.physics.slidingFriction=s.physics.rollingFriction=s.physics.spinFriction=0;
            s.balls[0].p={30,30};s.strike({0,1},.5,side,0,0);
            for(int i=0;i<1000&&s.shot.cushionContacts==0;i++) s.advance(Simulation::Step);
            return s.balls[0];
        };
        const auto a=rebound(-.7),b=rebound(.7),center=rebound(0);
        check(a.v.x*b.v.x<0&&std::abs(a.v.x)>2,"opposite side spin changes cushion rebound in opposite directions");
        check(std::abs(a.v.x+b.v.x)<1e-7&&std::abs(center.v.x)<1e-7,"center-ball and mirrored cushion limits stay symmetric");
    }
    {
        auto s=emptyTable();s.balls[0].p={-40,5};s.balls[1]=Ball{};s.balls[1].p={0,8};
        s.strike({1,.03},.8,.7,-.5,0);
        auto energy=[&] {double e=0;for(const auto& b:s.balls) if(!b.pocketed) e+=b.v.dot(b.v)+.4*Simulation::Radius*Simulation::Radius*b.omega.dot(b.omega);return e;};
        double last=energy();
        for(int i=0;i<2400;i++) {s.advance(Simulation::Step);double next=energy();check(next<=last+1e-5,"cloth and spin-aware impulses never create total kinetic energy");last=next;}
    }
    // Strong opening shots must actually disperse the dense rack, including in practice.
    for(bool practice:{false,true}) {
        Simulation s;s.reset();s.rules.breaking=!practice;
        check(s.isRacked(),"fresh fifteen-ball rack is recognized");
        const auto initial=s.balls;
        s.strike({1,0},1,0,0,0);
        check(s.shot.breakBoost&&s.balls[0].v.length()>1000,"match and practice break get stronger cue impulse");
        double energyLimit=s.balls[0].v.dot(s.balls[0].v);
        for(int step=0;step<480;step++) {
            s.advance(Simulation::Step);
            double energy=0;for(const auto& b:s.balls) if(!b.pocketed) energy+=b.v.dot(b.v);
            check(energy<=energyLimit*1.000001,"dense break does not create energy during collision chains");
        }
        int dispersed=0;
        for(int i=1;i<16;i++) if(s.balls[i].pocketed||(s.balls[i].p-initial[i].p).length()>10) ++dispersed;
        check(dispersed==15,"full centered opening disperses all fifteen object balls");
        for(int i=1;i<16;i++) check(s.shot.maxDisplacement[i]>10,"every object ball leaves the pack across the recorded break trajectory");
        check(std::abs(s.shot.elapsed-2)<1e-8,"break observation uses fixed-step physics time");
        check(s.shot.collisionLimitHits==0,"tight rack collision chain stays within solver capacity");
        check(s.shot.ballContacts>=20&&s.shot.cushionContacts>=8,"opening produces repeated ball and cushion contacts");
        check(!s.isRacked(),"scattered balls no longer count as a fresh rack");
    }
    for(double power:{.8,1.0}) for(double angle:{-.008,0.0,.008}) {
        Simulation s;s.reset();const auto initial=s.balls;
        s.strike({std::cos(angle),std::sin(angle)},power,0,0,0);
        for(int i=0;i<84;i++) s.advance(Simulation::Step);
        int moving=0;
        for(int i=1;i<16;i++) if(s.balls[i].pocketed||(s.balls[i].p-initial[i].p).length()>1) ++moving;
        check(moving==15,"first strong break wave moves all fifteen balls with small aiming variations");
        check(s.shot.collisionLimitHits==0,"early break wave never drops unprocessed contact time");
    }
    {
        auto s=emptyTable();s.strike({1,0},1,0,0,0);
        check(!s.shot.breakBoost&&std::abs(s.balls[0].v.length()-700)<1e-9,"ordinary maximum shot speed remains unchanged");
        Simulation a;a.reset();auto b=a;
        a.strike({1,.008},1,0,0,0);b.strike({1,.008},1,0,0,0);
        finish(a,1.0/30);finish(b,1.0/144);
        for(int i=0;i<16;i++) check(a.balls[i].pocketed==b.balls[i].pocketed&&(a.balls[i].p-b.balls[i].p).length()<1e-7,"full-power dense break is frame-rate independent");
    }
    {
        auto s=emptyTable();s.balls[0].p={-50,0};s.balls[1]=Ball{};s.balls[1].p={0,0};s.balls[2]=Ball{};s.balls[2].p={40,0};
        const auto guide=s.aimGuide({1,0});
        check(guide.valid&&guide.target==1,"simple guide selects only first contacted object ball");
        check(std::abs(guide.end.x+2*Simulation::Radius)<1e-8,"guide ghost is at exact cue-ball contact position");
        check(guide.objectLine&&(guide.objectEnd-guide.objectStart).length()<=32,"target direction line stays short");
        check(!s.active&&s.balls[1].v.length()==0,"aim guide never advances physics");
        s.rules.groups={Group::High,Group::Low};const auto other=s.aimGuide({1,0});
        check((other.end-guide.end).length()<1e-9,"guide geometry does not change for illegal target groups");
        s.balls[2].p={12,0};const auto blocked=s.aimGuide({1,0});
        check(blocked.objectLine&&blocked.objectEnd.x<7,"short target line stops at next ball rather than forecasting a rebound");
        auto blank=emptyTable();blank.balls[0].p={20,0};const auto rail=blank.aimGuide({0,1});
        check(rail.target==-1&&!rail.objectLine&&rail.end.y<=Simulation::HalfY-Simulation::Radius+.001,"empty aim stops at first rail with no bank prediction");
        check(!blank.aimGuide({0,0}).valid,"zero direction cannot generate an invalid guide");
    }
    {
        CueCharge charge;
        check(!charge.release(),"release without press cannot fire");
        charge.advance(5);check(!charge.held&&charge.elapsed==0,"time without a held press does not charge");
        charge.begin();check(charge.power()==.05,"quick click has bounded minimum power");
        charge.advance(.5);check(std::abs(charge.power()-.25)<1e-9,"half second gives 25 percent power");
        charge.advance(.5);check(std::abs(charge.power()-.5)<1e-9,"one second gives 50 percent power");
        charge.advance(1);check(charge.power()==1&&charge.held,"two seconds reaches full power without auto firing");
        charge.advance(100);check(charge.power()==1&&charge.elapsed==2,"long hold remains capped at 100 percent and two seconds");
        auto shot=charge.release();check(shot&&*shot==1&&!charge.held,"release returns charged power and clears held state");
        check(!charge.release(),"one press produces at most one shot");
        charge.begin();charge.advance(1);charge.reset();check(!charge.release(),"cancelled charge cannot fire later");
        charge.begin();check(charge.elapsed==0&&charge.power()==.05,"next press starts a fresh charge");
        charge.advance(-1);charge.advance(std::numeric_limits<double>::quiet_NaN());
        check(charge.elapsed==0,"invalid frame durations cannot corrupt charge");
    }
    {
        for(int rate:{30,60,144}) {
            CueCharge charge;charge.begin();
            for(int i=0;i<rate;i++) charge.advance(1.0/rate);
            auto result=charge.release();check(result&&std::abs(*result-.5)<1e-9,"hold duration gives same power at 30/60/144 Hz");
            charge.begin();for(int i=0;i<rate*5;i++) charge.advance(1.0/rate);
            check(charge.power()==1&&charge.held,"holding past the cap never auto fires at any frame rate");
        }
    }
    {
        const auto& curves=Simulation::middleJawCurves();
        for(size_t j=0;j<curves.size();j++) {
            const auto& curve=curves[j];
            check(curve.size()==25,"middle jaw has a shared smooth sampled profile");
            check(std::abs(std::abs(curve.front().y)-Simulation::HalfY)<1e-9,"middle arc joins straight rail nose exactly");
            check(std::abs(std::abs(curve.back().x)-Simulation::PocketWidth*.5)<1e-9,"middle throat matches relaxed aperture in both visual and physics geometry");
            check(std::abs(std::abs(curve.back().y)-Simulation::HalfY-Simulation::MiddleJawDepth)<1e-9,"jaw turns into a recessed throat");
            for(size_t i=1;i<curve.size();i++) {
                check(std::abs(curve[i].x)<std::abs(curve[i-1].x)&&std::abs(curve[i].y)>std::abs(curve[i-1].y),"middle jaw bends continuously toward the throat");
                const auto mirror=curves[j^1][i];
                check(std::abs(curve[i].x+mirror.x)<1e-9&&std::abs(curve[i].y-mirror.y)<1e-9,"middle jaw profiles are left-right symmetric");
                bool shared=false;for(const auto& c:Simulation::cushions()) if(c.radius==0&&(c.a-curve[i-1]).length()<1e-9&&(c.b-curve[i]).length()<1e-9) shared=true;
                check(shared,"visible middle jaw segment is present in collision geometry");
            }
        }
    }
    {
        Simulation s;s.reset();check(s.balls[8].p.x>50,"8 is inside rack");
        for(int i=0;i<16;i++)for(int j=i+1;j<16;j++)check((s.balls[i].p-s.balls[j].p).length()>=2*Simulation::Radius-1e-9,"touching rack has no overlaps beyond floating point roundoff");
        check(s.strike({1,0},1,0,0,0),"break starts");
        check(!s.strike({1,0},1,0,0,0),"cannot shoot moving balls");finish(s);
        for(auto b:s.balls) check(std::isfinite(b.p.x)&&std::isfinite(b.p.y),"break stays finite");
        check(s.shot.first==1,"break first contact records apex");
    }
    {
        auto s=emptyTable();s.strike({1,0},.1,1,1,0);
        check(std::hypot(s.balls[0].side,s.balls[0].follow)<=1.000001,"combined tip offset stays inside cue ball");
    }
    {
        auto s=emptyTable();s.balls[0].p={-30,0};s.balls[1]=Ball{};s.balls[1].p={0,0};
        s.strike({1,0},.2,0,0,0);for(int i=0;i<20;i++)s.advance(1.0/60);
        check(s.shot.first==1,"head-on first contact");check(s.balls[1].v.x>0,"momentum transfers to object ball");
    }
    {
        auto a=emptyTable();a.balls[0].p={-40,10};a.balls[1]=Ball{};a.balls[1].p={0,12};
        auto b=a;a.strike({1,.03},.6,.5,-.3,0);b.strike({1,.03},.6,.5,-.3,0);
        finish(a,1.0/30);finish(b,1.0/144);
        for(int i=0;i<16;i++)check((a.balls[i].p-b.balls[i].p).length()<1e-7,"fixed-step outcome independent of render rate");
    }
    {
        auto a=emptyTable();a.balls[0].p={20,0};auto b=a;
        a.strike({0,1},.3,0,0,0);b.strike({0,1},.3,1,0,0);finish(a);finish(b);
        check(std::abs(a.balls[0].p.x-b.balls[0].p.x)>1,"sidespin changes cushion rebound");
    }
    {
        auto a=emptyTable();a.balls[0].p={-30,0};a.balls[1]=Ball{};a.balls[1].p={0,0};auto b=a;
        a.strike({1,0},.25,0,1,0);b.strike({1,0},.25,0,-1,0);
        for(int i=0;i<20;i++){a.advance(1.0/60);b.advance(1.0/60);}
        check(a.balls[0].p.x>b.balls[0].p.x,"follow and draw have different outcomes");
    }
    {
        auto s=emptyTable();s.balls[0].p={0,45};s.strike({0,1},.1,0,0,0);finish(s);
        check(s.balls[0].pocketed&&s.shot.scratch,"cue ball pockets and records scratch");
        check(s.rules.ballInHand,"scratch grants ball in hand");
        check(!s.placeCue({127,0}),"cue placement rejects cushion");
        s.balls[1]=Ball{};s.balls[1].p={0,0};
        check(!s.placeCue({0,0}),"cue placement rejects ball overlap");
        check(s.placeCue({-50,0}),"valid ball-in-hand placement");
    }
    {
        Simulation s;s.reset();s.rules.breaking=false;
        auto shot=snapshot(s,1);shot.potted={1};s.balls[1].pocketed=true;
        auto out=s.rules.resolve(shot,s.balls);
        check(s.rules.groups[0]==Group::Low&&s.rules.groups[1]==Group::High,"legal pot assigns complementary groups");
        check(out.keepTurn&&s.rules.turn==0,"own pot retains turn");
        shot=snapshot(s,9);out=s.rules.resolve(shot,s.balls);
        check(out.foul&&s.rules.turn==1&&s.rules.ballInHand,"wrong first ball is foul and switches turn");
    }
    {
        Simulation s;s.reset();auto shot=snapshot(s,1);shot.breakShot=true;shot.potted={1};s.balls[1].pocketed=true;
        auto out=s.rules.resolve(shot,s.balls);
        check(s.rules.groups[0]==Group::Open,"break does not assign group");
        check(out.keepTurn,"legal break pot retains turn");
    }
    {
        Simulation s;s.reset();s.rules.breaking=false;auto shot=snapshot(s,1);shot.railAfterContact=false;
        auto out=s.rules.resolve(shot,s.balls);check(out.foul,"no pot and no rail is foul");
    }
    {
        Simulation s;s.reset();s.rules.breaking=false;auto shot=snapshot(s,-1);
        auto out=s.rules.resolve(shot,s.balls);check(out.foul,"no object contact is foul");
    }
    {
        auto s=emptyTable();s.rules.groups={Group::Low,Group::High};s.balls[8].pocketed=false;
        auto shot=snapshot(s,8);shot.potted={8};shot.blackPocket=2;shot.calledPocket=2;s.balls[8].pocketed=true;
        check(s.rules.resolve(shot,s.balls).winner==0,"legal called 8 wins");
    }
    {
        auto s=emptyTable();s.rules.groups={Group::Low,Group::High};s.balls[8].pocketed=false;
        auto shot=snapshot(s,8);shot.potted={8};shot.blackPocket=2;shot.calledPocket=1;
        check(s.rules.resolve(shot,s.balls).winner==1,"wrong pocket on 8 loses");
    }
    {
        auto s=emptyTable();s.rules.groups={Group::Low,Group::High};s.balls[8].pocketed=false;s.balls[1].pocketed=false;
        auto shot=snapshot(s,1);shot.potted={1,8};shot.blackPocket=0;shot.calledPocket=0;s.balls[1].pocketed=s.balls[8].pocketed=true;
        check(s.rules.resolve(shot,s.balls).winner==1,"last group ball and 8 in same shot is premature 8");
    }
    {
        auto s=emptyTable();s.rules.groups={Group::Low,Group::High};s.balls[8].pocketed=false;
        auto shot=snapshot(s,8);shot.scratch=true;shot.potted={8,0};shot.calledPocket=shot.blackPocket=1;
        check(s.rules.resolve(shot,s.balls).winner==1,"8 plus scratch loses");
    }
    {
        Simulation s;s.reset();auto shot=snapshot(s,1);shot.breakShot=true;shot.potted={8};shot.blackPocket=1;
        check(s.rules.resolve(shot,s.balls).rerack,"8 on break re-racks in prototype rules");
    }
    {
        Simulation s;s.reset();s.rules.breaking=false;auto shot=snapshot(s,1);shot.potted={1};shot.scratch=true;
        s.rules.resolve(shot,s.balls);check(s.rules.groups[0]==Group::Open,"foul pot cannot assign groups");
    }
    {
        Simulation s;s.reset();s.rules.turn=1;s.rules.breaking=false;
        auto aim=s.computerAim();check(std::isfinite(aim.power)&&aim.power>=.2&&aim.power<=.8,"AI returns bounded power");
        check(std::abs(aim.direction.length()-1)<1e-8,"AI returns normalized direction");
        check(aim.pocket>=0&&aim.pocket<6,"AI chooses a pocket");
    }
    // All six real openings accept aligned shots at different powers and angles.
    for(int pocket=0;pocket<6;pocket++) for(double power:{.15,.45,.9}) for(double angle:{-.12,0.0,.12}) {
        auto s=emptyTable();Vec center=s.pockets[pocket];Vec axis=Vec{center.x==0?0.0:std::copysign(1.0,center.x),std::copysign(1.0,center.y)}.unit();
        Vec dir{axis.x*std::cos(angle)-axis.y*std::sin(angle),axis.x*std::sin(angle)+axis.y*std::cos(angle)};
        s.balls[1]=Ball{};s.balls[1].p=center-dir*32;s.balls[0].p=center-dir*65;
        auto preview=s.preview(dir,power,0,0,pocket);
        check(!s.active&&!s.balls[1].pocketed,"preview does not mutate live table");
        if(preview.target!=1||preview.pocket!=pocket) std::cerr<<"Pocket case "<<pocket<<" power "<<power<<" angle "<<angle<<" predicted "<<preview.pocket<<"\n";
        check(preview.target==1&&preview.pocket==pocket,"preview predicts correct aligned pocket");
        s.strike(dir,power,0,0,pocket);finish(s);
        check(s.balls[1].pocketed,"aligned object ball pots in every pocket");
        check((s.balls[1].p-preview.objectPath.back()).length()<1e-7,"predicted pot position matches actual simulation");
    }
    // Relaxed mouths accept small real lateral misses, without attraction or snapping.
    for(int pocket:{1,4}) for(double offset:{-3.0,3.0}) for(double power:{.2,.45,.75}) {
        auto s=emptyTable();const Vec center=s.pockets[pocket];
        const Vec d{0,std::copysign(1.0,center.y)};
        s.balls[1]=Ball{};s.balls[1].p=center-d*32+Vec{offset,0};
        s.balls[0].p=s.balls[1].p-d*30;
        s.strike(d,power,0,0,pocket);finish(s);
        check(s.balls[1].pocketed&&(s.balls[1].p-center).length()<Simulation::DropRadius+.01,"relaxed side pocket accepts 3 cm lateral error at varied powers");
    }
    {
        auto bounce=[](bool jaw,double jawRestitution) {
            auto s=emptyTable();s.physics.pocketJawRestitution=jawRestitution;
            s.balls[0].p={jaw?5.5:30.0,45};s.strike({0,1},.4,0,0,1);
            for(int i=0;i<2400&&s.shot.cushionContacts==0;i++) s.advance(Simulation::Step);
            return s;
        };
        const auto soft=bounce(true,.60),hard=bounce(true,.82);
        check(soft.shot.cushionContacts>0&&hard.shot.cushionContacts>0,"jaw damping fixture hits a physical jaw");
        auto energy=[](const Ball& b) {return b.v.dot(b.v)+.4*Simulation::Radius*Simulation::Radius*b.omega.dot(b.omega);};
        check(energy(soft.balls[0])<energy(hard.balls[0]),"softened jaws lose more collision energy and reduce spit-outs");
        const auto railSoft=bounce(false,.60),railHard=bounce(false,.82);
        check((railSoft.balls[0].v-railHard.balls[0].v).length()<1e-8,"pocket tuning does not change ordinary rail rebound");
    }
    // Frictionless analytic limit: no throw, so the object follows the contact normal.
    for(double power:{.2,.55,1.0}) for(double angle:{-.5,-.25,.25,.5}) {
        auto s=emptyTable();s.balls[1]=Ball{};s.balls[1].p={25,0};
        s.physics.ballFriction=0;
        Vec normal{std::cos(angle),std::sin(angle)};
        Vec ghost=s.balls[1].p-normal*(2*Simulation::Radius);
        s.balls[0].p=ghost-Vec{50,0};s.strike({1,0},power,0,0,2);
        for(int step=0;step<2000&&s.shot.first<0;step++) s.advance(Simulation::Step);
        check(s.shot.first==1,"cut hits intended ball");
        check(s.balls[1].v.unit().dot(normal)>.999999,"cut angle stays accurate across shot powers");
    }
    {
        auto s=emptyTable();s.balls[0].p={30,45};s.strike({0,1},.4,0,0,0);
        for(int i=0;i<30;i++) s.advance(Simulation::Step);
        check(!s.balls[0].pocketed&&s.balls[0].v.y<0,"solid rail reflects rather than admitting balls");
    }
    {
        auto s=emptyTable();s.balls[0].p={5.5,45};s.strike({0,1},.4,0,0,1);
        for(int i=0;i<30;i++) s.advance(Simulation::Step);
        check(!s.balls[0].pocketed&&s.balls[0].v.y<0,"rounded side jaw rejects off-center shot");
    }
    // Stress actual engine-shared solver, rather than a second implementation.
    for(int seed=1;seed<=30;seed++) {
        Simulation s;s.reset();double angle=(seed%7-3)*.015;
        s.strike({std::cos(angle),std::sin(angle)},.2+seed*.025,(seed%3-1)*.8,(seed%5-2)*.4,seed%6);finish(s);
        for(auto ball:s.balls) {
            check(std::isfinite(ball.p.x)&&std::isfinite(ball.p.y),"stress finite positions");
            check(ball.pocketed||(std::abs(ball.p.x)<Simulation::HalfX+10&&std::abs(ball.p.y)<Simulation::HalfY+10),"balls cannot escape through pocket backs");
        }
    }
    std::cout<<"PASS: "<<checks<<" checks\n";
}
