# +r together with c or e fails, because the ioctl makes the file read-only
# first, and then can't compress or encrypt it anymore.
for mode in +rc =rc +re; do
	rm -f f; echo hi > f
	error=$(chattr $mode f 2>&1); status=$?
	[[ $status == 0 ]] && result=ok || result=BUG
	echo "$result: chattr $mode f: status $status, $error (expected: 0), now $(lsattr f)"
done
chattr -r f; rm -f f; echo hi > f; chattr +c f; chattr +r f; echo "+c, then +r: status $?, now $(lsattr f)"
chattr = f; rm -f f
