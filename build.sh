set -eu
version=$(tr -d '\r\n' < VERSION)
export DEVKITPRO=/opt/devkitpro
export DEVKITA64=$DEVKITPRO/devkitA64
export PATH=$DEVKITPRO/tools/bin:$DEVKITA64/bin:$PATH
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
export SOURCE_DATE_EPOCH=1704067200
cp -r source "$d/"
uam -s comp -o "$d/composite.dksh" source/composite.comp
{
 echo 'static const unsigned char compositeCode[] = {'
 od -An -v -tu1 "$d/composite.dksh" | awk '{for(i=1;i<=NF;i++)printf "%s,",$i;print ""}'
 echo '};'
} > "$d/source/composite_blob.h"
cp "$DEVKITPRO/examples/switch/templates/application/Makefile" "$d/"
sed -i 's/^LIBS[[:space:]]*:= -lnx/LIBS := -Wl,--start-group -lSDL2_mixer -lmpg123 -lopusfile -lopus -lFLAC -lmodplug -lvorbisfile -lvorbis -logg -lSDL2 -lEGL -lglapi -ldrm_nouveau -lfreetype -lharfbuzz -lpng -lbz2 -lz -lstdc++ -lm -ldeko3d -lnx -Wl,--end-group/;s|^CFLAGS.*+=.*-D__SWITCH__|& -I/opt/devkitpro/portlibs/switch/include/freetype2 -I/opt/devkitpro/portlibs/switch/include/SDL2|' "$d/Makefile"
sed -i 's/^INCLUDES[[:space:]]*:=.*/INCLUDES := source/;s/-fno-exceptions/-fexceptions -std=gnu++17 -Wno-unknown-pragmas -I\/opt\/devkitpro\/portlibs\/switch\/include\/SDL2/' "$d/Makefile"
(cd "$d" && make -j4 TARGET=cs2 APP_TITLE="CS2 NX" APP_AUTHOR="postskt" APP_VERSION="$version")
cp "$d/cs2.nro" .


