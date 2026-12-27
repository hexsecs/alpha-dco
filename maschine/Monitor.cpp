#include "Monitor.h"
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>
#include <unistd.h>

namespace alpha {
bool Monitor::update() {
  const bool fresh=display.update(juno::PlayMonitor::Env);
  if (display.update(juno::PlayMonitor::Filter)) {
    for (int i=0; i<90; ++i) {
      const auto first=display.trace.begin()+i*321/90;
      const auto last=display.trace.begin()+(i+1)*321/90;
      float peak=*std::max_element(first,last);
      frame[28+i]=uint8_t(std::lround(peak*84));
    }
  }
  if (!fresh) {
    // Some hosts suspend silent instruments instead of sending silent blocks.
    if (++stale>=5) { stale=5; frame.fill(0); return false; }
  } else {
    stale=0;
    for (int page=0; page<2; ++page) {
      const auto signature=keys[page].load(std::memory_order_acquire);
      for (int i=0; i<8; ++i) frame[page*8+i]=uint8_t(signature>>(8*i));
    }
    for (int i=0; i<6; ++i) {
      const auto& dot=display.voices[i];
      frame[16+i*2]=uint8_t(dot.segment+1);
      frame[17+i*2]=uint8_t(std::lround(255*std::clamp(dot.progress,0.f,1.f)));
    }
  }
  return std::any_of(frame.begin()+16,frame.end(),[](uint8_t x){return x!=0;});
}

// One background worker per loaded module. No widget work, FFT, locking or
// file operations in process(). An atomic rename keeps panel reads coherent.
// Linux tmpfs keeps the transport off the SD card.
class DisplayWorker {
  static constexpr auto path="/dev/shm/alpha-dco-live-v1";
  std::mutex lifecycle, list;
  std::vector<Monitor*> monitors;
  std::thread thread;
  std::atomic<bool> running{false};
  void run() {
    using namespace std::chrono;
    uint8_t sequence=0;
    bool visible=false;
    while (running.load()) {
      const auto next=steady_clock::now()+milliseconds(20);
      std::array<uint8_t,5+118*64> packet{'A','D','C',1,++sequence};
      size_t length=5;
      {
        std::lock_guard lock(list);
        for (auto* m:monitors) {
          if (!m->update() || length+m->frame.size()>packet.size()) continue;
          std::copy(m->frame.begin(),m->frame.end(),packet.begin()+length);
          length+=m->frame.size();
        }
      }
      if (length>5 || visible) {
        char tmp[]="/dev/shm/alpha-dco-live-XXXXXX";
        int fd=mkstemp(tmp);
        if (fd>=0) {
          const bool ok=write(fd,packet.data(),length)==ssize_t(length);
          close(fd);
          if (ok && rename(tmp,path)==0) visible=length>5;
          else unlink(tmp);
        }
      }
      std::this_thread::sleep_until(next);
    }
    if (visible) unlink(path);
  }
public:
  static DisplayWorker& instance() {
    static DisplayWorker worker;
    return worker;
  }
  void add(Monitor* m) {
    std::lock_guard guard(lifecycle);
    std::lock_guard lock(list);
    monitors.reserve(monitors.size()+1);
    if (monitors.empty()) {
      running=true;
      thread=std::thread(&DisplayWorker::run,this);
    }
    monitors.push_back(m);
  }
  void remove(Monitor* m) {
    std::lock_guard guard(lifecycle);
    {
      std::lock_guard lock(list);
      monitors.erase(std::remove(monitors.begin(),monitors.end(),m),monitors.end());
      if (!monitors.empty()) return;
    }
    running=false;
    thread.join();
  }
  ~DisplayWorker() {
    running=false;
    if (thread.joinable()) thread.join();
  }
};

Monitor::~Monitor() { stop(); }
void Monitor::start() {
  if (registered) return;
  try {
    DisplayWorker::instance().add(this);
    registered=true;
  } catch (...) {
    // The instrument must still play if the host cannot create the worker.
  }
}
void Monitor::stop() {
  if (registered) DisplayWorker::instance().remove(this);
  registered=false;
}
} // namespace alpha
