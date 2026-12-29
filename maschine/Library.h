#pragma once
#include "ToneSysEx.h"
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>

namespace alpha {
// Sounds read from .syx files on the card. An instance fills its library once, before audio starts,
// and never changes it afterwards, so the audio thread can read it freely.
class Library {
  std::vector<std::optional<juno::sysex::Tone>> sounds;

  // Every file starts on a new bank, and so do its MKS-50 patches.
  void append(std::vector<juno::sysex::Tone> tones) {
    for(auto& tone:tones) {
      if(sounds.size()==size_t(banks*tonesPerBank)) return;
      sounds.push_back(std::move(tone));
    }
    while(sounds.size()%tonesPerBank) sounds.emplace_back();
  }
public:
  static constexpr int tonesPerBank=8, banks=32;

  const juno::sysex::Tone* find(int bank,int tone) const noexcept {
    const auto index=size_t(bank*tonesPerBank+tone);
    return index<sounds.size() && sounds[index]?&*sounds[index]:nullptr;
  }

  // <card>/Native Instruments/Alpha DCO, beside the VST folder that holds the bundle.
  static std::filesystem::path folder() {
    Dl_info info{};
    static const int marker=0;
    if(!dladdr(&marker,&info) || !info.dli_fname) return {};
    std::error_code error;
    auto path=std::filesystem::absolute(info.dli_fname,error);
    if(error) return {};
    for(int i=0;i<5;++i) path=path.parent_path();
    return path/"Alpha DCO";
  }

  void load(const std::filesystem::path& from) {
    namespace fs=std::filesystem;
    sounds.clear();
    std::error_code error;
    std::vector<fs::path> files;
    for(fs::directory_iterator it(from,error),end;!error && it!=end;it.increment(error)) {
      auto extension=it->path().extension().string();
      for(auto& c:extension) if(c>='A' && c<='Z') c+=32;
      // macOS leaves "._" companions on SD cards.
      if(extension==".syx" && it->path().filename().string()[0]!='.') files.push_back(it->path());
    }
    std::sort(files.begin(),files.end());
    for(const auto& path:files) {
      const auto bytes=fs::file_size(path,error);
      if(error || bytes>juno::sysex::maxFileBytes) { error.clear(); continue; }
      std::ifstream input(path,std::ios::binary);
      const std::vector<char> data{std::istreambuf_iterator<char>(input),{}};
      juno::sysex::File file;
      if(juno::sysex::decode(reinterpret_cast<const uint8_t*>(data.data()),data.size(),file)
         !=juno::sysex::ReadResult::Ok) continue;
      auto patches=juno::sysex::combinePatches(file);
      append(std::move(file.tones));
      append(std::move(patches));
    }
  }
};
} // namespace alpha
