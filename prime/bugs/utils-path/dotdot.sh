# cygcheck and strace look up a path in the mount table before they remove ".." and ".". (After second.sh)
run <<'E2'
mkdir -p /usr/libexec; cp /bin/ls.exe /usr/libexec/prog.exe; CYGWIN=winsymlinks:sys ln -s ../libexec/prog.exe /usr/bin/link
link -d . > /dev/null && /usr/bin/../libexec/prog.exe -d . > /dev/null && /usr/./bin/ls.exe -d . > /dev/null && echo "all programs run"
for p in link /usr/bin/../libexec/prog.exe /usr/./bin/ls.exe; do
	out=$(cygcheck $p 2>&1) && echo "ok: cygcheck $p" || echo "BUG: cygcheck $p prints '${out//$'\n'/ }', expected the list of DLLs"
done
out=$(strace -o /tmp/t /usr/bin/../libexec/prog.exe -d . 2>&1); [[ $out == . ]] && echo "ok: strace" || echo "BUG: strace /usr/bin/../libexec/prog.exe -d . prints '$out', expected '.'"
E2
