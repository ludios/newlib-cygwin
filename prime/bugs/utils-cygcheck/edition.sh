# Windows Enterprise Evaluation isn't a server.
k='/proc/registry/HKEY_LOCAL_MACHINE/SOFTWARE/Microsoft/Windows NT/CurrentVersion'
e=$(tr -d '\0' < "$k/EditionID") t=$(tr -d '\0' < "$k/InstallationType")
line=$(cygcheck -s -d 2> /dev/null | grep '^Windows')
if [[ $t == Client && $line == *Server* ]]; then r=BUG; else r=ok; fi
echo "$r: cygcheck -s prints '$line', the registry says: $e, $t"
