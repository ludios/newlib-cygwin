# cygcheck PROGRAM must find the DLLs next to the program, as Windows does, which looks there first.
mkdir -p app; cp /bin/ls.exe /bin/cygwin1.dll /bin/cygintl-8.dll /bin/cygiconv-2.dll app/
cp /bin/cygintl-8.dll .	# one in the current directory, too, which Windows doesn't use
PATH=/nonexistent ./app/ls.exe -d app > /dev/null && echo "app/ls.exe runs"
out=$(cd /; PATH=/nonexistent /bin/cygcheck /test/app/ls.exe 2>&1)
if [[ $out == *"could not find"* ]]; then
	echo "BUG: $(grep -m1 'could not find' <<< "$out"), but it is next to the program"
else
	echo "ok: cygcheck finds the DLLs next to the program"
fi
out=$(cygcheck /test/app/ls.exe | grep -i cygintl-8)
if [[ ${out,,} == *app\\cygintl-8.dll* ]]; then echo "ok: $out"; else echo "BUG: cygcheck prints '$out', expected .\\app\\cygintl-8.dll"; fi
rm cygintl-8.dll
