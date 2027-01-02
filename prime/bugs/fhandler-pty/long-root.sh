# A Windows program in a Cygwin whose directory has a long name.  Needs terminal.exe (from terminal.c), a terminal with a pseudo console, in /test
export PATH=$PATH:/cygdrive/c/Windows/System32
root=/long/$(printf %0200d 1)
mkdir -p $root/bin $root/usr/share/terminfo/78 $root/tmp $root/etc
cp /bin/{cyg*.dll,cygwin-console-helper.exe,bash.exe} /test/terminal.exe $root/bin/
cp /usr/share/terminfo/78/xterm $root/usr/share/terminfo/78/
cd $root/bin
printf '@echo off\r\nset PATH=%%CD%%;%%PATH%%\r\nterminal.exe 1 "cmd.exe /c echo one; echo THE END"\r\n' > run.cmd
out=$(timeout 30 cmd /c run.cmd < /dev/null)
cd /; rm -rf /long
case $out in
*'Bad address'*) echo "BUG: cmd.exe doesn't start (Bad address) in a Cygwin whose bin directory has a name of ${#root} characters (expected: prints one)";;
*one*) echo "ok: cmd.exe runs";;
*) echo "? $out";;
esac
