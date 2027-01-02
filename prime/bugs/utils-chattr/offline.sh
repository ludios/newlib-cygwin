# chattr can change nothing on a file with the attribute Offline or Reparse,
# because it passes these flags back to FS_IOC_SETFLAGS, which refuses them.
for mode in +h -a +p; do
	rm -f f; echo hi > f; /cygdrive/c/Windows/System32/attrib.exe +O f
	before=$(lsattr f)
	error=$(chattr $mode f 2>&1); status=$?
	[[ $status == 0 ]] && result=ok || result=BUG
	echo "$result: chattr $mode on $before: status $status, $error (expected: 0), now $(lsattr f)"
done
rm -f f
