# execvp() doesn't find app execution aliases, such as winget, in the PATH.
A=/cygdrive/c/Users/at/AppData/Local/Microsoft/WindowsApps
if ! v=$($A/winget.exe --version); then echo "can't test: no winget"; exit; fi
PATH=$PATH:$A
out=$(env winget --version 2>&1)
if [ "$out" = "$v" ]; then echo "ok: env winget --version: $out"
else echo "BUG: env winget --version: \"$out\", expected \"$v\", as $A/winget.exe prints"; fi
