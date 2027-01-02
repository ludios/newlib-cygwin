# cygcheck follows a .lnk file that isn't read-only, which isn't a symlink for Cygwin.
cd $(mktemp -d); cp /bin/ls.exe prog.exe; CYGWIN=winsymlinks:lnk ln -s prog.exe foo
./foo -d . > /dev/null && echo "./foo runs"
/cygdrive/c/Windows/System32/attrib.exe -r foo.lnk; ls -l foo foo.lnk 2>&1
out=$(cygcheck ./foo 2>/dev/null); [[ $out == *-\>* ]] && echo "BUG: cygcheck ./foo prints '$(head -1 <<< "$out")', but Cygwin says: $(./foo 2>&1)" || echo "ok: cygcheck doesn't follow foo.lnk"
