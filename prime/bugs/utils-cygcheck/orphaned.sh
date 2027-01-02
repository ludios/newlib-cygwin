# An installation whose directory has a letter outside the ANSI code page isn't orphaned.
# (cygcheck --delete-orphaned-installation-keys would delete its key, by the same check.)
k=/proc/registry/HKEY_CURRENT_USER/SOFTWARE/Cygwin/Installations
mkdir -p дом/bin дом/tmp; cp /bin/cygwin1.dll /bin/true.exe /bin/cygintl-8.dll /bin/cygiconv-2.dll дом/bin/
/cygdrive/c/Windows/System32/cmd.exe /c "$(cygpath -w дом/bin/true.exe)"	# its cygwin1.dll adds the registry key
key=
for f in $k/*; do [[ $(tr -d '\0' < $f 2> /dev/null) == *'\utils-cygcheck\test\дом' ]] && key=${f##*/}; done
[[ $key ]] || { echo "no key"; exit 1; }
echo "$key = $(tr -d '\0' < $k/$key)"
line=$(cygcheck -s -d 2> /dev/null | grep "Key: $key")
if [[ $line == *ORPHANED* ]]; then echo "BUG: the directory exists, but cygcheck -s prints '$line'"; else echo "ok: $line"; fi
regtool unset "/HKCU/SOFTWARE/Cygwin/Installations/$key"
rm -rf дом
