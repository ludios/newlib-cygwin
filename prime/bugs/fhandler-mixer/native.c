/* A program without Cygwin: -nostdlib -nostartfiles -e start */
#include <windows.h>
#include <mmsystem.h>
#include <mmddk.h>
void start (void)
{
  DWORD vol, id, flag; static WAVEOUTCAPSA woc;
  char *c = GetCommandLineA (); int mode = 0;
  while (*c) c++;
  mode = c[-1] - '0';
  if (mode & 4) { void *cookie; HRESULT (WINAPI *f) (void **) = (void *) GetProcAddress (LoadLibraryA ("combase.dll"), "CoIncrementMTAUsage"); f (&cookie); }
  for (int l = 0; l <= 100; l++) for (int k = 0; k <= 100; k += 7)
    {
      for (int w = 0; w < 2; w++)
	{
	  if (mode & 1)
	    {
	      waveOutMessage ((HWAVEOUT) WAVE_MAPPER, DRVM_MAPPER_PREFERRED_GET, (DWORD_PTR) &id, (DWORD_PTR) &flag);
	      waveOutGetDevCapsA (id, &woc, sizeof woc);
	    }
	  if (mode & 2)
	    {
	      if (w == 0) waveOutSetVolume ((HWAVEOUT) WAVE_MAPPER, l * 655 | k * 655 << 16);
	      else waveOutGetVolume ((HWAVEOUT) WAVE_MAPPER, &vol);
	    }
	}
    }
  ExitProcess (42);
}
