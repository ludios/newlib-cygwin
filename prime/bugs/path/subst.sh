# needs ADMIN=1: the elevated session has drive letters of its own, so nobody else sees Q:
S=/cygdrive/c/Windows/System32; cd /test; rm -rf proj project2 other; mkdir -p proj project2/sub other/sub; echo right > project2/sub/file; echo right > other/sub/file
$S/cmd.exe /c 'mklink /D proj\l1 C:\b\path\test\project2 & mklink /D proj\l2 C:\b\path\test\other' >/dev/null; $S/subst.exe Q: 'C:\b\path\test\proj'
a=$(cat /cygdrive/q/l1/sub/file 2>&1); b=$(cat /cygdrive/q/l2/sub/file 2>&1);  echo "Q:\\ is C:\\b\\path\\test\\proj; Windows: l1: $($S/cmd.exe /c 'type Q:\l1\sub\file')"
echo "Cygwin: Q:\\l1 -> ...\\project2: $a"; echo "Cygwin: Q:\\l2 -> ...\\other: $b"
$S/subst.exe Q: /D
[ "$a" = right ] && echo ok || echo "BUG: on the drive Q: for ...\\proj, a file behind a symlink to ...\\project2 isn't found: '$a', expected 'right' as with ...\\other: '$b'"
