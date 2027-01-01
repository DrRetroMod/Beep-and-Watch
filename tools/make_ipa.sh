#!/bin/sh
# Builds build/BeepWatch.ipa for iPhone and iPad. It carries no developer signature: the tool that installs it adds yours.
set -e
cd "$(dirname "$0")/.."
cmake -S . -B build/ios-os -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_BUILD_TYPE=Release
rm -rf build/ios-os/BeepWatch.app # or files that are no longer part of it stay inside
cmake --build build/ios-os -j3 --target beepwatch
rm -rf build/ipa build/BeepWatch.ipa
mkdir -p build/ipa/Payload
cp -R build/ios-os/BeepWatch.app build/ipa/Payload/
strip -x build/ipa/Payload/BeepWatch.app/BeepWatch
codesign --force -s - build/ipa/Payload/BeepWatch.app
(cd build/ipa && zip -qry ../BeepWatch.ipa Payload)
rm -rf build/ipa
echo "build/BeepWatch.ipa"
