# assemblycore-ide.spec -- AssemblyCoreIDE and the command-line tools (asmc, asmsim, asmdis, asmhw, asmblk) for Rocky Linux 8
# (x86_64), compiled ON Rocky 8 and carrying a private copy of the Qt 6.5 runtime.
#
# Why compiled on Rocky 8: a program built on a current Ubuntu needs glibc 2.38; Rocky 8 has 2.28. Built here (gcc-toolset-12
# against Rocky's own glibc) it needs nothing newer than Rocky 8 has.
# Why Qt is inside: Rocky 8 has no Qt 6, and the target PC (private network, no administrator rights for the user) may not reach
# a Rocky repository. The official Qt 6.5.3 linux binaries (built for RHEL 8, glibc 2.28) are copied unmodified into
# <privdir>/lib and <privdir>/plugins. Qt 6 finds its plugins relative to libQt6Core, so no qt.conf is needed.
# libxcb-cursor (needed by Qt 6.5's xcb platform plugin) is not in the Rocky 8 repositories: it is taken from the EPEL 8 package
# xcb-util-cursor (signature checked with the EPEL 8 key before use), together with the xcb-util libraries the plugin needs,
# copied from this build machine's Rocky packages.
#
# Build it with ./build_rpm.sh (in the Rocky8Build WSL distro). Defines it needs:
#   qtdir           the Qt 6.5.3 gcc_64 folder (bin/ lib/ plugins/)
#   cursor_rpm      the EPEL 8 xcb-util-cursor .rpm
# `--without check` skips the test run (ctest, offscreen).

%bcond_without check

%global debug_package %{nil}
%global _binary_payload w7.xzdio
%global _build_id_links none
# The private libraries are inside the package: they must not become Requires (dnf would fetch what is bundled to avoid
# needing it) nor be advertised as Provides. Everything else they link against stays a normal, generated Requires.
%global __requires_exclude ^lib(Qt6|icu(i18n|uc|data)|xcb-(cursor|util|image|icccm|keysyms|render-util)|xkbcommon-x11)
%global __provides_exclude_from ^%{privdir}/.*$
# rpmbuild would otherwise strip or "fix" the copied Qt libraries and their RUNPATH ($ORIGIN): leave them as they are.
%global __brp_strip %{nil}
%global __brp_strip_static_archive %{nil}
%global __brp_strip_comment_note %{nil}
%global __os_install_post %{nil}

%global privdir %{_libdir}/%{name}

Name:           assemblycore-ide
Version:        2026.12.14
Release:        1%{?dist}
Summary:        AssemblyCore assembler, simulator and IDE for the Sensor Micro-Sequencer ISA (Qt 6 GUI and command-line tools)
# ---- adjust to your organisation's policy before distributing ----
# Qt 6.5.3 inside is LGPLv3; libxcb-cursor and the xcb-util libraries are MIT (see the NOTICE installed with the package).
License:        Proprietary and LGPLv3 and MIT
URL:            https://example.invalid/assemblycore
ExclusiveArch:  x86_64
BuildRequires:  gcc-toolset-12-gcc-c++
BuildRequires:  cmake >= 3.16
BuildRequires:  make
# the system copies taken into the package (named so a missing one fails the build here, not on the target)
BuildRequires:  xcb-util
BuildRequires:  xcb-util-image
BuildRequires:  xcb-util-wm
BuildRequires:  xcb-util-keysyms
BuildRequires:  xcb-util-renderutil
BuildRequires:  libxkbcommon-x11
Source0:        %{name}-%{version}.tar.gz
Source1:        assemblycore-ide.desktop
Source2:        NOTICE

%description
AssemblyCoreIDE: write, assemble, simulate and debug programs for the Main and Peri sequencers of the Sensor Micro-Sequencer
(MicroISA spec v31), as text or as blocks, and build their EEPROM image. With the command-line tools asmc (assembler), asmsim
(simulator), asmdis (disassembler), asmhw (hardware description) and asmblk (block files), and the sample projects.

This package carries its own copy of the Qt 6.5.3 runtime (in %{privdir}); it does not need Qt installed.

%prep
%setup -q

%build
. /opt/rh/gcc-toolset-12/enable
# DT_RPATH (not RUNPATH: --disable-new-dtags) of exactly $ORIGIN/../lib: the private Qt next to bin/. CMAKE_SKIP_RPATH keeps
# CMake from adding the build machine's Qt folder. The backslash keeps the shell from expanding $ORIGIN.
cmake -S . -B build \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_PREFIX_PATH=%{qtdir} \
      -DCMAKE_SKIP_RPATH=ON \
      '-DCMAKE_EXE_LINKER_FLAGS=-Wl,--disable-new-dtags,-rpath,\$ORIGIN/../lib'
cmake --build build %{?_smp_mflags}
readelf -d build/AssemblyCoreIDE/ui/AssemblyCoreIDE | grep -E '\(RPATH\).*Library rpath: \[\$ORIGIN/\.\./lib\]$'

%if %{with check}
%check
. /opt/rh/gcc-toolset-12/enable
# The build tree has no private libraries next to the programs: run against the build machine's Qt folder.
QT_QPA_PLATFORM=offscreen LD_LIBRARY_PATH=%{qtdir}/lib ctest --test-dir build --output-on-failure
%endif

%install
dest=%{buildroot}%{privdir}
install -d "$dest/bin" "$dest/lib" "$dest/plugins" %{buildroot}%{_bindir}

install -p -m 0755 build/AssemblyCoreIDE/ui/AssemblyCoreIDE "$dest/bin/AssemblyCoreIDE"
for t in asmc asmsim asmdis asmhw asmblk; do install -p -m 0755 "build/$t" "$dest/bin/$t"; done

# Qt plugins the IDE uses on a desktop (X11) and for headless runs.
for p in platforms/libqxcb.so platforms/libqoffscreen.so platforms/libqminimal.so \
         xcbglintegrations/libqxcb-glx-integration.so xcbglintegrations/libqxcb-egl-integration.so \
         imageformats/libqgif.so imageformats/libqico.so imageformats/libqjpeg.so \
         platforminputcontexts/libcomposeplatforminputcontextplugin.so; do
    [ -f "%{qtdir}/plugins/$p" ] || { echo "missing Qt plugin $p" >&2; exit 1; }
    install -d "$dest/plugins/$(dirname "$p")"
    install -p -m 0755 "%{qtdir}/plugins/$p" "$dest/plugins/$p"
done

# Every library of the Qt folder the programs and those plugins need, followed through their own dependencies.
need() { LD_LIBRARY_PATH=%{qtdir}/lib ldd "$1" | awk '/=> \// {print $3}' | grep "^%{qtdir}/lib/" || true; }
todo=$(ls "$dest/bin"/* $(find "$dest/plugins" -name '*.so'))
seen=""
while [ -n "$todo" ]; do
    next=""
    for f in $todo; do
        for l in $(need "$f"); do
            case " $seen " in *" $l "*) ;; *) seen="$seen $l"; next="$next $l";; esac
        done
    done
    todo=$next
done
for l in $seen; do
    base=$(basename "$l")
    real=$(readlink -f "$l")
    install -p -m 0755 "$real" "$dest/lib/$base"
done

# libxcb-cursor from the EPEL 8 package, and the xcb-util libraries of this Rocky 8 machine the xcb plugin needs.
rpm2cpio %{cursor_rpm} | (cd "$dest/lib" && cpio -id --quiet './usr/lib64/libxcb-cursor.so.0.0.0')
mv "$dest/lib/usr/lib64/libxcb-cursor.so.0.0.0" "$dest/lib/libxcb-cursor.so.0" && rm -rf "$dest/lib/usr"
for l in libxcb-util.so.1 libxcb-image.so.0 libxcb-icccm.so.4 libxcb-keysyms.so.1 libxcb-render-util.so.0 libxkbcommon-x11.so.0; do
    install -p -m 0755 "$(readlink -f /usr/lib64/$l)" "$dest/lib/$l"
done

# The sample projects and the documents, where the IDE looks for them (next to bin/: up to 4 folders above the program),
# and the user manual (Guide_Manual.md/.pdf) with the example files its steps use (guide/).
cp -a sample docs guide Guide_Manual.md Guide_Manual.pdf "$dest/"
# The sensor definitions the hardware designer imports (it looks for lib/sensors next to bin/ and in the folders above).
install -d "$dest/lib/sensors" && cp -p lib/sensors/* "$dest/lib/sensors/"
find "$dest/sample" -depth \( -name 'out*' -type d -o -name '*.bak' -o -name '.acide' \) -exec rm -rf {} +
find "$dest/guide" -depth \( -name '*.bak' -o -name '.acide' -o -name '__pycache__' \) -exec rm -rf {} +    # guide/example_ch2/out is reference output: kept

for t in asmc asmsim asmdis asmhw asmblk; do ln -s %{privdir}/bin/$t %{buildroot}%{_bindir}/$t; done
ln -s %{privdir}/bin/AssemblyCoreIDE %{buildroot}%{_bindir}/assemblycore-ide
install -D -p -m 0644 %{SOURCE1} %{buildroot}%{_datadir}/applications/assemblycore-ide.desktop
install -D -p -m 0644 %{SOURCE2} %{buildroot}%{_datadir}/licenses/%{name}/NOTICE

%files
%{privdir}
%{_bindir}/assemblycore-ide
%{_bindir}/asmc
%{_bindir}/asmsim
%{_bindir}/asmdis
%{_bindir}/asmhw
%{_bindir}/asmblk
%{_datadir}/applications/assemblycore-ide.desktop
%license %{_datadir}/licenses/%{name}/NOTICE

%changelog
* Mon Dec 14 2026 AssemblyCore <placeholder@example.invalid> - 2026.12.14-1
- First Rocky Linux 8 package: IDE and command-line tools with a private Qt 6.5.3 runtime.
