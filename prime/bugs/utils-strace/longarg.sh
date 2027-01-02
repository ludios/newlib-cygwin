# A name of more than 4 KB overflows a buffer on the stack.
x=$(printf %05000d 0); e=$(strace $x 2>&1 | grep -o '(error .*')
[ "$e" = "(error 808464432)" ] && echo "BUG: the error number is $e, which is '0000' from the name, expected 2, 3, 123 or 206" || echo "ok: $e"
