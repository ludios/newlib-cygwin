# If the directory dev doesn't exist on disk, fdopendir() on /dev finds nothing
# but "." and "..", and find(1) fails. Moves it away for a moment.
root=$(cygpath -w /); root=/cygdrive/c/${root#?:\\}; root=${root//\\//}
cd "$root" && mv dev dev.away || exit 1
trap 'mv "$root/dev.away" "$root/dev"' EXIT
python3.12 -c '
import os
fd = os.open ("/dev", os.O_RDONLY | os.O_DIRECTORY)
a = len (os.listdir ("/dev"))
try: b = len (os.listdir (fd))
except OSError as e: b = e
print ("ok" if a == b else "BUG", ": opendir() finds ", a, " entries, fdopendir(): ", b, ", expected the same", sep="")'
echo "find /dev: $(find /dev 2>&1)" | head -n 3
