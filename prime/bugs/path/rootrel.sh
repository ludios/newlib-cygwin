# needs ADMIN=1, because it makes a native symlink
C=/cygdrive/c/Windows/System32/cmd.exe; cd /test; $C /c 'del rootrel 2>nul & mklink /D rootrel \Windows'
cd /cygdrive/c; a=$(readlink /test/rootrel); cd /cygdrive/f; b=$(readlink /test/rootrel); cd //localhost/c\$/b; c=$(readlink /test/rootrel)
echo "cwd C: $a; cwd F: $b; cwd //localhost/c\$/b: $c"
cd /cygdrive/f; ls -d /test/rootrel/System32; echo "cmd in F:\ : "; $C /c 'dir /b /ad C:\b\path\test\rootrel\System32\drivers'
if [ "$a" = "$b" ]; then echo ok; else echo "BUG: the target of the symlink \\Windows on C: depends on the cwd: $a or $b, expected always $a"; fi
$C /c 'rmdir C:\b\path\test\rootrel'
