#!/usr/bin/env bash
# build_rpm.sh -- build the assemblycore-ide RPM from this checkout, ON Rocky Linux 8 (the Rocky8Build WSL distro).
#
#   packaging/rocky8/build_rpm.sh QTDIR CURSOR_RPM [OUTPUT_DIR] [--without check]
#     QTDIR       the Qt 6.5.3 gcc_64 folder (e.g. /mnt/d/WSL/qt6.5.3_gcc_64)
#     CURSOR_RPM  EPEL 8 xcb-util-cursor-0.1.3-9.el8.x86_64.rpm (check it first: rpmkeys -K with RPM-GPG-KEY-EPEL-8)
#     OUTPUT_DIR  defaults to <repo>/dist/rocky8
# Needs on the build machine: gcc-toolset-12-gcc-c++ cmake make rpm-build cpio, and the xcb-util packages listed in the spec.
set -euo pipefail
here=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
root=$(cd "$here/../.." && pwd)
qtdir=${1:?QTDIR}; cursor=${2:?CURSOR_RPM}; out=${3:-$root/dist/rocky8}; shift 2; [ $# -gt 0 ] && shift || true
extra=("$@")
grep -qE '^(ID|ID_LIKE)=.*(rhel|rocky)' /etc/os-release || echo "WARNING: not Rocky/RHEL: the result may need a newer glibc than Rocky 8 has" >&2
[ -f "$qtdir/lib/libQt6Core.so.6" ] || { echo "no Qt 6 in $qtdir" >&2; exit 1; }
ver=$(sed -n 's/^Version:[[:space:]]*//p' "$here/assemblycore-ide.spec")
top=$(mktemp -d); trap 'rm -rf "$top"' EXIT
mkdir -p "$top"/{SOURCES,SPECS,RPMS,SRPMS,BUILD,BUILDROOT}
tar -C "$root" --exclude=./dist --exclude='./build*' --exclude=./.git --exclude=./packaging \
    --exclude='./sample/*/out*' --exclude='*.bak' --exclude='.acide' \
    --transform "s,^\.,assemblycore-ide-$ver," -czf "$top/SOURCES/assemblycore-ide-$ver.tar.gz" .
cp "$here/assemblycore-ide.desktop" "$here/NOTICE" "$top/SOURCES/"
cp "$here/assemblycore-ide.spec" "$top/SPECS/"
rpmbuild --define "_topdir $top" --define "qtdir $qtdir" --define "cursor_rpm $(readlink -f "$cursor")" "${extra[@]}" -bb "$top/SPECS/assemblycore-ide.spec"
mkdir -p "$out"; cp "$top"/RPMS/*/*.rpm "$out/"
for f in "$out"/assemblycore-ide-$ver-*.x86_64.rpm; do
    echo "== $f"; rpm -qpi "$f" | grep -E "^(Name|Version|Release|Size)"
    echo "-- requires:"; rpm -qp --requires "$f" | sed 's/^/   /'
done
echo "Install (root):  dnf install ./assemblycore-ide-*.x86_64.rpm     Run: assemblycore-ide   asmc --help"
