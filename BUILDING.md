# Building Justly from source

Justly is built with CMake and requires:

- Qt6 (Core, Gui, Svg, Test, Widgets)
- FluidSynth
- libxml2
- zlib
- The musescore soundfont

Run all the commands below from the Justly folder.

## Flatpak

Install [Flatpak](https://flatpak.org/setup/) and Flathub, and flatpak-builder (on Ubuntu, `sudo apt-get install -y flatpak-builder`). Then run:

```sh
flatpak install flathub org.kde.Sdk//6.11 # install the KDE SDK
flatpak-builder --user --install --force-clean flatpak-build linux/io.github.bramtayl.Justly.yml # build and install justly
flatpak run io.github.bramtayl.Justly # run justly
```

## Ubuntu

Run:

```sh
sudo apt-get install -y build-essential # to compile C++
sudo apt-get install -y cmake # install cmake
sudo apt-get install -y libfluidsynth-dev # install fluidsynth with headers
sudo apt-get install -y qt6-base-dev # install qt with headers
sudo apt-get install -y libqt6svg6-dev # install the qt svg add-on with headers
sudo apt-get install -y libxml2-dev # install libxml2 with headers
sudo apt-get install -y zlib1g-dev # install zlib with headers
sudo apt-get install -y curl # to download the musescore soundfont
curl --fail --location --output share/MS_Basic.sf3 "https://github.com/musescore/MuseScore/raw/v4.7.4/share/sound/MS%20Basic.sf3" # install the musescore soundfont
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release # configure cmake
cmake --build build # build justly
cmake --install build --prefix install # install justly
```

The Justly executable will be in the `bin` subfolder of the `install` folder.
For a native look, install `qt6-gtk-platformtheme`.

## MacOS

Install [Homebrew](https://brew.sh). Then run:

```sh
brew install cmake # install cmake
brew install fluid-synth # install fluidsynth
brew install libxml2 # install libxml2
brew install qt # install qt
curl --fail --location --output share/MS_Basic.sf3 "https://github.com/musescore/MuseScore/raw/v4.7.4/share/sound/MS%20Basic.sf3" # install the musescore soundfont
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release # configure cmake
cmake --build build # build justly
cmake --install build --prefix install # install justly
```

The Justly bundle will be directly in the `install` folder.

## Windows

In PowerShell:

```powershell
winget install --accept-source-agreements --accept-package-agreements Microsoft.VisualStudio.2022.Community --override "--add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended --passive" # to compile C++
winget install Git.Git # to install vcpkg
winget install Kitware.CMake # install cmake
winget install miurahr.aqtinstall # to install qt
```

Open a new PowerShell to find the new dependencies. Then:

```powershell
aqt install-qt windows desktop 6.10.1 win64_msvc2022_64 --outputdir C:\Qt # install qt
git clone https://github.com/microsoft/vcpkg C:\vcpkg # download vcpkg
C:\vcpkg\bootstrap-vcpkg.bat # install vcpkg
curl.exe --fail --location --output share/MS_Basic.sf3 "https://github.com/musescore/MuseScore/raw/v4.7.4/share/sound/MS%20Basic.sf3" # install the musescore soundfont
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DQt6_ROOT=C:/Qt/6.10.1/msvc2022_64 # configure cmake
cmake --build build --config Release # build justly
cmake --install build --config Release --prefix install # install justly
```

The Justly executable will be in the `bin` subfolder of the `install` folder.

On ARM64 Windows, install Qt with `aqt install-qt windows_arm64 desktop 6.10.1 win64_msvc2022_arm64 --outputdir C:\Qt`, and configure with `-DQt6_ROOT=C:/Qt/6.10.1/msvc2022_arm64`.
