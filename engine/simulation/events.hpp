#pragma once
#include <cstdint>
#include <limits>
#include <map>
#include <tuple>
#include <vector>
#include <stdexcept>

namespace xy {
// A scheduled signal wakes a region. Topic and subject are opaque to physics.
// A listener can receive an entire ordered tick without sorting or polling.
struct Signal {
    std::uint64_t id{},tick{},subject{};
    std::uint32_t region{},topic{},priority{};
    bool operator==(const Signal&) const = default;
};
struct Pending {
    std::uint64_t next_id=1;
    std::vector<Signal> signals;
    bool operator==(const Pending&) const = default;
};
class Agenda {
    using Key=std::tuple<std::uint64_t,std::uint32_t,std::uint64_t>;
    std::map<Key,Signal> queue_;
    std::map<std::uint64_t,Key> keys_;
    std::uint64_t next_=1;
    bool insert(Signal s) {
        const Key k{s.tick,s.priority,s.id};
        if(!keys_.emplace(s.id,k).second) return false;
        queue_.emplace(k,s);
        return true;
    }
public:
    static constexpr std::uint32_t limit=1'000'000;
    std::uint64_t first() const { return queue_.empty()?UINT64_MAX:queue_.begin()->second.tick; }
    std::uint64_t add(std::uint64_t tick,std::uint32_t region,std::uint32_t priority,
                      std::uint32_t topic,std::uint64_t subject) {
        if(queue_.size()>=limit || next_==UINT64_MAX) return 0;
        Signal s{next_++,tick,subject,region,topic,priority};
        insert(s);
        return s.id;
    }
    bool cancel(std::uint64_t id) {
        auto k=keys_.find(id);
        if(k==keys_.end()) return false;
        queue_.erase(k->second); keys_.erase(k);
        return true;
    }
    bool move(std::uint64_t id,std::uint64_t tick,std::uint32_t priority) {
        auto k=keys_.find(id);
        if(k==keys_.end()) return false;
        auto s=queue_.at(k->second);
        cancel(id);
        s.tick=tick; s.priority=priority;
        return insert(s);
    }
    void take(std::uint64_t tick,std::vector<Signal>& batch) {
        batch.clear();
        while(!queue_.empty() && first()<=tick) {
            batch.push_back(queue_.begin()->second);
            cancel(batch.back().id);
        }
    }
    Pending snapshot() const {
        Pending p{next_,{}};
        p.signals.reserve(queue_.size());
        for(const auto& [key,s]:queue_) p.signals.push_back(s);
        return p;
    }
    bool load(const Pending& p,std::uint64_t now,std::size_t count) {
        if(!p.next_id || p.signals.size()>limit) return false;
        Agenda temp;
        for(auto s:p.signals)
            if(s.tick<=now || !s.id || s.id>=p.next_id || s.region>=count || !temp.insert(s)) return false;
        temp.next_=p.next_id;
        *this=std::move(temp);
        return true;
    }
};
}
