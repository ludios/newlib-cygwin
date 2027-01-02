rm -rf /test/ln; mkdir /test/ln; cd /test/ln; echo data > file; ln -s file bar.lnk; ls -A
if [ -e bar ]; then readlink bar; mkdir bar; echo new > bar; echo "file now: $(cat file)"; rm -f bar; echo "after rm -f bar: $(ls -A)"; echo "BUG: bar.lnk is a symlink, but 'bar', which doesn't exist, is found, too: mkdir, > and rm use bar.lnk or its target, expected ENOENT"; else echo ok; fi
