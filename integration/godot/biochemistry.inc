    Array bio_species() const {
        Array rows;
        for(auto& m:bio::molecules()) {
            Dictionary d;
            d["id"]=m.id;d["name"]=label(m.name);d["formula"]=label(m.formula);
            d["group"]=label(m.group);d["mass"]=m.molar_kg*1000;d["charge"]=m.charge;
            d["phase"]=m.reference_phase.empty()?String():label(m.reference_phase);
            if(m.formation) d["formation"]=*m.formation/1000;
            d["solubility"]=m.solubility;
            rows.push_back(d);
        }
        return rows;
    }
    Array bio_rules() const {
        Array rows;
        for(auto& r:bio::rules()) {
            Dictionary row;
            row["id"]=r.id;row["name"]=label(r.name);row["catalyst"]=label(r.catalyst);
            row["g7"]=r.g7;row["h"]=r.h;row["ea"]=r.activation;
            String sides[2];
            for(auto [code,n]:r.terms) {
                auto& side=sides[n>0];
                if(!side.is_empty()) side+=" + ";
                if(std::abs(n)>1) side+=String::num_int64(std::abs(n))+" ";
                side+=label(bio::molecule(code)->name);
            }
            row["equation"]=sides[0]+String::utf8(" → ")+sides[1];
            rows.push_back(row);
        }
        return rows;
    }
    std::int64_t bio_create(double litres,double kelvin,double ph) {
        return simulation_?simulation_->command([&](xy::Simulation& s){return s.biochemistry().create(litres,kelvin,ph);}):0;
    }
    bool bio_command(const String& action,std::int64_t id,std::int64_t key,double amount,double aux,
                     std::int64_t other,Vector2i point) {
        if(!simulation_ || id<0 || id>bio::Lab::maximum || key<0 || key>65535 || other<0 || other>bio::Lab::maximum) return false;
        return simulation_->command([&](xy::Simulation& s) {
            auto& l=s.biochemistry();
            auto code=bio::Code(key);
            auto v=chem::Id(id);
            if(action=="import") return l.import_solute(s.chemistry(),chem::Id(other),v,code,amount);
            if(action=="add") return l.add(v,code,amount);
            if(action=="configure") return l.configure(v,code,amount,aux!=0);
            if(action=="step") return l.step(v,code,.25);
            if(action=="run") {l.run(amount!=0);return true;}
            if(action=="membrane") return l.connect(v,chem::Id(other),code,amount,aux);
            if(action=="deposit" && world_->grid().contains({point.x,point.y}))
                return l.deposit(v,s.water().graph().index({point.x,point.y}),code,amount,s.water());
            return false;
        });
    }
    Dictionary bio_report(std::int64_t id,std::int64_t path,Vector2i point,bool balance) const {
        if(!simulation_ || id<0 || id>bio::Lab::maximum || path<=0 || path>65535 || !bio::rule(bio::Code(path))) return {};
        return simulation_->read([&](const xy::Simulation& s) {
            const auto& l=s.biochemistry();
            Dictionary d;
            d["count"]=std::int64_t(l.size());d["active"]=std::int64_t(l.active());
            d["samples"]=std::int64_t(l.sites().size());d["connections"]=std::int64_t(l.membranes().size());
            d["running"]=l.running();d["elapsed"]=l.elapsed();
            auto v=l.get(chem::Id(id));
            if(!v) return d;
            d["kelvin"]=v->temperature();d["ph"]=v->ph();d["litres"]=v->litres;
            d["heat"]=v->thermal_j-v->external_j;
            auto rows=[](const bio::Inventory& inv) {
                Array data;
                for(auto& stock:inv) {
                    Dictionary item;
                    item["id"]=stock.id;item["name"]=label(bio::molecule(stock.id)->name);
                    item["mol"]=stock.mol;item["solid"]=stock.solid;item["adsorbed"]=stock.adsorbed;
                    data.push_back(item);
                }
                return data;
            };
            d["stock"]=rows(v->stock);
            d["site"]=Array();d["basin"]=-1;
            if(world_->grid().contains({point.x,point.y})) {
                auto b=s.water().graph().index({point.x,point.y});
                d["basin"]=b;
                auto it=l.sites().find(b);
                if(it!=l.sites().end()) d["site"]=rows(it->second);
            }
            auto state=l.inspect(chem::Id(id),bio::Code(path));
            d["defined"]=state.defined;d["gibbs"]=state.gibbs/1000;
            d["rate"]=state.rate;d["reason"]=state.reason.empty()?String():label(state.reason);
            d["limiting"]=label(bio::molecule(state.limiting)->name);
            double made=0,used=0;
            Array network,links;
            for(auto& c:v->network) {
                auto& r=*bio::rule(c.path);
                Dictionary row;
                row["id"]=c.path;row["name"]=label(r.name);row["extent"]=c.extent;
                row["enabled"]=c.enabled;row["cat"]=c.catalyst;row["rate"]=c.last_rate;
                for(auto [code,n]:r.terms) if(code==bio::atp) (n>0?made:used)+=std::abs(n)*c.extent;
                network.push_back(row);
            }
            for(auto& m:l.membranes()) if(m.a==id || m.b==id) {
                Dictionary row;
                row["a"]=m.a;row["b"]=m.b;row["name"]=label(bio::molecule(m.species)->name);
                row["potential"]=l.gradient(m);row["net"]=m.transferred;
                row["ca"]=l.get(m.a)->concentration(m.species);row["cb"]=l.get(m.b)->concentration(m.species);
                links.push_back(row);
            }
            d["links"]=links;d["network"]=network;d["produced"]=made;d["used"]=used;
            if(balance) {
                auto a=l.audit();
                d["field_work"]=l.field_work();d["valid"]=a.valid;d["kg"]=a.kg;d["mass_error"]=a.mass_error;
                d["charge"]=a.charge_c;d["charge_error"]=a.charge_error_c;
                d["energy_error"]=a.energy_error_j;d["max_error"]=a.max_error;d["species_error"]=a.species_error;
                d["degraded"]=l.degraded();
                Dictionary errors;
                for(auto& e:chem::elements()) if(a.errors[e.number]!=0 || e.number==1 || e.number==6 || e.number==7 ||
                    e.number==8 || e.number==15 || e.number==16) errors[label(e.symbol)]=a.errors[e.number];
                d["errors"]=errors;
            }
            return d;
        });
    }
