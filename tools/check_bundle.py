"""Inspect the built app and embedded instrument without a signing identity."""
import plistlib
import sys
from pathlib import Path


def require(condition, detail):
    if not condition:
        raise SystemExit(f"Invalid Alpha DCO package: {detail}")


def inspect(directory, identifier):
    info = plistlib.loads((directory / "Info.plist").read_bytes())
    require(info["CFBundleIdentifier"] == identifier, directory)
    require((directory / info["CFBundleExecutable"]).is_file(), f"binary in {directory}")
    return info


def check(app):
    bundle = "com.hexsecs.AlphaJuno"
    info = inspect(app, bundle)
    require(info.get("CFBundleDisplayName") == "Alpha DCO", "app display name")
    require(info["CFBundleName"] == "Alpha DCO", "app bundle name")
    scenes = info["UIApplicationSceneManifest"]["UISceneConfigurations"]
    main = scenes["UIWindowSceneSessionRoleApplication"][0]["UISceneStoryboardFile"]
    for name in (main, info["UILaunchStoryboardName"]):
        require((app / (name + ".storyboardc")).exists(), name)
    inspect(app / "Frameworks/AlphaJunoAU.framework", bundle + ".AUv3Framework")
    ext = app / "PlugIns/AlphaJunoAppExtension.appex"
    ext_info = inspect(ext, bundle + ".AUv3")
    require(ext_info.get("CFBundleDisplayName") == "Alpha DCO", "extension display name")
    extension = ext_info["NSExtension"]
    require(extension["NSExtensionPointIdentifier"] == "com.apple.AudioUnit-UI", "extension type")
    main_interface = "Alpha DCO-iOS-MainInterface"
    require(extension["NSExtensionMainStoryboard"] == main_interface, "extension storyboard name")
    storyboard = main_interface + ".storyboardc"
    for directory in (app, ext):
        require((directory / storyboard).exists(), f"{storyboard} in {directory}")
        for asset in ("Inter_400Regular.ttf", "Inter_700Bold.ttf", "DMMono_400Regular.ttf",
                      "Inter-OFL.txt", "DM-Mono-OFL.txt", "SoftFocus.html"):
            require((directory / asset).is_file(), f"{asset} in {directory}")
        require("<title>Alpha DCO · Soft Focus</title>" in
                (directory / "SoftFocus.html").read_text(encoding="utf-8"),
                f"editor title in {directory}")
    component, = extension["NSExtensionAttributes"]["AudioComponents"]
    for field, expected in dict(type="aumu", subtype="Aj01", manufacturer="HxSc",
                                factoryFunction="IPlugAUViewController_vAlphaJuno", version=256,
                                name="hexsecs: Alpha DCO", description="Alpha DCO").items():
        require(component[field] == expected, field)
    print("Verified", app, component["name"])


if __name__ == "__main__":
    check(Path(sys.argv[1]))
