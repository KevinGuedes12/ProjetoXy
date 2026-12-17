#include "engine/chemistry/biochemistry.hpp"
#include "engine/resources/estimator.hpp"
#include <iostream>
#include <iomanip>
#include <chrono>
#include <algorithm>
using namespace xy::chemistry::bio;
using Clock=std::chrono::steady_clock;
void catalog() {
    std::cout<<"ID\tEspécie\tFórmula\tCarga\tg/mol\tClasse\tΔfH J/mol\tLimite estimado mol/L\tEstado de referência\tFonte de ΔfH\tComposição (Z:átomos)\n";
    for(auto& m:molecules()){
        std::cout<<m.id<<'\t'<<m.name<<'\t'<<m.formula<<'\t'<<m.charge<<'\t'<<std::setprecision(9)<<1000*m.molar_kg<<'\t'<<m.group<<'\t';
        if(m.formation)std::cout<<*m.formation;else std::cout<<"?";
        std::cout<<'\t';
        if(m.solubility)std::cout<<m.solubility;else std::cout<<"?";
        std::cout<<'\t'<<m.reference_phase<<'\t'<<(m.formation?m.source:"")<<'\t';
        for(auto atom:m.atoms) if(atom.element)std::cout<<unsigned(atom.element)<<':'<<unsigned(atom.count)<<' ';
        std::cout<<'\n';
    }
}
void reactions() {
    std::cout<<"ID\tVia\tCatalisador\tΔG7 kJ/mol\tΔH kJ/mol\tEa kJ/mol\tkcat /s\tpHótimo\te-\tCondição\tEstequiometria ν×ID\n";
    for(auto& r:rules()){
        std::cout<<r.id<<'\t'<<r.name<<'\t'<<r.catalyst<<'\t'<<r.g7<<'\t'<<r.h<<'\t'<<r.activation<<'\t'<<r.turnover
            <<'\t'<<r.optimal_ph<<'\t'<<r.electrons<<'\t'<<(r.requires_coupling?"bloqueada":"catalisada")<<'\t';
        for(auto [id,n]:r.terms)std::cout<<(n>0?"+":"")<<n<<"×"<<id<<' ';
        std::cout<<'\n';
    }
}
int main(int argc,char** argv) {
    if(argc!=2) return 1;
    if(std::string_view(argv[1])=="catalog"){catalog();return 0;}
    if(std::string_view(argv[1])=="rules"){reactions();return 0;}
    const int n=std::stoi(argv[1]);
    Lab lab;
    auto rss=xy::resources::working_set(true);
    for(int i=0;i<n;++i){
        auto v=lab.create(1,295+i%12,6.6+.1*(i%10));
        for(auto code:{glucose,adp,pi,nad}) lab.add(v,code,.01);
        lab.configure(v,glycolysis,1e-5,true);lab.configure(v,fermentation,4e-6,true);
    }
    lab.run(true);
    lab.update(.25);
    std::vector<double> timings;
    for(int trial=0;trial<11;++trial) {
        auto start=Clock::now();
        lab.update(.25);
        timings.push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());
    }
    auto total=xy::resources::working_set(true);
    std::sort(timings.begin(),timings.end());
    auto a=lab.audit();
    std::cout<<"active="<<lab.active()<<" median_ms="<<timings[5]<<" min="<<timings.front()<<" max="<<timings.back()
        <<" rss_MiB="<<total<<" delta="<<total-rss<<" ATP="<<a.atp_out<<" valid="<<a.valid<<'\n';
    return !(lab.active()==unsigned(n) && a.valid && a.atp_out>0);
}
