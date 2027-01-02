# The output of Windows programs disappears in a pty if Windows doesn't know the charset.
export PATH=/bin:/cygdrive/c/Windows/System32 TERM=xterm
for l in cy_GB.UTF-8 cy_GB ka_GE kk_KZ en_US.CP1125; do
  out=$(LC_ALL=$l timeout 10 script -qc "cmd.exe /c echo hello" /dev/null </dev/null | tr -cd a-z)
  case $out in *hello*) echo "ok $l: cmd.exe /c echo hello printed hello";; *) echo "BUG $l: cmd.exe /c echo hello printed nothing, expected hello";; esac
done
