#include "engine/simulation/simulation.hpp"
#include "engine/resources/estimator.hpp"
#include <chrono>
#include <iostream>
using namespace xy;
int main(){
    WorldConfig c;c.grid={256,256,32,10};c.seed=425729344589ull;
    World w(c);
    for(int n=0;n<7;++n) {
        Simulation s(PhysicalTerrain(w),{60,600},{},&w);
        s.clock().turbo(true);s.clock().start();
        auto start=std::chrono::steady_clock::now();
        while(s.clock().state().ticks<432000) s.process_due(432000);
        auto dt=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
        auto r=s.water().totals(s.air());
        std::cout<<"sample="<<n<<" seconds="<<dt<<" tps="<<432000/dt<<" ram="<<resources::working_set()
            <<" water="<<r.natural()<<" energy="<<r.energy<<std::endl;
    }
}
