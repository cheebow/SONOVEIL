// The installation check of the SONOVEIL installer (scripts/package.sh puts this text into the installer; docs/DECISIONS.md D-105).
// Installer runs sonoveilInstallationCheck() before it installs anything. The check only reads. It refuses, and nothing is
// installed or changed, when one of the three places SONOVEIL installs to holds something that is not SONOVEIL:
//   - a bundle with another bundle identifier (another product that happens to have the same name), or
//   - something that is not a bundle at all (a plain folder or a file with that name).
// Without the check, Installer replaces whatever has that name. An installed SONOVEIL (any version) and an empty place are fine.
// @NAME@ and @BUNDLE_ID@ are filled in by scripts/package.sh. Tests: scripts/test_installer_check.sh.
var SONOVEIL_NAME = "@NAME@";
var SONOVEIL_BUNDLE_ID = "@BUNDLE_ID@";
var SONOVEIL_PLACES = [
    "/Library/Audio/Plug-Ins/VST3/" + SONOVEIL_NAME + ".vst3",
    "/Library/Audio/Plug-Ins/Components/" + SONOVEIL_NAME + ".component",
    "/Applications/" + SONOVEIL_NAME + ".app"
];

// Returns null when the installation may go on, otherwise { title, message }.
// existsAtPath(path) -> bool; bundleAtPath(path) -> the bundle's Info.plist values, or null when it is not a bundle.
function sonoveilInstallProblem(places, existsAtPath, bundleAtPath) {
    for (var i = 0; i < places.length; i++) {
        if (!existsAtPath(places[i])) continue;
        var info = bundleAtPath(places[i]);
        var found = info && info.CFBundleIdentifier ? String(info.CFBundleIdentifier) : "";
        if (found === SONOVEIL_BUNDLE_ID) continue;
        return {
            title: "Something that is not " + SONOVEIL_NAME + " is in the way",
            message: places[i] + " exists, but it is not " + SONOVEIL_NAME +
                     (found === "" ? " (it has no bundle identifier)" : " (its identifier is " + found + ")") +
                     ". Installing would replace it, so nothing was installed or changed. " +
                     "Move it somewhere else or rename it, then run this installer again."
        };
    }
    return null;
}

// The entry point named in <installation-check script="sonoveilInstallationCheck()"/>.
function sonoveilInstallationCheck() {
    var problem = sonoveilInstallProblem(SONOVEIL_PLACES,
                                       function (path) { return system.files.fileExistsAtPath(path); },
                                       function (path) { return system.files.bundleAtPath(path); });
    if (problem === null) return true;
    my.result.title = problem.title;
    my.result.message = problem.message;
    my.result.type = "Fatal";
    return false;
}
