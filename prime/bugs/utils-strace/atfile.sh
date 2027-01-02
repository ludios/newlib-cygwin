# An argument that begins with @ gets replaced with the contents of the file.
cd /tmp; echo one two > atfile
got=$(strace -o /dev/null printf '[%s]' @atfile)
[ "$got" = '[@atfile]' ] && echo "ok: $got" || echo "BUG: strace printf '[%s]' @atfile printed $got, expected [@atfile]"
