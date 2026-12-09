#!/usr/bin/env bash
# Build and install a signed module for the running kernel; never load it.
set -euo pipefail
umask 077
die() { printf 'ERROR: %s\n' "$*" >&2; exit 1; }
[[ $# -eq 0 ]] || die "Usage: bash scripts/update.sh"
[[ $EUID -ne 0 ]] || die "Run as your regular user, not sudo."
repo=$(cd -- "$(dirname -- "$(readlink -f -- "$0")")/.." && pwd -P)
cd "$repo"
for cmd in git make gcc modinfo mokutil sudo flock tar; do
    command -v "$cmd" >/dev/null || die "Missing dependency: $cmd"
done
[[ "$(git remote get-url origin)" == https://github.com/alxprgstech/alx-it8617-probe.git ]] || die "Unexpected origin URL."
[[ "$(git symbolic-ref --short HEAD)" == main ]] || die "Check out main first."
[[ -z "$(git status --porcelain)" ]] || die "Working tree is not clean."
lockfile="$(git rev-parse --absolute-git-dir)/alx-update.lock"
exec 9>"$lockfile"
flock -n 9 || die "Another update is running."
[[ ! -d /sys/module/alx_it8617_probe ]] || die "Module is loaded; stop experiments and verify stock cooling before unloading manually."
kernel=$(uname -r)
kdir="/lib/modules/$kernel/build"
[[ -d "$kdir" && -x "$kdir/scripts/sign-file" ]] || die "Install headers for $kernel."
key=/root/module-signing/MOK.priv
cert=/root/module-signing/MOK.der

updater_before=$(git rev-parse HEAD:scripts/update.sh)
git fetch origin main
git merge --ff-only origin/main
[[ "$(git rev-parse HEAD)" == "$(git rev-parse origin/main)" ]] || die "Local main differs from origin/main."
sha=$(git rev-parse HEAD)
if [[ "$(git rev-parse HEAD:scripts/update.sh)" != "$updater_before" ]]; then
    echo "Updater changed; restarting with the new version."
    exec 9>&-
    exec bash "$repo/scripts/update.sh"
fi
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
git archive "$sha" -- Makefile alx_it8617_probe.c | tar -xf - -C "$work"
make -C "$work" KDIR="$kdir" W=1
module="$work/alx_it8617_probe.ko"
[[ "$(modinfo -F name "$module")" == alx_it8617_probe ]] || die "Unexpected module name."
[[ "$(modinfo -F vermagic "$module" | cut -d' ' -f1)" == "$kernel" ]] || die "Kernel version mismatch."
sudo test -r "$key"
sudo test -r "$cert"
# Older mokutil releases can print a positive result but exit nonzero.
# Require the exact affirmative output; never accept pending, blocked or
# missing certificates, and never bypass Secure Boot.
mok_rc=0
mok_output=$(sudo env LC_ALL=C mokutil --test-key "$cert" 2>&1) || mok_rc=$?
printf '%s\n' "$mok_output"
if [[ "$mok_output" != "$cert is already enrolled" ]]; then
    die "MOK enrollment could not be confirmed (mokutil exit $mok_rc)."
fi
printf 'MOK enrollment confirmed (mokutil exit %s).\n' "$mok_rc"
sudo "$kdir/scripts/sign-file" sha256 "$key" "$cert" "$module"
[[ -n "$(sudo modinfo -F signer "$module")" ]] || die "Signature missing."

# Root operations are confined to the module directory for this kernel.
sudo bash -s -- "$module" "$kernel" "$(id -un)" <<'ROOT'
set -euo pipefail
umask 077
src=$1
kernel=$2
caller=$3
# Public kernel module indexes must be readable by unprivileged tools.
reindex() { (umask 022; depmod -a "$kernel"); }
[[ "$kernel" == "$(uname -r)" ]]
[[ ! -d /sys/module/alx_it8617_probe ]] || { echo "Module became loaded; refusing install." >&2; exit 1; }
dir="/lib/modules/$kernel/updates/alx"
dest="$dir/alx_it8617_probe.ko"
install -d -m 0755 "$dir"
stage=$(mktemp -d "$dir/.update.XXXXXXXX")
changed=0
had_old=0
cleanup() {
    rc=$?
    trap - EXIT
    if (( rc != 0 && changed )); then
        if (( had_old )); then
            mv -f -- "$stage/previous.ko" "$dest" || { echo "Rollback failed; backup retained at $stage" >&2; exit 1; }
        else
            rm -f -- "$dest"
        fi
        reindex || echo "Rollback depmod failed; inspect module indexes." >&2
    fi
    rm -rf -- "$stage"
    exit "$rc"
}
trap cleanup EXIT
install -m 0644 "$src" "$stage/candidate.ko"
if [[ -e "$dest" ]]; then
    cp -p -- "$dest" "$stage/previous.ko"
    had_old=1
fi
changed=1
mv -f -- "$stage/candidate.ko" "$dest"
reindex
[[ "$(modinfo -k "$kernel" -n alx_it8617_probe)" == "$dest" || "$(readlink -f "$(modinfo -k "$kernel" -n alx_it8617_probe)")" == "$(readlink -f "$dest")" ]]
[[ -n "$(modinfo -F signer "$dest")" ]]
# Validate the actual caller can resolve the installed module before commit.
resolved=$(sudo -u "$caller" -- modinfo -k "$kernel" -n alx_it8617_probe)
[[ "$(readlink -f "$resolved")" == "$(readlink -f "$dest")" ]]
sudo -u "$caller" -- modinfo -k "$kernel" alx_it8617_probe >/dev/null
ROOT

modinfo -k "$kernel" alx_it8617_probe | grep -E '^(filename|version|vermagic|signer):'
printf 'Installed commit: %s\n' "$sha"
echo "Module installed on disk; not loaded. HP cooling remains in control."
