#pragma once
#include <cmath>
#include <cstdint>

namespace gui {
// A critically damped spring in UI units. Sample the previous trajectory
// before changing its destination so a reversal also preserves velocity.
// No integration step, frame rate dependence or reference to game time.
class Motion {
    double value_=0,velocity_=0,target_=0;
    std::uint64_t time_=0;
    bool ready_=false;
public:
    void reset() {ready_=false;}
    bool moving() const {return ready_ && (value_!=target_ || velocity_!=0);}
    float sample(float target,std::uint64_t ms,bool enabled,int settleMs=320) {
        if(!ready_ || !enabled || ms<time_ || settleMs<=0) {
            ready_=true;
            value_=target_=target;velocity_=0;
        } else {
            if(moving()) {
                const double dt=(ms-time_)*.001,omega=8000./settleMs;
                const double distance=value_-target_,slope=velocity_+omega*distance;
                const double decay=std::exp(-omega*dt);
                value_=target_+(distance+slope*dt)*decay;
                velocity_=(velocity_-omega*slope*dt)*decay;
                if(std::abs(value_-target_)<.001 && std::abs(velocity_)<.025) {
                    value_=target_;velocity_=0;
                }
            }
            target_=target;
        }
        time_=ms;
        return float(value_);
    }
};
}
