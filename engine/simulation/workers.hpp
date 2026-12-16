#pragma once
#include <algorithm>
#include <condition_variable>
#include <functional>
#include <thread>
#include <mutex>
#include <vector>
namespace xy {
// One caller plus up to three persistent workers. The caller owns reductions.
// Never let a work item outlive its batch, even on failure.
class Workers {
    std::mutex mutex_;
    std::condition_variable wake_,finish_;
    unsigned epoch_{},remaining_{};
    bool quit_{};
    std::function<void(unsigned)> task_;
    std::exception_ptr failure_;
    std::vector<std::jthread> threads_;
    void perform(unsigned i) {
        try {task_(i);}
        catch(...) {std::lock_guard lock(mutex_); failure_=std::current_exception();}
    }
    void stop() {
        {std::lock_guard lock(mutex_); quit_=true;}
        wake_.notify_all();
    }
public:
    explicit Workers(unsigned n) {
        try {
            for(unsigned i=1;i<n;++i) threads_.emplace_back([this,i] {
                unsigned seen=0;
                std::unique_lock lock(mutex_);
                for(;;) {
                    wake_.wait(lock,[&]{return quit_ || epoch_!=seen;});
                    if(quit_) break;
                    seen=epoch_;
                    lock.unlock();
                    perform(i);
                    lock.lock();
                    if(!--remaining_) finish_.notify_one();
                }
            });
        } catch(...) {stop(); throw;}
    }
    ~Workers(){stop();}
    template<class F> void run(unsigned count,F&& job) {
        const unsigned n=unsigned(threads_.size())+1;
        std::unique_lock lock(mutex_);
        task_=[&](unsigned i) {job(i*count/n,(i+1)*count/n);};
        failure_=nullptr; remaining_=n-1; ++epoch_;
        lock.unlock();
        wake_.notify_all();
        perform(0);
        lock.lock();
        finish_.wait(lock,[&]{return remaining_==0;});
        task_={};
        if(failure_) std::rethrow_exception(failure_);
    }
};
}
