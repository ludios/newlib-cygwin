# "newgrp -l" is meant to keep LANG and TERM, but TERM overwrites LANG.
got=$(LANG=de_DE.ISO-8859-1 TERM=xterm newgrp -l Users /bin/env | grep -E '^(LANG|TERM)=' | tr '\n' ' ')
case $got in
  *LANG=de_DE.ISO-8859-1*) r=ok;;
  *) r=BUG;;
esac
echo "$r: with LANG=de_DE.ISO-8859-1 TERM=xterm, \"newgrp -l Users env\" passes on only: ${got}(expected both)"
