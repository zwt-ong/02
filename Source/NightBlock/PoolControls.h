#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include "BilliardsCore.h"

namespace NBPool {
enum class TipPreset {Center,Follow,Draw,Left,Right};
inline Vec selectedTip(TipPreset preset) {
    switch(preset) {
    case TipPreset::Follow:return {0,1};
    case TipPreset::Draw:return {0,-1};
    case TipPreset::Left:return {-1,0};
    case TipPreset::Right:return {1,0};
    default:return {};
    }
}
inline Vec adjustTip(Vec tip,double mouseX,double mouseY) {
    tip+={mouseX*.012,mouseY*.012};
    const double length=tip.length();if(length>1) tip=tip*(1/length);
    return tip;
}
inline Vec placementDelta(Vec right,Vec up,double horizontal,double vertical,double dt,bool fine=false) {
    if(!std::isfinite(dt)||dt<=0) return {};
    Vec direction=right.unit()*horizontal+up.unit()*vertical;
    const double length=direction.length();
    if(length>1) direction=direction*(1/length);
    return direction*((fine?10.0:45.0)*std::min(dt,.1));
}
// Hold LMB to charge, release once to shoot. No mouse-distance or speed term.
struct CueCharge {
    static constexpr double FullChargeSeconds=2.0, MinimumPower=.05;
    double elapsed=0;
    bool held=false;
    void reset() { elapsed=0;held=false; }
    void begin() { elapsed=0;held=true; }
    void advance(double dt) {
        if(held&&std::isfinite(dt)&&dt>0) elapsed=std::min(FullChargeSeconds,elapsed+dt);
    }
    double power() const { return std::clamp(elapsed/FullChargeSeconds,MinimumPower,1.0); }
    std::optional<double> release() {
        if(!held) return {};
        held=false;return power();
    }
};
}
