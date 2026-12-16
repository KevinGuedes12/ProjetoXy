#include "estimator.hpp"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#include <dxgi.h>
#include <bit>
#endif

namespace xy::resources {
std::string Machine::fingerprint() const {
    return cpu+"|"+std::to_string(cores)+"/"+std::to_string(threads)+"|"+gpu+"|"+
        std::to_string(int(total))+"|"+std::to_string(int(vram))+"|"+std::to_string(int(shared));
}
#ifdef _WIN32
static std::string utf8(const wchar_t* value) {
    int n=WideCharToMultiByte(CP_UTF8,0,value,-1,nullptr,0,nullptr,nullptr);
    if(!n) return {};
    std::string result(n,0);
    WideCharToMultiByte(CP_UTF8,0,value,-1,result.data(),n,nullptr,nullptr);
    result.pop_back();
    return result;
}
void refresh(Machine& h,const std::filesystem::path& dir) {
    MEMORYSTATUSEX mem{};
    mem.dwLength=sizeof(mem);
    if(GlobalMemoryStatusEx(&mem)) {
        h.total=mem.ullTotalPhys/MiB;
        h.available=mem.ullAvailPhys/MiB;
    }
    ULARGE_INTEGER free{};
    h.disk_known=GetDiskFreeSpaceExW(dir.c_str(),&free,nullptr,nullptr);
    h.free_disk=free.QuadPart/MiB;
}
Machine probe(const std::filesystem::path& dir) {
    Machine h;
    refresh(h,dir);
    wchar_t name[256]{};
    DWORD bytes=sizeof(name);
    if(RegGetValueW(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
        L"ProcessorNameString",RRF_RT_REG_SZ,nullptr,name,&bytes)==ERROR_SUCCESS) h.cpu=utf8(name);
    DWORD_PTR mask=0,system=0;
    GetProcessAffinityMask(GetCurrentProcess(),&mask,&system);
    h.threads=std::popcount(mask);
    bytes=0;
    GetLogicalProcessorInformation(nullptr,&bytes);
    std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> info(bytes/sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION));
    if(bytes && GetLogicalProcessorInformation(info.data(),&bytes))
        for(const auto& p:info) if(p.Relationship==RelationProcessorCore && (mask&p.ProcessorMask)) ++h.cores;
    IDXGIFactory1* factory=nullptr;
    if(SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1),reinterpret_cast<void**>(&factory)))) {
        IDXGIAdapter1* a=nullptr;
        for(UINT i=0;factory->EnumAdapters1(i,&a)==S_OK;++i) {
            DXGI_ADAPTER_DESC1 d{};
            bool ok=SUCCEEDED(a->GetDesc1(&d)) && !(d.Flags&DXGI_ADAPTER_FLAG_SOFTWARE);
            a->Release();
            if(!ok) continue;
            h.gpu=utf8(d.Description);
            h.vram=d.DedicatedVideoMemory/MiB;
            h.shared=d.SharedSystemMemory/MiB;
            h.integrated=h.vram<=512 && h.shared>h.vram;
            break;
        }
        factory->Release();
    }
    return h;
}
double working_set(bool peak) {
    PROCESS_MEMORY_COUNTERS x{};
    if(!GetProcessMemoryInfo(GetCurrentProcess(),&x,sizeof(x))) return 0;
    return (peak ? x.PeakWorkingSetSize : x.WorkingSetSize)/MiB;
}
#else
void refresh(Machine&,const std::filesystem::path&) {}
Machine probe(const std::filesystem::path&) { return {}; }
double working_set(bool) {return 0;}
#endif
}
