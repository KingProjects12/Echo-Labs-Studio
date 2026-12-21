#!/usr/bin/env bash
set -eu
# Set SDK (dependency staging), DEB (extracted Debian /usr), QTW (Qt 6.8.3 MinGW).
# Run in the workspace containing EchoLabsStudio and build/win.
src="${ECHO_SRC:-$PWD/EchoLabsStudio}"
out="${ECHO_BUILD:-$PWD/build}"
models="${ECHO_MODELS:-$SDK}"
dest="${1:-$out/portable/Echo Labs Studio}"
mkdir -p "$dest"/{tools,models,licenses,translations,plugins,examples,fonts,shaders}
cp "$out/win/CodeLyricsStudio.exe" "$dest/"
cp "$DEB/lib/gcc/x86_64-w64-mingw32/14-posix"/{libgcc_s_seh-1.dll,libstdc++-6.dll} "$dest/"
cp "$DEB/x86_64-w64-mingw32/lib/libwinpthread-1.dll" "$dest/"
x86_64-w64-mingw32-strip --strip-debug "$dest"/lib{gcc_s_seh-1,stdc++-6,winpthread-1}.dll
for mod in Core Gui Network OpenGL Qml QmlMeta QmlModels QmlNetwork QmlWorkerScript QmlCore Quick QuickControls2 QuickControls2Impl QuickControls2Basic QuickControls2BasicStyleImpl QuickDialogs2 QuickDialogs2QuickImpl QuickDialogs2Utils QuickLayouts QuickTemplates2 LabsFolderListModel Multimedia Svg QuickShapes;do
    cp "$QTW/bin/Qt6$mod.dll" "$dest/"
done
for plugin in platforms/qwindows platforms/qoffscreen imageformats/qsvg imageformats/qjpeg imageformats/qico iconengines/qsvgicon multimedia/windowsmediaplugin tls/qschannelbackend; do
    mkdir -p "$dest/plugins/${plugin%/*}"
    cp "$QTW/plugins/$plugin.dll" "$dest/plugins/$plugin.dll"
done
for module in QML QtCore QtQml QtQml/Models QtQml/WorkerScript QtQuick QtQuick/Window QtQuick/Controls QtQuick/Controls/impl QtQuick/Controls/Basic QtQuick/Controls/Basic/impl QtQuick/Layouts QtQuick/Dialogs QtQuick/Dialogs/quickimpl QtQuick/Templates QtQuick/Shapes Qt/labs/folderlistmodel;do
    mkdir -p "$dest/qml/$module"
    find "$QTW/qml/$module" -maxdepth 1 -type f \( -name qmldir -o -iname '*.dll' -o -iname '*.qml' -o -iname '*.js' \) -exec cp -t "$dest/qml/$module" {} +
done
cp -r "$QTW/qml/QtQuick/Dialogs/quickimpl/qml" "$dest/qml/QtQuick/Dialogs/quickimpl/"
cp "$QTW/translations"/{qtbase_ru,qtdeclarative_ru,qtmultimedia_ru}.qm "$dest/translations/"
cp "$SDK/ffmpeg-9.1-essentials_build/bin"/{ffmpeg,ffprobe}.exe "$dest/tools"
cp "$models"/{ggml-base-q5_1,ggml-small.en-q5_1,ggml-silero-v5.1.2}.bin "$dest/models/"
printf '[Paths]\nPrefix=.\nPlugins=plugins\nQmlImports=qml\nTranslations=translations\n' > "$dest/qt.conf"
cp "$src"/licenses/* "$dest/licenses"
cp "$src"/assets/*.ttf "$dest/fonts/"
cp "$src"/render/blood.hlsl "$dest/shaders/"
cp "$src"/examples/Signal.{mp3,srt,clsproj} "$dest/examples/"
for f in README.txt TESTS.txt;do
    if [ -f "$src/$f" ];then cp "$src/$f" "$dest/";fi
done
if [ -f "$src/packaging/Check.cmd" ];then cp "$src/packaging/Check.cmd" "$dest/";fi
du -sh "$dest"
find "$dest" -name '*.dll' -o -name '*.exe'|while read -r file;do
    x86_64-w64-mingw32-objdump -p "$file"|awk '/DLL Name:/{print tolower($3)}'
done|sort -u >"$out/imports.txt"
find "$dest" -type f -printf '%f\n' |tr '[:upper:]' '[:lower:]'| sort -u >"$out/inventory.txt"
comm -23 "$out/imports.txt" "$out/inventory.txt" >"$out/system-libraries.txt"
cat "$out/system-libraries.txt" | xargs echo
