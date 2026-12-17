#include "engine/chemistry/biochemistry.hpp"
#include <algorithm>
#include <stdexcept>

namespace xy::chemistry::bio {
namespace {
void decode(Molecule& m) {
    auto formula=m.formula;
    unsigned index=0;
    while(!formula.empty()) {
        const auto letter=formula.substr(0,formula.size()>1 && formula[1]>='a' && formula[1]<='z' ? 2:1);
        auto it=std::ranges::find(elements(),letter,&Element::symbol);
        if(it==elements().end() || index>=m.atoms.size()) throw std::logic_error("Invalid biochemical formula");
        formula.remove_prefix(letter.size());
        unsigned n=0;
        while(!formula.empty() && formula.front()>='0' && formula.front()<='9') {
            n=n*10+formula.front()-'0';
            formula.remove_prefix(1);
        }
        if(n>255) throw std::logic_error("Invalid atom count");
        if(!n) n=1;
        m.atoms[index++]={it->number,std::uint8_t(n)};
        m.molar_kg+=it->model_g_mol*n*.001;
    }
}
}
std::span<const Molecule> molecules() {
    static const auto catalog=[] {
        std::vector<Molecule> out;
        for(auto& s:species_catalog()) {
            Molecule m{Code(s.id),s.name,s.formula,s.id==SpeciesId::glucose?"Carboidrato":"Catálogo XY",
                s.charge,{},s.molar_kg,s.formation_j_mol,0,s.formation_j_mol?"XY / química":"",s.reference};
            std::copy(s.atoms.begin(),s.atoms.end(),m.atoms.begin());
            out.push_back(m);
        }
#define XY_MOLECULE(key,id,name,formula,z,group) \
        out.push_back({id,name,formula,group,z,{},0,{},0});decode(out.back());
#include "engine/chemistry/bio_molecules.inc"
#undef XY_MOLECULE
        for(auto& m:out) {
            // Pure-phase data are metadata, never a substitute for aqueous ΔG.
            auto known=[&](double j,std::string_view phase,std::string_view source) {
                m.formation=j;m.reference_phase=phase;m.source=source;
            };
            switch(m.id) {
                case gly: known(-527500,"sólido","https://webbook.nist.gov/cgi/cbook.cgi?ID=C56406&Mask=2");break;
                case glycerol: known(-669600,"líquido","https://webbook.nist.gov/cgi/cbook.cgi?ID=C56815&Mask=2");break;
                case ethanol: known(-276000,"líquido","https://webbook.nist.gov/cgi/cbook.cgi?ID=C64175&Mask=2");break;
                case urea: known(-333110,"sólido","https://webbook.nist.gov/cgi/cbook.cgi?ID=C57136&Mask=2");break;
                case sucrose: known(-2221200,"sólido","https://webbook.nist.gov/cgi/cbook.cgi?ID=C57501&Mask=2");break;
                default: break;
            }
            if(m.id==palmitate || m.id==oleate || m.id==stearate) m.solubility=.0001;
            if(m.id==dppc || m.id==dppe) m.solubility=.000001;
        }
        return out;
    }();
    return catalog;
}
const Molecule* molecule(Code id) {
    static const auto lookup=[] {
        std::array<const Molecule*,256> table{};
        for(auto& m:molecules()) {
            if(!m.id || m.id>=table.size() || table[m.id]) throw std::logic_error("Duplicate biochemical ID");
            table[m.id]=&m;
        }
        return table;
    }();
    return id<lookup.size()?lookup[id]:nullptr;
}
bool balanced(const Rule& r) {
    std::array<int,element_count+1> residual{};
    int z=0;
    if(r.terms.empty()) return false;
    for(auto [id,nu]:r.terms) {
        auto m=molecule(id);
        if(!m || !nu || nu>1000 || nu< -1000) return false;
        z+=nu*m->charge;
        for(auto atom:m->atoms) residual[atom.element]+=nu*atom.count;
    }
    return !z && std::ranges::all_of(residual,[](int n){return n==0;});
}
std::span<const Polymer> polymers() {
    static constexpr Code amino[]{gly,gly},nucleotides[]{amp,amp};
    static constexpr Polymer list[]{
        {glycylglycine,Bond::peptide,amino,peptide,peptidase},
        {papa,Bond::phosphodiester,nucleotides,polymerize,depolymerize}
    };
    return list;
}
std::span<const Rule> rules() {
    // Explicit ionic microstates. Negative terms are consumed. Paired
    // directions and coupled reactions use the same enthalpy differences.
    static const std::vector<Rule> catalog{
        {hydrolysis,"Hidrólise de ATP","ATPase",-30.5,-20,42,40,7.2,0,
            {{atp,-1},{water,-1},{adp,1},{pi,1},{proton,1}}},
        {synthesis,"Síntese isolada de ATP","Síntese sem doador",30.5,20,42,40,7.2,0,
            {{adp,-1},{pi,-1},{proton,-1},{atp,1},{water,1}},true},
        {glycolysis,"Glicólise global","Conjunto glicolítico",-85,-42,51,12,7.2,4,
            {{glucose,-1},{nad,-2},{adp,-2},{pi,-2},{pyruvate,2},{nadh,2},{atp,2},{proton,2},{water,2}}},
        {fermentation,"Fermentação láctica","Lactato desidrogenase",-25,-18,39,25,7,2,
            {{pyruvate,-1},{nadh,-1},{proton,-1},{lactate,1},{nad,1}}},
        {respiration,"Oxidação aeróbica de piruvato","Oxidação e captura agregadas",-1675,-1841,55,1.5,7.4,20,
            {{pyruvate,-2},{oxygen,-5},{adp,-20},{pi,-20},{proton,-22},{co2,6},{water,24},{atp,20}}},
        {oxidative,"Síntese de ATP via NADH","Cadeia oxidativa agregada",-317,-400,50,6,7.4,4,
            {{nadh,-2},{oxygen,-1},{adp,-4},{pi,-4},{proton,-6},{nad,2},{atp,4},{water,6}}},
        {substrate,"Transferência de fosfato do PEP","Piruvato quinase",-31.4,-18,43,20,7.2,0,
            {{pep,-1},{adp,-1},{proton,-1},{pyruvate,1},{atp,1}}},
        {phosphorylation,"Fosforilação da glicose","Hexoquinase",-16.7,-12,44,18,7,0,
            {{glucose,-1},{atp,-1},{g6p,1},{adp,1},{proton,1}}},
        {isomerization,"Glicose-6-P em frutose-6-P","Fosfoglicose isomerase",1.7,3,34,24,7.1,0,
            {{g6p,-1},{f6p,1}}},
        {transhydrogenase,"Transferência NADH → NADPH","Transidrogenase",1,0,40,8,7,2,
            {{nadh,-1},{nadp,-1},{nad,1},{nadph,1}}},
        {lipid,"Montagem de fosfolipídio","Ativação e acilação agregadas",-40,-28,58,3,7.1,0,
            {{glycerol,-1},{palmitate,-2},{pcho,-1},{proton,-1},{atp,-2},{dppc,1},{adp,2},{pi,2},{water,1}}},
        {lipase,"Hidrólise de fosfolipídio","Hidrolases agregadas",-21,-12,45,4,7,0,
            {{dppc,-1},{water,-3},{glycerol,1},{palmitate,2},{pcho,1},{proton,3}}},
        {condensation,"Condensação sem ativação","Sem ativação",12,8,54,4,7,0,
            {{gly,-2},{glycylglycine,1},{water,1}},true},
        {peptide,"Ligação peptídica via ATP","Ligase modelo",-18.5,-12,54,5,7,0,
            {{gly,-2},{atp,-1},{glycylglycine,1},{adp,1},{pi,1},{proton,1}}},
        {peptidase,"Hidrólise peptídica","Dipeptidase",-12,-8,46,16,7,0,
            {{glycylglycine,-1},{water,-1},{gly,2}}},
        {polymerize,"Ligação fosfodiéster","Nucleotidiltransferase modelo",-26.8,-17,56,5,7.4,0,
            {{amp,-1},{atp,-1},{papa,1},{ppi,1},{proton,1}}},
        {depolymerize,"Hidrólise de pApA","Fosfodiesterase",-15,-8,44,12,7,0,
            {{papa,-1},{water,-1},{amp,2},{proton,1}}},
        {pyrophosphatase,"Hidrólise de pirofosfato","Pirofosfatase",-19.2,-15,36,32,7.2,0,
            {{ppi,-1},{water,-1},{pi,2}}},
        {maltase,"Hidrólise de maltose","Maltase",-15,-5,41,16,6.5,0,
            {{maltose,-1},{water,-1},{glucose,2}}},
        {adpase,"Hidrólise de ADP","ADPase",-30.5,-20,45,12,7.1,0,
            {{adp,-1},{water,-1},{amp,1},{pi,1},{proton,1}}},
        {oxidase,"Oxidação de NADH","NADH oxidase",-439,-480,50,6,7.4,4,
            {{nadh,-2},{oxygen,-1},{proton,-2},{nad,2},{water,2}}}
    };
    return catalog;
}
const Rule* rule(Code id) {
    auto list=rules();
    return id && id<=list.size() && list[id-1].id==id ? &list[id-1] : nullptr;
}
}
