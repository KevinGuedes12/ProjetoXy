    std::int64_t cell_command(const String& action,const Dictionary& params) {
        if(!simulation_ || !world_) return 0;
        std::int64_t raw=params.get("id",0),bath=params.get("medium",0),key=params.get("key",0);
        if(raw<0 || raw>cellular::Lab::maximum || bath<0 || bath>cellular::Lab::maximum || key<0 || key>65535) return 0;
        auto id=chem::Id(raw),m=chem::Id(bath);
        double salt=params.get("salt",0.),k=params.get("k",298.15),n=params.get("amount",0.);
        xy::WorldMetres p{double(params.get("x",-1.)),double(params.get("y",-1.))};
        return simulation_->command([&](xy::Simulation& s)->std::int64_t {
            auto& l=s.cells();
            if(action=="bath" || action=="sample" || action=="move") {
                if(!std::isfinite(p.x) || !std::isfinite(p.y) || !world_->grid().cell_at(p)) return 0;
                if(action=="move") return l.move(id,m,p);
                if(action=="bath") return l.bath(p,n,k,salt);
                return l.sample(p,world_->grid(),s.water(),bool(params.get("pores",false)),n);
            }
            if(action=="metabolic") {
                if(!std::isfinite(p.x) || !std::isfinite(p.y) || !world_->grid().cell_at(p)) return 0;
                return l.experiment(p,unsigned(key));
            }
            if(action=="network") {
                std::int64_t mask=params.get("mask",0);
                if(mask<0 || mask>cellular::all_paths) return 0;
                return l.program(id,unsigned(mask),n,true);
            }
            if(action=="equip") return l.equip(id);
            if(action=="open_sample") return l.connect(m,n>0);
            if(action=="create") return l.create(m,n,salt,k);
            if(action=="temp") return l.temperature(m,k);
            if(action=="config") return l.configure(id,unsigned(key),n);
            if(action=="dose") return l.dose(id,bool(params.get("outside",false)),bio::Code(key),n);
            if(action=="lipid") return l.incorporate(id,n);
            if(action=="run") {l.run(n>0);return 1;}
            if(action=="step" && l.size()) {l.run(true);l.update(.25);l.run(false);return 1;}
            return 0;
        });
    }

    Array cell_markers(Rect2 bounds) const {
        if(!simulation_) return {};
        return simulation_->read([&](const xy::Simulation& s) {
            Array markers;
            auto step=world_->grid().config().metres_per_cell;
            for(auto& c:s.cells().cells()) {
                Vector2 point(c.position.x/step,c.position.y/step);
                if(!bounds.has_point(point)) continue;
                markers.push_back(Vector3(point.x,point.y,int(c.state)));
                if(markers.size()>=4096) break; // viewport symbols only
            }
            return markers;
        });
    }

    Dictionary cell_report(std::int64_t raw,std::int64_t selected,bool balance) const {
        if(!simulation_ || raw<0 || raw>cellular::Lab::maximum || selected<0 || selected>cellular::Lab::maximum) return {};
        return simulation_->read([&](const xy::Simulation& sim) {
            const auto& lab=sim.cells();
            Dictionary d;
            d["count"]=std::int64_t(lab.size());d["baths"]=std::int64_t(lab.media().size());
            d["elapsed"]=lab.elapsed();d["running"]=lab.running();d["tick"]=std::int64_t(lab.steps());
            auto list=[](const cellular::Solution& solution) {
                Array rows;
                for(auto& item:solution.stock) {
                    Dictionary v;
                    v["id"]=item.id;v["name"]=label(bio::molecule(item.id)->name);
                    v["n"]=item.mol;v["mm"]=solution.concentration(item.id);
                    rows.push_back(v);
                }
                return rows;
            };
            auto id=chem::Id(raw);
            auto c=lab.get(id);
            auto m=lab.medium(c?c->medium:chem::Id(selected));
            Array names;
            for(unsigned i=0;i<cellular::pathway_count;++i) names.push_back(label(cellular::pathway(i).name));
            d["path_names"]=names;
            if(!m) return d;
            d["connected"]=m->connected;d["isolated"]=m->isolated;
            d["imported"]=std::int64_t(m->received.size());d["exported"]=std::int64_t(m->returned.size());
            d["medium"]=c?c->medium:chem::Id(selected);d["source"]=int(m->source);
            d["occupants"]=std::int64_t(m->ids.size());d["basin"]=m->basin;
            d["outer"]=list(m->fluid);d["kout"]=m->fluid.kelvin();d["vout"]=m->fluid.volume();
            d["phout"]=m->fluid.ph();d["osm_out"]=m->fluid.osmolarity();d["sleep"]=m->asleep;
            if(!c) return d;
            auto s=lab.read(id);
            d["x"]=c->position.x;d["y"]=c->position.y;
            d["state"]=int(c->state);d["cause"]=c->cause;d["broken"]=std::int64_t(c->broken);
            d["r"]=s.radius;d["v"]=s.volume;d["v0"]=c->initial_volume;
            d["area"]=s.area;d["rest"]=s.rest;d["thickness"]=s.thickness;
            d["pressure"]=s.pressure;d["tension"]=s.tension;
            d["density"]=s.density;d["kg"]=s.mass;d["k"]=s.temperature;
            d["ph"]=s.ph;d["osm"]=s.osmotic;d["osm_in"]=c->cytoplasm.osmolarity();
            d["voltage"]=s.voltage;d["nernst"]=s.nernst;d["cap"]=s.capacitance;
            d["electric"]=s.electric;d["elastic"]=s.elastic;d["bulk"]=s.bulk_charge;d["q"]=c->separated;
            d["lipid"]=c->lipid;d["degraded"]=c->degraded;d["grown"]=c->incorporated;
            d["routes"]=c->routes;d["abundance"]=c->conductance;
            d["inner"]=list(c->cytoplasm);d["atp"]=c->cytoplasm.mol(bio::atp);d["used"]=c->atp_used;
            d["work"]=c->electric_work;d["dissipated"]=c->dissipated;
            d["water"]=c->flux.water;d["urea"]=c->flux.urea;d["facilitated"]=c->flux.facilitated;
            d["ion"]=c->flux.ion;d["primary"]=c->flux.primary;d["secondary"]=c->flux.secondary;
            d["heat"]=c->flux.heat;
            if(!c->network.empty()) {
                const auto& n=c->network.front();
                d["mask"]=n.mask;d["capacity"]=n.capacity;d["made"]=n.produced;d["spent"]=n.used;
                d["reaction_heat"]=n.heat;d["protons"]=n.proton_in;
                d["o2_in"]=n.gas_in;d["co2_out"]=n.carbon_out;d["lac_out"]=n.lactate_out;
                d["pi_in"]=n.phosphate_in;
                if(s.ph>=0 && double(d["phout"])>=0 && s.temperature>0)
                    d["pmf"]=cellular::proton_force(s.voltage,s.ph,double(d["phout"]),s.temperature);
                Array entries,history;
                for(auto& f:n.flux) {
                    Dictionary row;
                    row["stop"]=int(f.stop);row["mol"]=f.extent;row["rate"]=f.rate;row["g"]=f.gibbs;
                    row["limit"]=f.limiting?label(bio::molecule(f.limiting)->name):String();
                    entries.push_back(row);
                }
                for(std::size_t i=0;i<n.history.size();++i) {
                    const auto& point=n.history[(n.cursor+i)%n.history.size()];
                    PackedFloat64Array row;
                    row.push_back(point.time);
                    for(auto x:point.mm) row.push_back(x);
                    history.push_back(row);
                }
                d["path_flux"]=entries;d["history"]=history;
            }
            if(balance) {
                auto a=lab.audit();
                d["valid"]=a.valid;d["total"]=a.kg;d["res_mass"]=a.mass_error;
                d["res_energy"]=a.energy_error;d["res_atoms"]=a.element_error;d["res_charge"]=a.charge_error;
                d["thermal"]=a.thermal;d["reaction"]=a.reaction;d["stored"]=a.stored;d["input_j"]=a.input_j;
                d["res_species"]=a.species_error;d["injected"]=m->external_j;d["sample_kg"]=m->sample.kg;
            }
            return d;
        });
    }
