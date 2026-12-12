Name:           aymm
Version:        0.1.7
Release:        1%{?dist}
Summary:        Wayland-native desktop pet that chases your cursor under Hyprland

License:        CC-BY-NC-4.0 AND HPND-sell-variant AND MIT
URL:            https://github.com/palumbou/another_your_meowmeow_mate
# From the checked-out branch, prepare the local source for rpmbuild with
# git archive --prefix=aymm-%{version}-feature-queen-bianca-mode/ --output=aymm-%{version}-feature-queen-bianca-mode-source.tar.gz HEAD
Source0:        %{name}-%{version}-feature-queen-bianca-mode-source.tar.gz

BuildRequires:  cmake
BuildRequires:  gcc-c++
BuildRequires:  pkgconfig(wayland-client)
BuildRequires:  wayland-devel
BuildRequires:  wayland-protocols-devel
BuildRequires:  pkgconfig(cairo)
BuildRequires:  pkgconfig(pangocairo)

Recommends: pipewire-utils

%description
Another Your MeowMeow Mate is a Wayland-native desktop pet inspired by oneko. It runs as an
overlay layer-shell surface and chases the global cursor by polling Hyprland's
IPC socket — no X11/XWayland involved. Includes an optional Pomodoro mode
and a Waybar custom-module integration.

%prep
%autosetup -n %{name}-%{version}-feature-queen-bianca-mode -p1

%build
%cmake -DCMAKE_BUILD_TYPE=Release
%cmake_build

%install
%cmake_install

%check
%ctest

%files
%license LICENSE
%doc README.md
%{_bindir}/aymm
%{_datadir}/aymm/
%{_datadir}/applications/aymm.desktop
%{_prefix}/lib/systemd/user/aymm.service

%changelog
* Mon May 04 2026 Ugo Palumbo <ugo.palumbo@example> - 0.1.0-1
- Initial package.
