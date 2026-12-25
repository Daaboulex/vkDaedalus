Name:           vkdaedalus
Version:        0.1.0
Release:        1%{?dist}
Summary:        Vulkan post-processing layer with an in-game overlay
License:        Zlib AND BSD-3-Clause AND CC0-1.0 AND MIT AND OFL-1.1
URL:            https://github.com/Daaboulex/vkDaedalus
Source0:        %{url}/archive/v%{version}/%{name}-%{version}.tar.gz

BuildRequires:  cmake
BuildRequires:  dbus-daemon
BuildRequires:  dejavu-sans-fonts
BuildRequires:  desktop-file-utils
BuildRequires:  gcc-c++
BuildRequires:  glslang
BuildRequires:  json-devel
BuildRequires:  kf6-breeze-icons
BuildRequires:  kf6-kcolorscheme-devel
BuildRequires:  kf6-kconfig-devel
BuildRequires:  kf6-kguiaddons-devel
BuildRequires:  kf6-kiconthemes-devel
BuildRequires:  kf6-kirigami
BuildRequires:  kf6-qqc2-desktop-style
BuildRequires:  libX11-devel
BuildRequires:  libXi-devel
BuildRequires:  libxcb-devel
BuildRequires:  libxkbcommon-devel
BuildRequires:  libyaml-devel
BuildRequires:  meson
BuildRequires:  plasma-breeze-common
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  qt6-qtsvg
BuildRequires:  spirv-headers-devel
BuildRequires:  sqlite-devel
BuildRequires:  vulkan-headers
BuildRequires:  vulkan-loader-devel
BuildRequires:  wayland-devel
BuildRequires:  wayland-protocols-devel
Requires:       vulkan-loader
Recommends:     %{name}-application = %{version}-%{release}

%description
vkDaedalus runs ReShade shaders and its own effects over a Vulkan game, on
Wayland and X11, and switches frame generation, all set in the game from an
overlay. This package holds the layer and the commands that start a game with
it.

%package application
Summary:        The desktop application of vkDaedalus
License:        Zlib
Requires:       %{name} = %{version}-%{release}
Requires:       hicolor-icon-theme
Requires:       kf6-breeze-icons
Requires:       kf6-kirigami
Requires:       kf6-qqc2-desktop-style
Requires:       plasma-breeze-common
Requires:       qt6-qtdeclarative
Requires:       qt6-qtsvg

%description application
The desktop application that switches vkDaedalus on for the games of Steam,
Lutris, Heroic and Faugus Launcher and manages, exports and imports its
profiles.

%prep
%autosetup

%build
%define _vpath_builddir build
%meson --buildtype=release
%meson_build
%define _vpath_builddir build-application
%meson --buildtype=release -Dwith_so=false -Dwith_json=false -Dwith_app=true
%meson_build

%check
%define _vpath_builddir build
%meson_test
%define _vpath_builddir build-application
%meson_test

%install
%define _vpath_builddir build
%meson_install
%define _vpath_builddir build-application
%meson_install
packaging/licences.sh %{buildroot}%{_docdir}/%{name}
desktop-file-validate %{buildroot}%{_datadir}/applications/io.github.daaboulex.vkdaedalus.desktop

%files
%{_docdir}/%{name}/
%{_bindir}/vkdaedalus-frame-order
%{_bindir}/vkdaedalus-games
%{_bindir}/vkdaedalus-profile
%{_bindir}/vkdaedalus-run
%{_bindir}/vkdaedalus-test-shaders
%{_libdir}/libvkdaedalus.so
%{_libdir}/libvkdaedalus-input-hook.so
%{_datadir}/%{name}/
%{_datadir}/vulkan/implicit_layer.d/vkdaedalus.json

%files application
%license LICENSE
%{_bindir}/vkdaedalus
%{_datadir}/applications/io.github.daaboulex.vkdaedalus.desktop
%{_datadir}/icons/hicolor/scalable/apps/io.github.daaboulex.vkdaedalus.svg
%{_datadir}/icons/hicolor/symbolic/apps/io.github.daaboulex.vkdaedalus-symbolic.svg

%changelog
* Fri Dec 25 2026 Daaboulex <39669593+Daaboulex@users.noreply.github.com> - 0.1.0-1
- First package
