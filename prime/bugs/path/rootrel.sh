# needs ADMIN=1, because it makes a native symlink
C=/cygdrive/c/Windows/System32/cmd.exe; cd /test; rm -f rootrel; $C /c 'mklink /D rootrel \Windows'
cd /cygdrive/c; a=$(readlink /test/rootrel); cd /cygdrive/f; b=$(readlink /test/rootrel); cd //localhost/c\$/Windows; c=$(readlink /test/rootrel)
echo "cwd C: $a; cwd F: $b; cwd //localhost/c\$/Windows: $c"
cd /cygdrive/f; ls -d /test/rootrel/System32; echo "cmd in F:\ : "; $C /c "dir /b /ad $(cygpath -w /test)\\rootrel\\System32\\drivers"
if [ "$a" = "$b" ]; then echo ok; else echo "BUG: the target of the symlink \\Windows on C: depends on the cwd: $a or $b, expected always $a"; fi
rm -f /test/rootrel
