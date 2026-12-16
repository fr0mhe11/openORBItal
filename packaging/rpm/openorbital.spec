%global debug_package %{nil}

Name:           openorbital
Version:        0.4.1
Release:        1%{?dist}
Summary:        Cross-platform Qt 6 / Kirigami manager for your own orbi.kr posts
License:        GPL-3.0-only
URL:            https://github.com/fr0mhe11/openORBItal
Source0:        %{name}-%{version}.tar.gz
BuildArch:      x86_64
Requires:       qt6qmlimport(org.kde.kirigami)

%description
View, back up (JSON/CSV), lock, or safely delete your own orbi.kr posts through
a native Qt 6 / Kirigami GUI. Supports both standard login and off-the-record
embedded browser social login (Apple, Kakao, Naver), with zero auto-persistence
of credentials or session cookies.

%prep
%setup -q

%install
rm -rf %{buildroot}
mkdir -p %{buildroot}
cp -a usr %{buildroot}/

%files
%license /usr/share/licenses/openorbital/LICENSE
/usr/bin/openorbital
/usr/share/applications/openorbital.desktop
/usr/share/icons/hicolor/128x128/apps/openorbital.png
/usr/share/icons/hicolor/256x256/apps/openorbital.png
/usr/share/icons/hicolor/512x512/apps/openorbital.png

%changelog
* Wed Dec 16 2026 fr0mhe11 <noreply@github.com> - 0.4.1-1
- Fix login failing for passwords containing '+' or '%'
- Stop delete batches and timeline loading at once on session expiry
- Honour Retry-After on timeline 429 responses
- Fix fetch limit counting other authors' posts
- Neutralise spreadsheet formulas in CSV backups; never overwrite same-second backups
- Parse quoted CSV fields correctly when importing delete locks

* Mon Nov 30 2026 fr0mhe11 <noreply@github.com> - 0.4.0-1
- Native C++20 + Qt 6 + Kirigami rewrite
- Added off-the-record embedded browser social/web login
- Added 3-layer delete lock manager and responsive mobile/desktop UI

