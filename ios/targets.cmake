# Configured into the staging directory by ios/CMakeLists.txt.
configure_file("${adapter}/config.h" config.h COPYONLY)
include_directories("${adapter}")
include_directories("${CMAKE_CURRENT_SOURCE_DIR}")
set(editor_resources resources/Inter_400Regular.ttf resources/Inter_700Bold.ttf
                     resources/DMMono_400Regular.ttf resources/Inter-OFL.txt resources/DM-Mono-OFL.txt resources/SoftFocus.html)
iplug_add_plugin(AlphaJuno
  SOURCES "${adapter}/AlphaJuno.cpp" "${adapter}/AlphaJuno.h" "${adapter}/Editor.cpp" "${adapter}/Landscape.mm" "${adapter}/PresetBank.mm" "${adapter}/Editor.h" "${adapter}/config.h"
  RESOURCES ${editor_resources}
  LINK juno iPlug2::Extras::IWebViewControl)

set_source_files_properties("${adapter}/Landscape.mm" "${adapter}/PresetBank.mm" PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
set(app AlphaJuno-ios-app)
set(app_icons "${adapter}/Assets.xcassets")
target_sources(${app} PRIVATE "${app_icons}")
set_source_files_properties("${app_icons}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
get_target_property(app_sources ${app} SOURCES)
list(FILTER app_sources EXCLUDE REGEX "/IPlugAUPlayer[.]mm$")
set_property(TARGET ${app} PROPERTY SOURCES "${app_sources}")
set(standalone_sources "${adapter}/StandaloneAudio.mm" "${adapter}/StandaloneMidiInput.mm" "${adapter}/StandaloneSettings.mm")
target_sources(${app} PRIVATE ${standalone_sources})
set_source_files_properties(${standalone_sources} PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
target_include_directories(${app} PRIVATE "${IPLUG2_DIR}/IPlug/AUv3/iOSApp")
target_link_libraries(${app} PRIVATE "-framework CoreMIDI")
option(JUNO_VERIFY_STANDALONE_MIDI "Include the opt-in standalone MIDI device smoke test" OFF)
if(JUNO_VERIFY_STANDALONE_MIDI)
  set(device_test "${adapter}/../tests/standalone-device.mm")
  target_sources(${app} PRIVATE "${device_test}")
  set_source_files_properties("${device_test}" PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  target_compile_definitions(${app} PRIVATE JUNO_VERIFY_STANDALONE_MIDI=1)
endif()
set(ext AlphaJunoAUv3-ios-appex)
set(fw AlphaJunoAU-ios-framework)
# The iOS view controller looks up this storyboard using the plug-in display name.
set(editor_storyboard "resources/${main_interface}.storyboard")
foreach(target IN ITEMS ${app} ${ext} ${fw})
  target_sources(${target} PRIVATE "${editor_storyboard}")
endforeach()
target_sources(${ext} PRIVATE ${editor_resources})
set_source_files_properties("${editor_storyboard}" ${editor_resources} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
set(bundle com.hexsecs.AlphaJuno)
set_target_properties(${app} PROPERTIES
  XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${bundle}"
  XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME "AppIcon")
set_target_properties(${ext} PROPERTIES XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${bundle}.AUv3")
set_target_properties(${fw} PROPERTIES XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${bundle}.AUv3Framework")

# The pinned helper also writes a literal example ID into the generated plist.
get_target_property(plist ${fw} MACOSX_FRAMEWORK_INFO_PLIST)
file(READ "${plist}" metadata)
string(REPLACE "com.AcmeInc.AlphaJuno" "${bundle}" metadata "${metadata}")
file(WRITE "${plist}" "${metadata}")

if(JUNO_TEAM)
  set_target_properties(${app} ${ext} ${fw} PROPERTIES
    XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED YES
    XCODE_ATTRIBUTE_CODE_SIGN_STYLE Automatic
    XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "${JUNO_TEAM}")
endif()
