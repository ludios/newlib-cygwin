# get_word() and get_dword() return garbage at the end of a file, so cygcheck prints random numbers for an empty DLL.
cd $(mktemp -d); cp /bin/ls.exe .; : > cygintl-8.dll
a=$(cygcheck ./cygintl-8.dll 2>&1 | grep magic); b=$(cygcheck ./ls.exe 2>&1 | grep magic); c=$(cygcheck /bin/ls.exe ./cygintl-8.dll 2>&1 | grep magic)
printf '%s\n' "$a" "$b" "$c" | tr -cd '\n\40-\176' | sed 's/.*is not/is not/'
[[ $a == *"number 0 "* && $a == "$b" ]] && echo "ok" || echo "BUG: the file has 0 bytes, but the magic numbers above are not 0"
