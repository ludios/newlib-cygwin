# Only one blank separates the number from the text. Linux and POSIX keep the others.
rm -f sp.cat; printf '$set 1\n1   indented\n' > sp.msg
gencat sp.cat sp.msg; t=$(tail -c +45 sp.cat | tr -d '\0')
[ "$t" = "  indented" ] && echo "ok: '$t'" || echo "BUG: text is '$t' (expected '  indented')"
