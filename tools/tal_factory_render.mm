#import <AppKit/AppKit.h>
#include "FactoryPhrase.h"
#include <clap/clap.h>
#include <clap/ext/params.h>
#include <clap/ext/state.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>
#include <dlfcn.h>

namespace {
const void* extension(const clap_host*, const char*) { return nullptr; }
void ignore(const clap_host*) {}

struct StateInput {
  std::vector<uint8_t> data;
  size_t offset = 0;
  clap_istream stream{this, [](const clap_istream* stream, void* dst, uint64_t length) -> int64_t {
    auto& input = *static_cast<StateInput*>(stream->ctx);
    const auto size = std::min<uint64_t>(input.data.size() - input.offset, length);
    if (!size) return 0;
    std::memcpy(dst, input.data.data() + input.offset, size);
    input.offset += size;
    return int64_t(size);
  }};

  explicit StateInput(const char* path) {
    std::ifstream file(path, std::ios::binary);
    std::vector<uint8_t> xml((std::istreambuf_iterator<char>(file)), {});
    if (xml.empty() || xml.size() > 1024 * 1024) return;
    // TAL-Pha's JUCE CLAP state wraps the native preset XML with a size prefix.
    data = {'V','C','2','!'};
    for (int shift = 0; shift < 32; shift += 8) data.push_back(uint8_t(xml.size() >> shift));
    data.insert(data.end(), xml.begin(), xml.end());
    data.push_back(0);
  }
};

struct Events {
  std::vector<clap_event_note> notes;
  clap_input_events input{this,
    [](const clap_input_events* e) -> uint32_t { return uint32_t(static_cast<Events*>(e->ctx)->notes.size()); },
    [](const clap_input_events* e, uint32_t index) -> const clap_event_header* {
      const auto& notes = static_cast<Events*>(e->ctx)->notes;
      return index < notes.size() ? &notes[index].header : nullptr;
    }};
};

bool render(const clap_plugin* plugin, const char* preset, const char* path) {
  using namespace factory_reference;
  const auto* state = static_cast<const clap_plugin_state*>(plugin->get_extension(plugin, CLAP_EXT_STATE));
  StateInput input(preset);
  if (!state || input.data.empty() || !state->load(plugin, &input.stream)) return false;

  const auto* parameters = static_cast<const clap_plugin_params*>(plugin->get_extension(plugin, CLAP_EXT_PARAMS));
  if (!parameters) return false;
  bool cutoffFound = false;
  for (uint32_t i = 0; i < parameters->count(plugin); ++i) {
    clap_param_info param{};
    double value = 0;
    if (!parameters->get_info(plugin, i, &param) || !parameters->get_value(plugin, param.id, &value)) continue;
    if (!std::strcmp(param.name, "VCF Cutoff") && param.max_value > param.min_value) {
      std::printf("%.8f\n", (value - param.min_value) / (param.max_value - param.min_value));
      cutoffFound = true;
    }
  }
  if (!cutoffFound) return false;
  std::ofstream out(path, std::ios::binary);
  constexpr int block = 256;
  if (!out || !plugin->activate(plugin, rate, 1, block)) return false;
  bool success = plugin->start_processing(plugin);
  if (success) {
    Events events;
    clap_output_events output{nullptr, [](const clap_output_events*, const clap_event_header*) { return true; }};
    float left[block]{}, right[block]{};
    float* channels[]{left, right};
    clap_audio_buffer audio{};
    audio.data32 = channels;
    audio.channel_count = 2;
    clap_process process{};
    process.audio_outputs = &audio;
    process.audio_outputs_count = 1;
    process.in_events = &events.input;
    process.out_events = &output;
    size_t pending = 0;
    for (int start = 0; start < frame(durationMs); start += block) {
      process.steady_time = start;
      process.frames_count = std::min(block, frame(durationMs) - start);
      events.notes.clear();
      while (pending < phrase.size() && frame(phrase[pending].ms) < start + int(process.frames_count)) {
        const auto& event = phrase[pending++];
        clap_event_note note{};
        note.header = {sizeof(note), uint32_t(frame(event.ms) - start), CLAP_CORE_EVENT_SPACE_ID,
                       uint16_t(event.status == 0x90 ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF), 0};
        note.note_id = -1;
        note.port_index = 0;
        note.channel = 0;
        note.key = event.key;
        note.velocity = event.value / 127.;
        events.notes.push_back(note);
      }
      if (plugin->process(plugin, &process) == CLAP_PROCESS_ERROR) {
        success = false;
        break;
      }
      for (uint32_t i = 0; i < process.frames_count; ++i) {
        const float stereo[]{left[i], right[i]};
        out.write(reinterpret_cast<const char*>(stereo), sizeof(stereo));
      }
    }
    plugin->stop_processing(plugin);
  }
  plugin->deactivate(plugin);
  out.close();
  return success && bool(out);
}
}

int main(int argc, char** argv) {
  @autoreleasepool {
    if (argc != 4) {
      std::fprintf(stderr, "Usage: tal_factory_render TAL-Pha.clap preset.talalpha output.f32\n");
      return 2;
    }
    [NSApplication sharedApplication];
    const auto executable = std::filesystem::path(argv[1]) / "Contents/MacOS/TAL-Pha";
    void* module = dlopen(executable.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!module) { std::fprintf(stderr, "%s\n", dlerror()); return 1; }
    const auto* entry = static_cast<const clap_plugin_entry*>(dlsym(module, "clap_entry"));
    if (!entry || !entry->init(argv[1])) return 1;
    const auto* factory = static_cast<const clap_plugin_factory*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    const auto* descriptor = factory && factory->get_plugin_count(factory) ? factory->get_plugin_descriptor(factory, 0) : nullptr;
    const clap_host host{CLAP_VERSION, nullptr, "AlphaJuno Factory Reference", "AlphaJuno",
                         "https://github.com/hexsecs/alpha-juno-vst", "1", extension, ignore, ignore, ignore};
    const auto* plugin = descriptor ? factory->create_plugin(factory, &host, descriptor->id) : nullptr;
    const bool success = plugin && plugin->init(plugin) && render(plugin, argv[2], argv[3]);
    if (plugin) plugin->destroy(plugin);
    entry->deinit();
    dlclose(module);
    if (!success) std::fprintf(stderr, "Could not render the factory preset.\n");
    return success ? 0 : 1;
  }
}
