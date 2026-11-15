#include <cassert>
#include "auto_lap_rail_contact.hpp"
int main()
{
    using namespace AutoLapRailContact;
    constexpr int32_t u = 1 << 16;
    Vehicle a{}, b{};
    Push(a, 10*u, 0, 2*u, 0);
    Push(b, -10*u, 0, -2*u, 0);
    assert(a.offsetX == 10*u && b.offsetX == -10*u);
    Advance(a); Advance(b);
    assert(a.offsetX > 10*u && b.offsetX < -10*u);
    for (int i = 0; i < 400; ++i) { Advance(a); Advance(b); }
    assert(a.offsetX < u && b.offsetX > -u);
    Push(a, 1000*u, 0, 100*u, 0);
    assert(a.offsetX <= 96*u && a.velocityX <= 6*u);
    AutoLapCarContactPolicy::Pose p{}, n{};
    n.xRaw = 200*u;
    assert(!AutoLapCarContactPolicy::Resolve(p,n,0,0,0,0,true).contact);
    n.xRaw = 30*u;
    assert(AutoLapCarContactPolicy::Resolve(p,n,0,0,0,0,true).contact);
}
