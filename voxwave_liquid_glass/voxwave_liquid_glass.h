/*******************************************************************************
 The block below describes the properties of this module, and is read by
 the Projucer / CMake to automatically generate project code that uses it.

 BEGIN_JUCE_MODULE_DECLARATION

  ID:                 voxwave_liquid_glass
  vendor:             VoxWave
  version:            2.0.0
  name:               VoxWave Liquid Glass
  description:        Shader-based Liquid Glass UI (refraction, dispersion, fresnel, specular) for the VoxWave plugins
  website:            https://github.com/j7723938-web/voxwave-liquid-glass
  license:            MIT
  minimumCppStandard: 17

  dependencies:       juce_gui_basics juce_gui_extra juce_opengl juce_audio_processors

 END_JUCE_MODULE_DECLARATION

*******************************************************************************/

#pragma once
#define VOXWAVE_LIQUID_GLASS_H_INCLUDED

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_opengl/juce_opengl.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <functional>
#include <optional>
#include <vector>

#include "core/Theme.h"
#include "core/LookAndFeel.h"
#include "core/GlassStyle.h"
#include "core/LiquidGlass.h"
#include "widgets/GlassWidgets.h"
#include "widgets/ThemeToggle.h"
