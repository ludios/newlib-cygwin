# Makes a second small Cygwin in a new directory $r, so that it reads its own fstab.
# run executes a script from stdin in it. The scripts that need this come after it:
#	./run utils-path/{second,driveroot}.sh
export LC_ALL=C.UTF-8
r=$(mktemp -d /tmp/r.XXXXXX); chmod 755 $r; mkdir -p $r/{bin,etc/fstab.d,lib,tmp,one}; w=$(cygpath -m $r)
cp /bin/{cygwin1.dll,mount.exe,bash.exe,ls.exe,strace.exe,cygcheck.exe,cp.exe,mkdir.exe,ln.exe,grep.exe} $r/bin
cp /bin/cyg{intl-8,iconv-2,readline7,ncursesw-10,attr-1,pcre2-8-0}.dll $r/bin
run () {
	{ echo 'export PATH=/usr/bin LC_ALL=C.UTF-8'; cat; } > $r/test.sh
	/cygdrive/c/Windows/System32/cmd.exe /c "$(cygpath -w $r/bin/bash.exe)" /test.sh 2>&1 | tr -d '\r'
}
