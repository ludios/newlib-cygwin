# readlink() in path.cc writes a 0 behind its buffer if a symlink of the type lnk has a target of 2048 characters or more.
cd $(mktemp -d); cp /bin/ls.exe prog.exe
t=; for ((i = 0; i < 1095; i++)); do t+=./; done
for type in sys lnk; do
	CYGWIN=winsymlinks:$type ln -s ${t}prog.exe $type; ./$type -d . > /dev/null && echo "./$type runs; its target has $((${#t} + 8)) characters"
	out=$(cygcheck ./$type 2>&1) && echo "ok: cygcheck ./$type" || echo "BUG: cygcheck ./$type prints '${out//$'\n'/ }', expected -> $(cygpath -w $PWD)\\prog.exe"
done
