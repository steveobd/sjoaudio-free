#!/bin/bash
# Packages the built plugin as a macOS installer in dist/.
# Usage: packaging/make-installer.sh [build folder]
# Settings, both optional:
#   SIGNING_TEAM_ID  Apple team whose Developer ID certificates sign the plugin and installer. Unsigned without it.
#   NOTARY_PROFILE   Keychain profile saved with "xcrun notarytool store-credentials". Sends the installer to Apple's check.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
build="${1:-$root/build}"
install_location="/Library/Audio/Plug-Ins/Components"
signing_team="${SIGNING_TEAM_ID:-}"
notary_profile="${NOTARY_PROFILE:-}"

if [ -n "$notary_profile" ] && [ -z "$signing_team" ]; then
    echo "NOTARY_PROFILE needs SIGNING_TEAM_ID: Apple only accepts signed installers." >&2
    exit 1
fi

# Prints the fingerprint of the team's certificate of the given kind.
find_certificate() {
    local found
    found="$(security find-identity -v | awk -v kind="\"$1: " -v team="($signing_team)\"" \
        'index($0, kind) && index($0, team) { print $2; exit }')"
    if [ -z "$found" ]; then
        echo "No $1 certificate for team $signing_team in the keychain." >&2
        return 1
    fi
    echo "$found"
}

component="$(find "$build" -path '*_artefacts*' -name '*.component' -type d -prune | head -1)"
if [ -z "$component" ]; then
    echo "No built plugin in $build. Build it first (see README.md)." >&2
    exit 1
fi

read_info() { /usr/libexec/PlistBuddy -c "Print :$1" "$component/Contents/Info.plist"; }
name="$(basename "$component" .component)"
identifier="$(read_info CFBundleIdentifier)"
version="$(read_info CFBundleShortVersionString)"
executable="$component/Contents/MacOS/$(read_info CFBundleExecutable)"
minimum_macos="$(vtool -show-build "$executable" | awk '$1 == "minos" { print $2; exit }')"

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir "$work/payload"
ditto "$component" "$work/payload/$name.component"

installer_signing=()
if [ -n "$signing_team" ]; then
    application_certificate="$(find_certificate "Developer ID Application")"
    installer_certificate="$(find_certificate "Developer ID Installer")"
    codesign --force --options runtime --timestamp --sign "$application_certificate" "$work/payload/$name.component"
    installer_signing=(--sign "$installer_certificate" --timestamp)
fi

# Without this, Installer may update another copy it finds instead of installing to install_location.
pkgbuild --analyze --root "$work/payload" "$work/components.plist" > /dev/null
plutil -replace 0.BundleIsRelocatable -bool NO "$work/components.plist"

pkgbuild --root "$work/payload" --component-plist "$work/components.plist" \
    --identifier "$identifier.installer" --version "$version" \
    --install-location "$install_location" "$work/plugin.pkg" > /dev/null

# Makes Installer refuse Macs the plugin cannot run on.
plutil -create xml1 "$work/requirements.plist"
plutil -insert os -json "[\"$minimum_macos\"]" "$work/requirements.plist"
plutil -insert arch -json "[$(lipo -archs "$executable" | sed 's/[^ ]*/"&"/g; s/ /,/g')]" "$work/requirements.plist"

mkdir -p "$root/dist"
output="$root/dist/${name// /-}-$version.pkg"
productbuild --product "$work/requirements.plist" --package "$work/plugin.pkg" \
    ${installer_signing[@]+"${installer_signing[@]}"} "$output" > /dev/null

if [ -n "$notary_profile" ]; then
    xcrun notarytool submit "$output" --keychain-profile "$notary_profile" --wait >&2
    xcrun stapler staple "$output" >&2
fi
echo "$output"
