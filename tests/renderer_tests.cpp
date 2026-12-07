// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include "Reactor.h"
#include <algorithm>
#include <iostream>
#include <vector>
#include <cstdlib>
void check(bool ok,const char* why) { if(!ok) {std::cerr<<why<<'\n'; std::exit(1);} }
int main() {
    arc::Reactor r;
    std::vector<uint16_t> a(135*240+2,0xF81F),b(a.size()),c(a.size());
    check(!r.render(a.data()+1,135*240,0),"Uninitialized renderer");
    check(!r.begin(0,240) && !r.begin(321,240),"Dimension validation");
    check(r.begin(135,240),"Allocation");
    check(!r.render(nullptr,135*240,0),"Null destination");
    check(!r.render(a.data()+1,135*240-1,0),"Short destination");
    check(r.render(a.data()+1,135*240,0),"First frame");
    check(a.front()==0xF81F && a.back()==0xF81F,"Buffer bounds");
    r.render(b.data(),135*240,6000);
    check(std::equal(b.begin(),b.begin()+135*240,a.begin()+1),"Exact six-second loop");
    r.render(c.data(),135*240,6800);
    check(!std::equal(c.begin(),c.begin()+135*240,b.begin()),"Animation changes");
    arc::Reactor baseline;
    check(baseline.begin(135,240),"Baseline allocation");
    baseline.render(c.data(),135*240,0);
    baseline.render(c.data(),135*240,7700);
    r.surge(6800); r.render(b.data(),135*240,7700);
    check(!std::equal(c.begin(),c.begin()+135*240,b.begin()),"Surge changes the same-time frame");
    // Both paths must agree after the envelope has finished.
    baseline.render(c.data(),135*240,9000); r.render(b.data(),135*240,9000);
    check(std::equal(c.begin(),c.begin()+135*240,b.begin()),"Surge returns to baseline");
    check(r.begin(135,240) && baseline.begin(135,240),"Clock reset");
    r.setQuiet(true);
    r.render(b.data(),135*240,0); baseline.render(c.data(),135*240,0);
    r.render(b.data(),135*240,4000); baseline.render(c.data(),135*240,1000);
    // The label differs in quiet mode; compare only the reactor area.
    check(std::equal(b.begin()+52*135,b.begin()+187*135,c.begin()+52*135),"Quarter-speed phase");
    check(r.begin(80,160),"Small display");
    check(baseline.begin(80,160),"Small baseline");
    r.render(b.data(),135*240,0xFFFFFF00u); r.render(b.data(),135*240,100);
    baseline.render(c.data(),135*240,0); baseline.render(c.data(),135*240,356);
    check(std::equal(b.begin(),b.begin()+80*160,c.begin()),"Clock wraparound preserves phase");
    check(r.begin(135,135),"Square display");
    check(r.render(b.data(),135*240,0),"Square rendering");
    std::cout<<"Renderer contracts passed\n";
}
