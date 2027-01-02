# regtool ignores which view /proc/registry32 means
P=HKEY_LOCAL_MACHINE/SOFTWARE/Microsoft/Windows/CurrentVersion/ProgramFilesDir
a=$(regtool get /proc/registry32/$P); b=$(tr -d '\0' < /proc/registry32/$P)
[ "$a" = "$b" ] && echo ok || echo "BUG: regtool get /proc/registry32/$P: '$a', expected '$b'"
