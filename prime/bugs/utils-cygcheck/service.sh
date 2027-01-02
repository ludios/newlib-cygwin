# Run with ADMIN=1. cygcheck -s must print a service whose name has a space.
cygrunsrv -I "cygcheck test" -p /bin/sleep.exe -a 1000 -t manual
echo "cygrunsrv --query prints: $(cygrunsrv --query 'cygcheck test' | head -1)"
out=$(cygcheck -s -d 2>&1)
cygrunsrv -R "cygcheck test"
if grep -q '^Service .*cygcheck test' <<< "$out"; then echo "ok: cygcheck -s prints the service"; else echo "BUG: cygcheck -s doesn't print the service 'cygcheck test', only: $(grep -i cygrunsrv: <<< "$out" | head -1)"; fi
