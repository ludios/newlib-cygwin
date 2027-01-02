# A script takes a flock() lock and leaves a Windows program running, which has
# the lock for 3 s.  Others wait for the lock.
for waiters in 1 2; do
  rm -f native.lock
  (flock 9; exec /cygdrive/c/windows/system32/ping -n 4 127.0.0.1 > /dev/null) 9> native.lock &
  sleep 1
  for ((i = 0; i < waiters; i++)); do
    (flock -w 15 9 && echo "ok $waiters waiters: got the lock after $SECONDS s" \
       || echo "BUG $waiters waiters: no lock after 15 s, though the Windows program that had it has ended, expected to get it") 9>> native.lock &
  done
  SECONDS=0
  wait
done
