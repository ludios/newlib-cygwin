# The API sets of Windows, api-ms-* and ext-ms-*, aren't files, so cygcheck mustn't complain about them.
f=/cygdrive/c/Windows/System32/InfDefaultInstall.exe
out=$(cygcheck $f 2>&1 > /dev/null | grep 'could not find')
if [[ $out ]]; then echo "BUG: cygcheck InfDefaultInstall.exe: $out"; else echo "ok"; fi
