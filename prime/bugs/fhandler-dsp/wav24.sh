# wav24.sh: playing a WAV file with 24 bits per sample never ends
le () { printf '\\x%02x\\x%02x\\x%02x\\x%02x' $(($1 & 255)) $(($1 >> 8 & 255)) $(($1 >> 16 & 255)) $(($1 >> 24 & 255)); }
wav () # bits: 0.5 s of silence, 48000 Hz, stereo
{
  n=$((48000 * $1 / 8))
  printf "RIFF$(le $((n + 36)))WAVEfmt $(le 16)\\x01\\x00\\x02\\x00$(le 48000)$(le $((48000 * $1 / 4)))\\x$(printf %02x $(($1 / 4)))\\x00\\x$(printf %02x $1)\\x00data$(le $n)"
  head -c $n /dev/zero
}
for bits in 16 24
do
  wav $bits > x$bits.wav
  cat x$bits.wav > /dev/dsp &
  pid=$!
  for i in {1..50}; do kill -0 $pid 2> /dev/null || break; sleep 0.1; done
  if ! kill -0 $pid 2> /dev/null; then echo "ok: cat x$bits.wav > /dev/dsp (0.5 s of sound) ended after about $((i * 100)) ms"; continue; fi
  echo "BUG: cat x$bits.wav > /dev/dsp (0.5 s of sound) is still running after 5 s"
  for s in TERM KILL; do
    kill -$s $pid; sleep 2
    kill -0 $pid 2> /dev/null && echo "BUG: still running 2 s after SIG$s" || { echo "SIG$s ended it"; break; }
  done
  ps | grep $pid
done
