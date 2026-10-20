#include "BilliardsCore.h"
#include <algorithm>
#include <limits>

namespace NBPool {
namespace {
constexpr int RackIds[15]={1,9,2,10,8,3,11,4,12,5,6,13,7,14,15};
Vec rackPosition(int row,int column) {
    // A touching rack transmits the first compression through all adjacent balls.
    return {50+row*Simulation::Radius*std::sqrt(3.0),
            (column-row*.5)*Simulation::Radius*2};
}
}
const std::array<Cushion,6>& Simulation::straightCushions() {
    static const auto result=[] {
        std::array<Cushion,6> c{};int n=0;
        const double corner=(PocketWidth+2*JawRadius)/std::sqrt(2.0)-JawRadius;
        for(double y:{-1.0,1.0}) for(double x:{-1.0,1.0})
            c[n++]={{x*(PocketWidth*.5+MiddleJawRadius),y*(HalfY+JawRadius)},
                    {x*(HalfX-corner),y*(HalfY+JawRadius)},JawRadius};
        for(double x:{-1.0,1.0}) c[n++]={{x*(HalfX+JawRadius),-HalfY+corner},
                                                       {x*(HalfX+JawRadius),HalfY-corner},JawRadius};
        return c;
    }();
    return result;
}
const std::array<std::vector<Vec>,4>& Simulation::middleJawCurves() {
    static const auto result=[] {
        std::array<std::vector<Vec>,4> curves;int n=0;
        for(double y:{-1.0,1.0}) for(double x:{-1.0,1.0}) {
            auto& curve=curves[n++];
            for(int i=0;i<=24;i++) {
                double t=i*std::acos(-1.0)/48;
                curve.push_back({x*(PocketWidth*.5+MiddleJawRadius*(1-std::sin(t))),
                                 y*(HalfY+MiddleJawDepth*(1-std::cos(t)))});
            }
        }
        return curves;
    }();
    return result;
}
const std::vector<Cushion>& Simulation::cushions() {
    static const auto result=[] {
        const auto& rails=straightCushions();
        std::vector<Cushion> c(rails.begin(),rails.end());
        for(const auto& curve:middleJawCurves())
            for(size_t i=1;i<curve.size();i++) c.push_back({curve[i-1],curve[i],0});
        return c;
    }();
    return result;
}
namespace {
double circleTime(Vec p,Vec v,Vec center,double radius,double limit) {
    Vec d=p-center;double a=v.dot(v),b=d.dot(v),c=d.dot(d)-radius*radius;
    if(a<1e-12||b>=0) return limit+1;
    if(c<=1e-8) return 0;
    double disc=b*b-a*c;if(disc<0) return limit+1;
    double t=(-b-std::sqrt(disc))/a;
    return t>=0&&t<=limit?t:limit+1;
}
double cushionTime(Vec p,Vec v,const Cushion& c,double limit,Vec& normal,bool* pocketJaw=nullptr) {
    double best=limit+1,r=Simulation::Radius+c.radius;
    for(Vec end:{c.a,c.b}) {
        double t=circleTime(p,v,end,r,limit);
        if(t<best) {best=t;normal=(p+v*t-end).unit();if(pocketJaw) *pocketJaw=true;}
    }
    Vec axis=(c.b-c.a).unit(),n{-axis.y,axis.x};double length=(c.b-c.a).length();
    for(double sign:{-1.0,1.0}) {
        Vec outward=n*sign;double velocity=v.dot(outward);
        if(velocity>=-1e-9) continue;
        double distance=(p-c.a).dot(outward);
        if(distance<0) continue;
        double t=std::max(0.0,(r-distance)/velocity);
        double along=(p+v*t-c.a).dot(axis);
        if(t<=limit&&t<best&&along>=0&&along<=length) {best=t;normal=outward;if(pocketJaw) *pocketJaw=c.radius==0;}
    }
    return best;
}
}
static Group group(int n) { return n>=1&&n<=7?Group::Low:n>=9&&n<=15?Group::High:Group::Open; }
static int remaining(Group g,const std::array<Ball,16>& balls) {
    int count=0; for(int i=1;i<16;i++) if(group(i)==g && i!=8 && !balls[i].pocketed) ++count; return count;
}
bool Rules::legal(int id,const std::array<Ball,16>& balls) const {
    if(id<1||id>15||balls[id].pocketed) return false;
    Group g=groups[turn];
    if(g==Group::Open) return id!=8;
    return remaining(g,balls)==0?id==8:group(id)==g;
}
Outcome Rules::resolve(const Shot& s,const std::array<Ball,16>& balls) {
    Outcome out;
    auto before=balls; for(int i=0;i<16;i++) before[i].pocketed=s.before[i];
    const bool black=std::find(s.potted.begin(),s.potted.end(),8)!=s.potted.end();
    const bool objectPotted=std::any_of(s.potted.begin(),s.potted.end(),[](int n){return n>0;});
    out.foul=s.scratch||s.first<1||!legal(s.first,before)||(!objectPotted&&!s.railAfterContact);
    // Prototype break policy is deliberately simpler than tournament Heyball.
    // A black on the break re-racks. The breaker repeats unless also scratched.
    if(s.breakShot&&black) {
        out.rerack=true; if(s.scratch) turn=1-turn;
        out.message="8 on break: re-rack"; message=out.message; return out;
    }
    if(black) {
        bool ready=groups[turn]!=Group::Open && remaining(groups[turn],before)==0;
        winner=(ready&&!out.foul&&s.calledPocket==s.blackPocket)?turn:1-turn;
        out.winner=winner; out.message=winner==0?"You win the rack":"Computer wins the rack";
        message=out.message; ballInHand=false; return out;
    }
    breaking=false;
    if(!out.foul&&!s.breakShot&&groups[turn]==Group::Open) {
        for(int id:s.potted) if(group(id)!=Group::Open&&group(id)==group(s.first)) {
            groups[turn]=group(id); groups[1-turn]=group(id)==Group::Low?Group::High:Group::Low; break;
        }
    }
    bool own=false;
    for(int id:s.potted) if(id>0&&id!=8&&(groups[turn]==Group::Open||group(id)==groups[turn])) own=true;
    out.keepTurn=!out.foul&&own;
    if(!out.keepTurn) turn=1-turn;
    ballInHand=out.foul;
    out.message=out.foul?"Foul: opponent has ball in hand":out.keepTurn?"Pocketed: shoot again":"Turn changes";
    message=out.message; return out;
}
void Simulation::reset() {
    balls={}; rules=Rules{}; active=false; accumulator=settled=0;
    balls[0].p={-63.5,0};
    int n=0;
    for(int row=0;row<5;row++) for(int j=0;j<=row;j++) {
        balls[RackIds[n++]].p=rackPosition(row,j);
    }
}
bool Simulation::isRacked() const {
    int n=0;
    for(int row=0;row<5;row++) for(int j=0;j<=row;j++) {
        const auto& b=balls[RackIds[n++]];
        if(b.pocketed||(b.p-rackPosition(row,j)).length()>.05) return false;
    }
    return true;
}
bool Simulation::strike(Vec d,double power,double side,double follow,int pocket) {
    if(active||rules.winner!=-1||rules.ballInHand||balls[0].pocketed) return false;
    shot=Shot{}; shot.breakShot=rules.breaking; shot.calledPocket=std::clamp(pocket,0,5);
    // Recognize an intact practice rack as well as the match-opening break.
    shot.breakBoost=rules.breaking||isRacked();
    for(int i=0;i<16;i++) {shot.before[i]=balls[i].pocketed;shot.startPositions[i]=balls[i].p;}
    // cm/s: a full break reaches 14 m/s; ordinary shots retain their 7 m/s cap.
    balls[0].v=d.unit()*(40+std::clamp(power,0.0,1.0)*(shot.breakBoost?1360:660));
    balls[0].side=std::clamp(side,-1.0,1.0);
    balls[0].follow=std::clamp(follow,-1.0,1.0);
    double tip=std::hypot(balls[0].side,balls[0].follow);
    if(tip>1) {balls[0].side/=tip;balls[0].follow/=tip;}
    const double offset=physics.maxTipOffset*std::min(tip,1.0);
    const double massTerm=1+physics.ballMass/physics.cueMass;
    balls[0].v=balls[0].v*(massTerm/(massTerm+2.5*offset*offset));
    // A horizontal cue impulse at a bounded tip offset creates angular momentum.
    // I = 2/5 m R^2. Center-ball starts sliding, not artificially rolling.
    const Vec axis=d.unit();const double angular=2.5*physics.maxTipOffset*balls[0].v.length()/Radius;
    balls[0].omega+=Vec3{-axis.y*angular*balls[0].follow,
                         axis.x*angular*balls[0].follow,-angular*balls[0].side};
    active=true; accumulator=settled=0; return true;
}
bool Simulation::placeCue(Vec p) {
    if(active||!rules.ballInHand||!canPlaceCue(p)) return false;
    balls[0]=Ball{};balls[0].p=p;rules.ballInHand=false;
    rules.message="Ball placed: aim and shoot";return true;
}
bool Simulation::canPlaceCue(Vec p) const {
    if(!std::isfinite(p.x)||!std::isfinite(p.y)||std::abs(p.x)>HalfX-Radius||std::abs(p.y)>HalfY-Radius) return false;
    for(int i=1;i<16;i++) if(!balls[i].pocketed&&(p-balls[i].p).length()<Radius*2+.05) return false;
    for(auto pocket:pockets) if((p-pocket).length()<6) return false;
    return true;
}
std::optional<Vec> Simulation::suggestCuePlacement(Vec preferred) const {
    if(canPlaceCue(preferred)) return preferred;
    std::optional<Vec> best;double score=std::numeric_limits<double>::infinity();
    for(double x=-HalfX+Radius+.1;x<HalfX-Radius;x+=4) for(double y=-HalfY+Radius+.1;y<HalfY-Radius;y+=4) {
        Vec p{x,y};double distance=(p-preferred).dot(p-preferred);
        if(distance<score&&canPlaceCue(p)) {best=p;score=distance;}
    }
    return best;
}
bool Simulation::advance(double dt) {
    // Pure vertical spin can finish decaying visually without delaying the next turn.
    if(!active) {for(auto& b:balls) if(!b.pocketed) cloth(b,std::clamp(dt,0.0,.1));return false;}
    accumulator+=std::clamp(dt,0.0,.1);
    while(accumulator>=Step) {
        step(); accumulator-=Step;
        bool moving=false; for(auto& b:balls) if(!b.pocketed&&(b.v.length()>.3||std::hypot(b.omega.x,b.omega.y)*Radius>.3)) moving=true;
        settled=moving?0:settled+Step;
        if(settled>.35) {
            active=false;
            for(auto& b:balls) {b.v={};b.omega.x=b.omega.y=0;b.side=0;b.follow=0;}
            Outcome result=rules.resolve(shot,balls);
            if(result.rerack) {int next=rules.turn; reset();rules.turn=next;rules.message=result.message;}
            return true;
        }
    }
    return false;
}
void Simulation::step() {
    shot.elapsed+=Step;
    for(auto& b:balls) if(!b.pocketed) cloth(b,Step*.5);
    // Resolve the earliest time of impact, including rounded jaws and drop holes.
    // Moving first and separating overlapping balls changes cut angles at high power.
    double left=Step;
    for(int event=0;left>1e-9&&event<128;event++) {
        double next=left;int kind=-1,first=-1,second=-1;Vec hitNormal;bool hitJaw=false;
        for(int i=0;i<16;i++) if(!balls[i].pocketed) {
            const auto& a=balls[i];
            for(int j=i+1;j<16;j++) if(!balls[j].pocketed) {
                double t=circleTime(a.p,a.v-balls[j].v,balls[j].p,2*Radius,left);
                if(t<next) {next=t;kind=0;first=i;second=j;}
            }
            for(const auto& c:cushions()) {
                Vec normal;bool jaw=false;double t=cushionTime(a.p,a.v,c,left,normal,&jaw);
                if(t<next) {next=t;kind=1;first=i;hitNormal=normal;hitJaw=jaw;}
            }
            for(int p=0;p<6;p++) {
                double t=(a.p-pockets[p]).length()<DropRadius?0:circleTime(a.p,a.v,pockets[p],DropRadius,left);
                if(t<next) {next=t;kind=2;first=i;second=p;}
            }
        }
        for(int i=0;i<16;i++) if(!balls[i].pocketed) {
            auto& b=balls[i];b.p+=b.v*next;
            shot.maxDisplacement[i]=std::max(shot.maxDisplacement[i],(b.p-shot.startPositions[i]).length());
        }
        left-=next;
        if(kind<0) break;
        auto& a=balls[first];
        if(kind==2) {
            a.pocketed=true;a.v={};a.omega={};shot.potted.push_back(first);
            if(first==0) shot.scratch=true;
            if(first==8) shot.blackPocket=second;
        } else if(kind==1) {
            ++shot.cushionContacts;
            collideCushion(a,hitNormal,hitJaw);
            if(shot.firstCushionTime<0) {shot.firstCushionTime=shot.elapsed-left;shot.firstCushionVelocity=a.v;}
            a.p+=hitNormal*.00001;
            if(shot.first>=1) shot.railAfterContact=true;
        } else {
            ++shot.ballContacts;
            auto& b=balls[second];Vec n=(b.p-a.p).unit();
            collideBalls(a,b,n);
            a.p+=n*(-.000005);b.p+=n*.000005;
            if(first==0&&shot.first==-1) {
                shot.first=second;shot.firstContactTime=shot.elapsed-left;
            }
        }
    }
    if(left>1e-9) ++shot.collisionLimitHits;
    for(auto& b:balls) if(!b.pocketed) cloth(b,Step*.5);
}
void Simulation::cloth(Ball& b,double dt) {
    const Vec3 before=b.omega;
    const Vec slip{b.v.x-Radius*b.omega.y,b.v.y+Radius*b.omega.x};
    const double speed=slip.length(),decel=physics.slidingFriction*physics.gravity;
    double remaining=dt;
    if(speed>1e-7&&decel>0) {
        const double duration=std::min(dt,speed/(3.5*decel));
        const Vec dv=slip*(-decel*duration/speed);
        b.v+=dv;b.omega+=Vec3{2.5*dv.y/Radius,-2.5*dv.x/Radius,0};
        remaining-=duration;
        if(remaining>1e-10) {b.omega.x=-b.v.y/Radius;b.omega.y=b.v.x/Radius;}
    }
    if(speed<=1e-7||(remaining>1e-10&&decel>0)) {
        const double v=b.v.length();
        if(v>0) b.v=b.v*(std::max(0.0,v-physics.rollingFriction*physics.gravity*remaining)/v);
        if(speed<=1e-7||decel>0) {b.omega.x=-b.v.y/Radius;b.omega.y=b.v.x/Radius;}
    }
    const double spinDrop=2.5*physics.spinFriction*physics.gravity*dt/Radius;
    b.omega.z=std::copysign(std::max(0.0,std::abs(b.omega.z)-spinDrop),b.omega.z);
    b.orientation.rotate((before+b.omega)*.5,dt);
}
void Simulation::collideBalls(Ball& a,Ball& b,Vec normal) {
    const Vec3 n{normal.x,normal.y,0},relative{a.v.x-b.v.x,a.v.y-b.v.y,0};
    const double closing=relative.dot(n);if(closing<=0) return;
    const double jn=(1+physics.ballRestitution)*closing*.5;
    const Vec3 surface=relative+(a.omega+b.omega).cross(n)*Radius;
    const Vec3 tangent=surface-n*surface.dot(n);
    Vec3 jt{-tangent.x/7,-tangent.y/7,-tangent.z/5};
    // Smooth speed-dependent Coulomb coefficient: clean balls throw less at high slip speed.
    const double mu=physics.ballFriction*(.35+.65*std::exp(-tangent.length()/100));
    const double bound=mu*jn;if(jt.length()>bound&&jt.length()>0) jt=jt*(bound/jt.length());
    const Vec3 impulse=n*(-jn)+jt;
    a.v+={impulse.x,impulse.y};b.v+={-impulse.x,-impulse.y};
    const Vec3 dw=n.cross(jt)*(2.5/Radius);
    a.omega+=dw;b.omega+=dw;
}
void Simulation::collideCushion(Ball& b,Vec normal,bool pocketJaw) {
    const double incoming=-b.v.dot(normal);if(incoming<=0) return;
    const double s=std::clamp(physics.cushionNoseAboveCenter,0.0,.4),c=std::sqrt(1-s*s);
    const Vec3 t{-normal.y,normal.x,0},u{normal.x*s,normal.y*s,c};
    const Vec3 r{-Radius*c*normal.x,-Radius*c*normal.y,Radius*s};
    const double restitution=pocketJaw?physics.pocketJawRestitution:physics.cushionRestitution;
    const double jn=(1+restitution)*incoming;
    b.v+=normal*jn;
    const Vec3 surface=Vec3{b.v.x,b.v.y,0}+b.omega.cross(r);
    Vec3 jt=t*(-surface.dot(t)/3.5)+u*(-surface.dot(u)/(2.5+s*s));
    const double bound=physics.cushionFriction*jn/c;
    if(jt.length()>bound&&jt.length()>0) jt=jt*(bound/jt.length());
    b.v+={jt.x,jt.y};b.omega+=r.cross(jt)*(2.5/(Radius*Radius));
}
AimGuide Simulation::aimGuide(Vec direction,double power,double side,double follow) const {
    AimGuide out;
    if(active||balls[0].pocketed||!std::isfinite(direction.x)||!std::isfinite(direction.y)||direction.length()<1e-9) return out;
    const Vec d=direction.unit(),origin=balls[0].p;
    // Only first contact is drawn. Short object direction uses the same spin/friction
    // impulse as gameplay, without adding banks or pot-probability colors.
    auto trace=[&](Vec p,Vec v,int ignore,double limit,int& target) {
        double nearest=limit;target=-1;
        if(std::abs(v.x)>1e-9) {
            double t=((v.x>0?HalfX-Radius:-HalfX+Radius)-p.x)/v.x;
            if(t>=0) nearest=std::min(nearest,t);
        }
        if(std::abs(v.y)>1e-9) {
            double t=((v.y>0?HalfY-Radius:-HalfY+Radius)-p.y)/v.y;
            if(t>=0) nearest=std::min(nearest,t);
        }
        for(const auto& c:cushions()) {
            Vec normal;double t=cushionTime(p,v,c,nearest,normal);
            if(t<nearest) nearest=t;
        }
        for(int i=1;i<16;i++) if(i!=ignore&&!balls[i].pocketed) {
            double t=circleTime(p,v,balls[i].p,2*Radius,nearest);
            if(t<nearest) {nearest=t;target=i;}
        }
        return nearest;
    };
    const double travel=trace(origin,d,0,600,out.target);
    out.start=origin+d*std::min(Radius*1.05,travel);
    out.end=origin+d*travel;out.valid=true;
    if(out.target>0) {
        const Vec p=balls[out.target].p;Vec n=(p-out.end).unit();int next=-1;
        Simulation forecast=*this;
        if(forecast.strike(d,power,side,follow,0)) {
            auto& cue=forecast.balls[0];double distance=0,time=0;
            for(int i=0;i<2400&&distance<travel;i++) {
                forecast.cloth(cue,Step*.5);
                const double delta=cue.v.dot(d)*Step;
                if(delta<1e-8) break;
                distance+=delta;time+=Step;forecast.cloth(cue,Step*.5);
            }
            if(distance>=travel) {
                auto object=balls[out.target];forecast.cloth(object,time);
                forecast.collideBalls(cue,object,n);
                if(object.v.length()>1e-8) n=object.v.unit();
            }
        }
        const double length=trace(p,n,out.target,32,next);
        out.objectStart=p+n*Radius;
        out.objectEnd=p+n*length;
        out.objectLine=length>Radius+.1;
    }
    return out;
}
ShotPreview Simulation::preview(Vec d,double power,double side,double follow,int pocket) const {
    Simulation copy=*this;ShotPreview out;
    if(!copy.strike(d,power,side,follow,pocket)) return out;
    out.cuePath.push_back(copy.balls[0].p);
    for(int frame=0;frame<1800&&copy.active;frame++) {
        copy.advance(1.0/60);
        if(out.target<0) {
            out.cuePath.push_back(copy.balls[0].p);
            if(copy.shot.first>=1) {out.target=copy.shot.first;out.objectPath.push_back(balls[out.target].p);}
        }
        if(out.target>=1) {
            out.objectPath.push_back(copy.balls[out.target].p);
            if(copy.balls[out.target].pocketed) {
                for(int p=0;p<6;p++) if((copy.balls[out.target].p-pockets[p]).length()<=DropRadius+.001) out.pocket=p;
                out.completed=true;return out;
            }
        }
    }
    out.completed=!copy.active;return out;
}
bool Simulation::segmentClear(Vec a,Vec b,int ia,int ib) const {
    Vec d=b-a;double length2=d.dot(d);if(length2<1e-8) return true;
    for(int i=0;i<16;i++) if(i!=ia&&i!=ib&&!balls[i].pocketed) {
        double t=std::clamp((balls[i].p-a).dot(d)/length2,0.0,1.0);
        if((balls[i].p-(a+d*t)).length()<Radius*2.02) return false;
    }
    return true;
}
Aim Simulation::computerAim() const {
    Aim best;double bestScore=-std::numeric_limits<double>::infinity();
    for(int i=1;i<16;i++) if(rules.legal(i,balls)) for(int p=0;p<6;p++) {
        Vec exit=(pockets[p]-balls[i].p).unit();Vec ghost=balls[i].p-exit*(Radius*2);
        Vec in=(ghost-balls[0].p).unit();double alignment=in.dot(exit);
        bool clear=segmentClear(balls[0].p,ghost,0,i)&&segmentClear(balls[i].p,pockets[p],i,0);
        double distance=(ghost-balls[0].p).length()+(pockets[p]-balls[i].p).length();
        double score=alignment*3-distance/500+(clear?4:0);
        if(score>bestScore) {bestScore=score;best.direction=in;best.power=std::clamp(.18+distance/850,.2,.8);best.pocket=p;}
    }
    if(rules.breaking) {best.direction={1,0};best.power=.95;}
    return best;
}
}
