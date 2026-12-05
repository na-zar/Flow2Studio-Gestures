#!/bin/bash
# Optional plain DMG: no inherited bitmap artwork, Applications symlink, or launch.
set -euo pipefail
studio_root="$(cd -- "$(dirname -- "$0")/.." && pwd)"
if [[ "$(uname -s)" != Darwin ]]; then echo 'Build the DMG on a Mac.'; exit 1; fi
studio_python="$(command -v python3 || /usr/bin/xcrun --find python3)"
bash "$studio_root/scripts/build-app.sh"
studio_version="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$studio_root/dist/Flow2Studio.app/Contents/Info.plist")"
studio_stage="$(mktemp -d "${TMPDIR:-/tmp}/flow2-dmg.XXXXXX")"
studio_mount=""
cleanup_dmg(){
 if [[ -n "$studio_mount" ]]; then /usr/bin/hdiutil detach "$studio_mount" >/dev/null 2>&1 || true; fi
 rm -rf -- "$studio_stage"
}
trap cleanup_dmg EXIT
mkdir -p "$studio_stage/content"
/usr/bin/ditto "$studio_root/dist/Flow2Studio.app" "$studio_stage/content/Flow2Studio.app"
"$studio_python" "$studio_root/scripts/verify-distribution.py" "$studio_root" --app "$studio_stage/content/Flow2Studio.app"
studio_dmg="$studio_root/dist/Flow2Studio-$studio_version.dmg"
"$studio_python" "$studio_root/scripts/unmount-dmg.py" "$studio_dmg"
/usr/bin/hdiutil create -ov -fs HFS+ -volname "Flow2Studio Gestures $studio_version" -srcfolder "$studio_stage/content" -format UDZO "$studio_dmg"
/usr/bin/hdiutil verify "$studio_dmg"
if [[ "${FLOW2_SIGN_IDENTITY:--}" != - ]]; then
 /usr/bin/codesign --force --timestamp --sign "$FLOW2_SIGN_IDENTITY" --identifier io.github.na-zar.Flow2StudioGestures.dmg "$studio_dmg"
fi
if [[ -n "${FLOW2_NOTARY_PROFILE:-}" ]]; then
 if [[ "${FLOW2_SIGN_IDENTITY:--}" == - ]]; then echo 'A Developer ID signing identity is required for notarization.'; exit 1; fi
 /usr/bin/xcrun notarytool submit "$studio_dmg" --keychain-profile "$FLOW2_NOTARY_PROFILE" --wait
 /usr/bin/xcrun stapler staple "$studio_dmg"
 /usr/bin/xcrun stapler validate "$studio_dmg"
fi
(
 cd "$studio_root/dist"
 /usr/bin/shasum -a 256 "Flow2Studio-$studio_version.dmg" "Flow2Studio-$studio_version-source.zip" > SHA256SUMS
)
echo "Built: $studio_dmg (not opened; DMG mounting and Finder rendering not validated)"
