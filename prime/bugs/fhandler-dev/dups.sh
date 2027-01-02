# Files on disk with the name of a device must not appear twice in /dev.
root=$(cygpath -w /); root=/cygdrive/c/${root#?:\\}; root=${root//\\//}
cd "$root/dev" || exit 1
touch null random urandom zero sda ttyS0
d=$(ls -1 /dev | sort | uniq -d | tr '\n' ' ')
rm -f null random urandom zero sda ttyS0
[ -z "$d" ] && echo "ok: no name appears twice" || echo "BUG: these appear twice in ls /dev: $d, expected none"
