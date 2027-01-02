# Runs the unchanged execvp01.exe as "make check" does: in a Cygwin whose /bin
# only has sh, sleep and ls.  First compile it, with the CC_ARGS of never-fails.c:
#   ./run ../../winsup/testsuite/winsup.api/ltp/execvp01.c
# then: ./run ltp-execvp01/make-check.sh
cmd=$(cygpath -u "$COMSPEC"); [ -x "$cmd" ] || cmd=/cygdrive/c/Windows/System32/cmd.exe
rm -rf /tmp/inst; mkdir -p /tmp/inst/bin /tmp/inst/tmp
cp /bin/cygwin1.dll /bin/strace.exe /bin/cyg{intl,iconv,gcc_s-seh}*.dll /bin/{sh,sleep,ls}.exe /tmp/inst/bin
cp /test/execvp01.exe /tmp/inst/bin; [ ! -e /test/fixed.exe ] || cp /test/fixed.exe /tmp/inst/bin
cd /tmp/inst/bin; ls
for t in execvp01 fixed; do
  printf '@echo off\r\nset PATH=%%~dp0\r\nset CYGWIN_TESTING=1\r\n%s.exe\r\necho native status %%ERRORLEVEL%%\r\n"%%~dp0strace.exe" -f -o "%%~dp0%s.txt" %s.exe\r\n' $t $t $t > $t.cmd
  [ ! -e $t.exe ] || "$cmd" /c "$t.cmd"
done
for t in execvp01 fixed; do echo "== $t"; grep -aE 'bin.(test|sleep)|spawnve|do_exit:|exit value' $t.txt | cut -c1-190; done
status=$(grep -ac 'exit value.*cygwin 0x8000200' execvp01.txt)
[ "$status" = 0 ] && echo "ok" || echo "BUG execvp01 passes, although its child ended with exit status 2 = ENOENT: there is no /usr/bin/test"
cd /; rm -rf /tmp/inst
