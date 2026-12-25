#!/usr/bin/env bash
set -euo pipefail
shopt -s inherit_errexit nullglob

usage="usage: packaging/package.sh debian|fedora <folder>
run from the repository, with the build dependencies the recipe names installed. Builds the packages of
the last commit, runs their tests and puts the two in <folder>, without the debug packages"
distro=${1:?$usage}
out=${2:?$usage}
case $distro in
debian | fedora) ;;
*)
  echo "$usage" >&2
  exit 2
  ;;
esac

version=$(sed -n "s/^project('vkdaedalus'.* version *: *'\([^']*\)'.*/\1/p" meson.build)
[ -n "$version" ] || {
  echo "meson.build names no version" >&2
  exit 1
}
mkdir -p "$out"
out=$(cd "$out" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

tree=$work/vkdaedalus-$version
git archive --prefix="vkdaedalus-$version/" HEAD | tar -x -C "$work"
# why: both builders build without a network, so the source they get holds the third-party sources too
(cd "$tree" && meson subprojects download)
rm -rf "$tree/subprojects/packagecache"

case $distro in
debian)
  tar -C "$work" -czf "$work/vkdaedalus_$version.orig.tar.gz" "vkdaedalus-$version"
  cp -r "$tree/packaging/debian" "$tree/debian"
  (cd "$tree" && dpkg-buildpackage --build=binary --unsigned-source --unsigned-changes)
  packages=("$work"/vkdaedalus{,-application}_*.deb)
  ;;
fedora)
  mkdir -p "$work/rpm/SOURCES"
  tar -C "$work" -czf "$work/rpm/SOURCES/vkdaedalus-$version.tar.gz" "vkdaedalus-$version"
  rpmbuild --define "_topdir $work/rpm" -bb "$tree/packaging/rpm/vkdaedalus.spec"
  packages=("$work"/rpm/RPMS/*/vkdaedalus{,-application}-"$version"-*.rpm)
  ;;
esac
[ "${#packages[@]}" -eq 2 ] || {
  echo "the build made ${#packages[@]} of the 2 packages" >&2
  exit 1
}
cp "${packages[@]}" "$out/"
printf 'built %s\n' "${packages[@]##*/}"
