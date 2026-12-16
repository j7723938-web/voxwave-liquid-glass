cmake_minimum_required(VERSION 3.22)

# Standalone build of the demo / test app. Plugins use the module directly:
#   juce_add_module(path/to/voxwave-liquid-glass/voxwave_liquid_glass)
#   target_link_libraries(MyPlugin PRIVATE voxwave_liquid_glass)

set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")
project(VoxWaveLiquidGlassDemo VERSION 2.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(JUCE_PATH "" CACHE PATH "Path to a JUCE 8 checkout")
if(NOT JUCE_PATH)
    message(FATAL_ERROR "Set -DJUCE_PATH=/path/to/JUCE")
endif()
add_subdirectory(${JUCE_PATH} JUCE EXCLUDE_FROM_ALL)
juce_add_module(voxwave_liquid_glass)

juce_add_gui_app(LiquidGlassDemo PRODUCT_NAME "Liquid Glass Demo")
target_sources(LiquidGlassDemo PRIVATE demo/Demo.cpp)
juce_generate_juce_header(LiquidGlassDemo)
target_compile_definitions(LiquidGlassDemo PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:LiquidGlassDemo,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:LiquidGlassDemo,JUCE_VERSION>")
target_link_libraries(LiquidGlassDemo PRIVATE
    voxwave_liquid_glass
    juce::juce_audio_utils
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

# Minimal plugin host: opens a plugin editor for screenshots / CPU measurements
juce_add_gui_app(EditorHost PRODUCT_NAME "EditorHost")
target_sources(EditorHost PRIVATE tools/EditorHost/EditorHost.cpp)
juce_generate_juce_header(EditorHost)
target_compile_definitions(EditorHost PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_AU=1
    JUCE_APPLICATION_NAME_STRING="EditorHost"
    JUCE_APPLICATION_VERSION_STRING="1.0")
target_link_libraries(EditorHost PRIVATE
    juce::juce_audio_utils
    juce::juce_recommended_config_flags)
