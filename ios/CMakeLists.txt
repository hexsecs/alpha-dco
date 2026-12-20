# The portable build never downloads the Apple SDK adapter.
include(FetchContent)
FetchContent_Declare(iplug2
  URL https://codeload.github.com/iPlug2/iPlug2/tar.gz/04619fa22e87946e4a01a95dff5b0c7fb4d91f2b
  URL_HASH SHA256=eeba7c81268fc2a4e7f7715124fae774621a6ba4c50144234c88080b5c48e1c7
  SOURCE_SUBDIR unused)
FetchContent_MakeAvailable(iplug2)
set(IPLUG2_DIR "${iplug2_SOURCE_DIR}")
set(IGRAPHICS_RENDERER METAL CACHE STRING "")
set(IPLUG_DEPLOY_PLUGINS OFF CACHE BOOL "")
include("${IPLUG2_DIR}/iPlug2.cmake")
find_package(iPlug2 REQUIRED)

# iPlug2 looks for resources relative to CMAKE_CURRENT_SOURCE_DIR.
# Stage only its storyboard and bundle templates in the build tree.
set(apple_project "${CMAKE_CURRENT_BINARY_DIR}/staged")
include(prepare.cmake)
configure_file(targets.cmake "${apple_project}/CMakeLists.txt" COPYONLY)
set(adapter "${CMAKE_CURRENT_SOURCE_DIR}")
add_subdirectory("${apple_project}" targets)
