#!/usr/bin/env bash
set -euo pipefail
shopt -s inherit_errexit nullglob

usage="usage: packaging/distro-check.sh arch|debian|fedora
run as root in that distro, from the repository. Builds the packages from packaging/ with their tests,
removes the build dependencies, installs the packages, loads the layer into a Vulkan program on the
software driver, starts the application offscreen, uninstalls both and fails on any path they leave"
distro=${1:?$usage}
case $distro in
arch | debian | fedora) ;;
*)
  echo "$usage" >&2
  exit 2
  ;;
esac

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
git config --system --add safe.directory "$PWD"

installed() {
  case $distro in
  arch) pacman -Qq ;;
  debian) dpkg-query --show --showformat '${db:Status-Status} ${Package}\n' | awk '$1 == "installed" { print $2 }' ;;
  fedora) rpm -qa --queryformat '%{NAME}\n' ;;
  esac | LC_ALL=C sort -u
}

install_from_the_distro() {
  case $distro in
  arch) pacman -S --noconfirm --needed "$@" ;;
  debian) apt-get install -y --no-install-recommends "$@" ;;
  fedora) dnf install -y --setopt=install_weak_deps=False "$@" ;;
  esac
}

prepare() {
  local needed
  case $distro in
  arch)
    pacman -Syu --noconfirm --needed base-devel
    installed >"$work/base"
    needed=$(bash -c 'source packaging/arch/PKGBUILD && printf "%s\n" "${makedepends[@]}" "${checkdepends[@]}"')
    mapfile -t needed <<<"$needed"
    install_from_the_distro "${needed[@]}"
    ;;
  debian)
    apt-get update
    install_from_the_distro build-essential devscripts equivs
    installed >"$work/base"
    (cd "$work" && mk-build-deps --install --remove --tool 'apt-get -y --no-install-recommends' "$OLDPWD/packaging/debian/control")
    ;;
  fedora)
    dnf install -y dnf5-plugins
    # why: the Cisco codec repository Fedora enables times out on runners, and nothing here needs H.264
    dnf config-manager setopt fedora-cisco-openh264.enabled=0
    dnf install -y rpm-build shadow-utils util-linux
    installed >"$work/base"
    dnf builddep -y packaging/rpm/vkdaedalus.spec
    ;;
  esac
  useradd --create-home builder
}

build() {
  chmod a+x "$work"
  install -d -o builder "$work/packages"
  case $distro in
  arch)
    git init --quiet --bare --initial-branch=main "$work/source.git"
    git -C "$work/source.git" config receive.shallowUpdate true
    git push --quiet "$work/source.git" HEAD:refs/heads/main
    # why: the recipe names the repository on GitHub, whose main is not the commit under test
    sed "s|git+https://github.com/Daaboulex/vkDaedalus.git|git+file://$work/source.git|" packaging/arch/PKGBUILD >"$work/packages/PKGBUILD"
    chown -R builder "$work/source.git" "$work/packages"
    (cd "$work/packages" && as_builder makepkg --noconfirm)
    packages=("$work"/packages/vkdaedalus{,-application}-git-r*."$(git rev-parse --short=7 HEAD)"*.pkg.tar.zst)
    ;;
  *)
    as_builder bash packaging/package.sh "$distro" "$work/packages"
    packages=("$work"/packages/*)
    ;;
  esac
  [ "${#packages[@]}" -eq 2 ] || {
    echo "the build made ${#packages[@]} of the 2 packages"
    exit 1
  }
}

# why: the tests refuse what a file's permissions refuse, and root passes those
as_builder() {
  runuser -u builder -- env HOME=/home/builder "$@"
}

names() {
  local package
  for package in "${packages[@]}"; do
    case $distro in
    arch) pacman -Qqp "$package" ;;
    debian) dpkg-deb --field "$package" Package ;;
    fedora) rpm -qp --queryformat '%{NAME}\n' "$package" ;;
    esac
  done
}

drop_build_dependencies() {
  local -a added
  mapfile -t added < <(LC_ALL=C comm -13 "$work/base" <(installed))
  [ "${#added[@]}" -gt 0 ] || return 0
  case $distro in
  arch) pacman -Rns --noconfirm "${added[@]}" ;;
  debian) apt-get purge -y "${added[@]}" ;;
  # why: a build dependency can pull in systemd, which dnf protects on a computer
  fedora) dnf remove -y --setopt=protected_packages= "${added[@]}" ;;
  esac
}

install_packages() {
  case $distro in
  arch) pacman -U --noconfirm "${packages[@]}" ;;
  *) install_from_the_distro "${packages[@]}" ;;
  esac
}

uninstall_packages() {
  local -a ours
  mapfile -t ours < <(names)
  case $distro in
  arch) pacman -Rns --noconfirm "${ours[@]}" ;;
  debian) apt-get purge -y "${ours[@]}" ;;
  fedora) dnf remove -y "${ours[@]}" ;;
  esac
}

as_a_new_user() {
  rm -rf "$work/user"
  mkdir -p "$work/user"
  install -d -m 700 "$work/user/run"
  env -i PATH="$PATH" HOME="$work/user" XDG_RUNTIME_DIR="$work/user/run" "$@"
}

application_starts() {
  local status=0
  as_a_new_user QT_QPA_PLATFORM=offscreen timeout 15 vkdaedalus >"$work/application.log" 2>&1 || status=$?
  if grep -E 'is not installed|failed to load|is not a type' "$work/application.log"; then
    echo "the installed application misses what its package has to name"
    status=1
  fi
  if [ "$status" -ne 124 ]; then
    echo "the installed application did not keep a whole window for 15 s (exit $status):"
    cat "$work/application.log"
    exit 1
  fi
  echo "the installed application started"
}

layer_loads() {
  case $distro in
  arch) install_from_the_distro vulkan-swrast vulkan-tools ;;
  *) install_from_the_distro mesa-vulkan-drivers vulkan-tools ;;
  esac
  if ! as_a_new_user vkdaedalus-run vulkaninfo --summary >"$work/layer.log" 2>&1 ||
    ! grep -q 'vkDaedalus info:  game: vulkaninfo | profile: default' "$work/layer.log"; then
    echo "the installed layer did not load into vulkaninfo:"
    cat "$work/layer.log"
    exit 1
  fi
  echo "the installed layer loaded into vulkaninfo"
}

prepare
build
# why: build dependencies pull in what the application needs at run time, which its package has to name itself
drop_build_dependencies
install_packages
application_starts
layer_loads
uninstall_packages
left=$(find /usr /etc /var /opt -xdev -path "$work" -prune -o -iname '*vkdaedalus*' -print)
if [ -n "$left" ]; then
  echo "the uninstall left these behind:"
  printf '%s\n' "$left"
  exit 1
fi
echo "built, installed, started, loaded and uninstalled, with nothing left behind"
