# A key that ends in a backslash or an octal escape makes translate() run into the next argument
K=/HKCU/Software/winsup-bugs/utils-regtool; export LC_ALL=en_US.UTF-8
regtool add /HKCU/Software/winsup-bugs; regtool add $K 2>/dev/null; regtool unset $K/val 2>/dev/null; regtool unset $K/ 2>/dev/null
printf 'regtool set %s/val\\ hello\r\n' $K > x.bat
/cygdrive/c/Windows/System32/cmd.exe /c x.bat
a=$(regtool get $K/val)
[ "$a" = hello ] && echo ok || echo "BUG: from cmd.exe, 'regtool set KEY/val\\ hello' stores '$a', expected 'hello'"
regtool add $K/oct 2>/dev/null; regtool unset $K/oct/ 2>/dev/null
regtool set $K/oct/val\\1 hello
a=$(regtool list $K/oct | od -An -c | tr -d '\n')
[ "$a" = "   v   a   l 001  \\n" ] && echo ok || echo "BUG: 'regtool set KEY/val\\1 hello' sets the value '$a', expected 'val\\001'"
