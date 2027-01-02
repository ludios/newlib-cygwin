# What the bugs of glob() do to arguments that come from cmd.exe
PATH=$PATH:/cygdrive/c/Windows/System32
p=$(cygpath -w /bin/printf.exe)
t () {
  got=$(cmd.exe /c "$p [%s] $1" 2>/dev/null | tr -d '\r'); st=${PIPESTATUS[0]}
  [ "$got" = "[$1]" ] && r=ok || r=BUG
  echo "$r: printf.exe [%s] $1 printed '$got'; expected: '[$1]'"
}
t 'a[]'
t 'a{b'
t '{'
t 'HEAD@{1}'
t '-I{}'
