/* hook.h: see what Cygwin passes to waveOutOpen() and waveOutWrite() */
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>

struct hook { unsigned char *at, old[14]; void *to; };

static void
patch (struct hook *h, int on)
{
  unsigned char jump[14] = { 0xff, 0x25 };
  DWORD prot;
  memcpy (jump + 6, &h->to, 8);
  VirtualProtect (h->at, 14, PAGE_EXECUTE_READWRITE, &prot);
  memcpy (h->at, on ? jump : h->old, 14);
  VirtualProtect (h->at, 14, prot, &prot);
  FlushInstructionCache (GetCurrentProcess (), h->at, 14);
}

static void
install (struct hook *h, const char *name, void *to)
{
  h->at = (unsigned char *) GetProcAddress (LoadLibraryA ("winmm.dll"), name);
  h->to = to;
  memcpy (h->old, h->at, 14);
  patch (h, 1);
}

static struct hook h_open, h_write;
static WAVEFORMATEX opened;		/* format of the last waveOutOpen() */
static unsigned char sent[1 << 20];	/* everything passed to waveOutWrite() */
static size_t nsent;
static int nblocks, nfailed;
static MMRESULT last_error;

static MMRESULT WINAPI
my_open (LPHWAVEOUT p, UINT id, LPCWAVEFORMATEX f, DWORD_PTR c, DWORD_PTR i,
	 DWORD flags)
{
  patch (&h_open, 0);
  MMRESULT r = waveOutOpen (p, id, f, c, i, flags);
  patch (&h_open, 1);
  if (!(flags & WAVE_FORMAT_QUERY))
    opened = *f;
  return r;
}

static MMRESULT WINAPI
my_write (HWAVEOUT h, LPWAVEHDR w, UINT size)
{
  if (nsent + w->dwBufferLength <= sizeof sent)
    {
      memcpy (sent + nsent, w->lpData, w->dwBufferLength);
      nsent += w->dwBufferLength;
    }
  patch (&h_write, 0);
  MMRESULT r = waveOutWrite (h, w, size);
  patch (&h_write, 1);
  nblocks++;
  if (r)
    {
      nfailed++;
      last_error = r;
    }
  return r;
}

static void
hook_all (void)
{
  install (&h_open, "waveOutOpen", my_open);
  install (&h_write, "waveOutWrite", my_write);
}
