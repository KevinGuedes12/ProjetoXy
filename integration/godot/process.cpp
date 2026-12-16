#include "process.hpp"
#include <chrono>
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif
std::pair<double,double> process_usage() {
#ifdef _WIN32
    using Clock=std::chrono::steady_clock;
    static thread_local auto last=Clock::time_point{};
    static thread_local double seconds{},cpu{},mib{-1};
    auto now=Clock::now();
    double dt=std::chrono::duration<double>(now-last).count();
    if(dt>=.45) {
        auto p=GetCurrentProcess();
        FILETIME a,b,k,u;
        PROCESS_MEMORY_COUNTERS m{};
        if(!GetProcessTimes(p,&a,&b,&k,&u) || !GetProcessMemoryInfo(p,&m,sizeof(m))) return {-1,-1};
        auto time=[](FILETIME f) {return (4294967296.*f.dwHighDateTime+f.dwLowDateTime)*1.e-7;};
        double total=time(k)+time(u);
        cpu=last==Clock::time_point{} ? -1 : 100.*(total-seconds)/dt;
        mib=m.WorkingSetSize/1048576.;
        seconds=total; last=now;
    }
    return {cpu,mib};
#else
    return {-1,-1};
#endif
}
