# Configured into the staging directory by ios/CMakeLists.txt.
configure_file("${adapter}/config.h" config.h COPYONLY)
include_directories("${adapter}")
iplug_add_plugin(AlphaJuno
  SOURCES "${adapter}/AlphaJuno.cpp" "${adapter}/AlphaJuno.h" "${adapter}/config.h"
  RESOURCES resources/Roboto-Regular.ttf
  LINK juno)

set(app AlphaJuno-ios-app)
target_sources(AlphaJunoAUv3-ios-appex PRIVATE resources/AlphaJuno-iOS-MainInterface.storyboard)
set_source_files_properties(resources/AlphaJuno-iOS-MainInterface.storyboard PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
set(ext AlphaJunoAUv3-ios-appex)
set(fw AlphaJunoAU-ios-framework)
set(bundle com.hexsecs.AlphaJuno)
set_target_properties(${app} PROPERTIES
  XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${bundle}"
  XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME "")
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
