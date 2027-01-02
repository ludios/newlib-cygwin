rm -rf /test/mf; mkdir /test/mf; cd /test/mf; echo "important data" > foo.lnk; mkfifo foo; echo "mkfifo foo: $?"; ls -lA
if [ "$(timeout 5 cat foo.lnk)" = "important data" ]; then echo ok; else echo "BUG: 'mkfifo foo' has overwritten the file foo.lnk, expected the old content, 'important data'"; fi
