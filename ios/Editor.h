#pragma once
#include "ChordMemory.h"
#include <string>

namespace iplug::igraphics { class IGraphics; }

void LayoutAlphaJunoEditor(iplug::igraphics::IGraphics* graphics);

void LayoutSoftFocusLandscape(iplug::igraphics::IGraphics* graphics);

void OpenSoftFocusPresets(iplug::igraphics::IGraphics* graphics);
void UpdateAlphaJunoPresetCode(iplug::igraphics::IGraphics* graphics,
                              const std::string& presetId, const std::string& code);

bool TickSoftFocusMonitor(iplug::igraphics::IGraphics* graphics, unsigned ticks);

bool IsStandaloneApp();
void OpenStandaloneSettings(iplug::igraphics::IGraphics* graphics);

bool PlayStandaloneKey(int key, int velocity, int octaveShift, bool landscape);
juno::ChordMemory::State StandaloneChordState();
void OpenStandaloneChordMemory(iplug::igraphics::IGraphics* graphics);
