#pragma once

namespace iplug::igraphics { class IGraphics; }

void LayoutAlphaJunoEditor(iplug::igraphics::IGraphics* graphics);

void LayoutSoftFocusLandscape(iplug::igraphics::IGraphics* graphics);

void OpenSoftFocusPresets(iplug::igraphics::IGraphics* graphics);

bool TickSoftFocusMonitor(iplug::igraphics::IGraphics* graphics, unsigned ticks);

bool IsStandaloneApp();
void OpenStandaloneSettings(iplug::igraphics::IGraphics* graphics);
