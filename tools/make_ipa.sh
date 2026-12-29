#!/bin/sh
# Builds build/Crystal32.ipa for iPhone and iPad. It carries no developer signature: the tool that installs it adds yours.
set -e
cd "$(dirname "$0")/.."
cmake -S . -B build/ios-os -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_BUILD_TYPE=Release
cmake --build build/ios-os -j3 --target crystal32
rm -rf build/ipa build/Crystal32.ipa
mkdir -p build/ipa/Payload
cp -R build/ios-os/Crystal32.app build/ipa/Payload/
strip -x build/ipa/Payload/Crystal32.app/Crystal32
codesign --force -s - build/ipa/Payload/Crystal32.app
(cd build/ipa && zip -qry ../Crystal32.ipa Payload)
rm -rf build/ipa
echo "build/Crystal32.ipa"
