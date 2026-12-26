#!/bin/sh
# Builds the port for the Steam Deck and other Linux PCs, with SDL2 inside, and packs it: dist/sf2dosdecomp-linux.tar.gz
#
# Run it in Valve's Steam Runtime 3 SDK, so that it runs on any Linux of 2020 or later:
#   docker run --rm -v "$PWD:/src" -w /src registry.gitlab.steamos.cloud/steamrt/sniper/sdk tools/package_linux.sh
set -e
cd "$(dirname "$0")/.."
version=2.30.9
sha256=24b574f71c87a763f50704bbb630cbe38298d544a1f890f099a4696b1d6beba4
b=build/deck
mkdir -p $b dist
if [ ! -d $b/SDL2-$version ]; then
    [ -f $b/sdl.tar.gz ] || curl -fsSL -o $b/sdl.tar.gz https://github.com/libsdl-org/SDL/releases/download/release-$version/SDL2-$version.tar.gz
    echo "$sha256  $b/sdl.tar.gz" | sha256sum -c -
    tar xzf $b/sdl.tar.gz -C $b
fi
if [ ! -f $b/sdl/lib/libSDL2.a ]; then
    cmake -S $b/SDL2-$version -B $b/sdl-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF \
        -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_PREFIX="$PWD/$b/sdl" > $b/sdl.log
    cmake --build $b/sdl-build --target install >> $b/sdl.log
fi
cmake -S . -B $b/sf2 -G Ninja -DSF2_STATIC=ON -DSDL2_DIR="$PWD/$b/sdl/lib/cmake/SDL2"
cmake --build $b/sf2
pack=$(mktemp -d)
mkdir -p "$pack/sf2dosdecomp/gamefiles"
install -s -m 755 $b/sf2/sf2dosdecomp "$pack/sf2dosdecomp/"
cp README.md CHANGELOG.md LICENSE icon/icon.png "$pack/sf2dosdecomp/"
mkdir "$pack/sf2dosdecomp/docs"
cp docs/EXTRAS.md "$pack/sf2dosdecomp/docs/"
cp third_party/LICENSES.txt "$pack/sf2dosdecomp/LICENSE-others.txt"
cp $b/SDL2-$version/LICENSE.txt "$pack/sf2dosdecomp/LICENSE-SDL2.txt"
cp third_party/mt32emu/COPYING.LESSER.txt "$pack/sf2dosdecomp/LICENSE-mt32emu.txt"
python3 tools/get_soundfont.py $b
cp $b/soundfont.sf2 $b/LICENSE-soundfont.txt "$pack/sf2dosdecomp/"
echo "Put SF2.EXE and the .SF2 files of your copy of Street Fighter II for DOS here." > "$pack/sf2dosdecomp/gamefiles/put your game files here.txt"
cp tools/portable.txt "$pack/sf2dosdecomp/"
tar czf dist/sf2dosdecomp-linux.tar.gz -C "$pack" --owner=0 --group=0 sf2dosdecomp
ls -l dist/sf2dosdecomp-linux.tar.gz
