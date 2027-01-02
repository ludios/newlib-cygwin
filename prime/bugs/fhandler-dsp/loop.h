/* loop.h: record what the sound card plays (WASAPI loopback) */
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <initguid.h>
#include <mmdeviceapi.h>
#include <audioclient.h>

static float heard[48000 * 2 * 20];
static int nheard;		/* samples */
static volatile int loop_stop, loop_ready;
static int loop_rate, loop_channels, loop_bits;

static void *
loop_thread (void *unused)
{
  IMMDeviceEnumerator *e = 0; IMMDevice *d = 0; IAudioClient *c = 0; IAudioCaptureClient *cc = 0; WAVEFORMATEX *f = 0;
  HRESULT hr;
  CoInitializeEx (0, COINIT_MULTITHREADED);
  hr = CoCreateInstance (&CLSID_MMDeviceEnumerator, 0, CLSCTX_ALL, &IID_IMMDeviceEnumerator, (void **) &e);
  if (!hr) hr = IMMDeviceEnumerator_GetDefaultAudioEndpoint (e, eRender, eConsole, &d);
  if (!hr) hr = IMMDevice_Activate (d, &IID_IAudioClient, CLSCTX_ALL, 0, (void **) &c);
  if (!hr) hr = IAudioClient_GetMixFormat (c, &f);
  if (!hr) { loop_rate = f->nSamplesPerSec; loop_channels = f->nChannels; loop_bits = f->wBitsPerSample; }
  if (!hr) hr = IAudioClient_Initialize (c, AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, 10000000, 0, f, 0);
  if (!hr) hr = IAudioClient_GetService (c, &IID_IAudioCaptureClient, (void **) &cc);
  if (!hr) hr = IAudioClient_Start (c);
  if (hr) { printf ("loopback failed: %x\n", hr); loop_ready = -1; return 0; }
  loop_ready = 1;
  while (!loop_stop)
    {
      UINT32 n, fl; BYTE *p; DWORD flags;
      Sleep (5);
      while (!IAudioCaptureClient_GetNextPacketSize (cc, &n) && n)
	{
	  if (IAudioCaptureClient_GetBuffer (cc, &p, &n, &flags, 0, 0)) break;
	  for (UINT32 i = 0; i < n * loop_channels && nheard < sizeof heard / 4; i++)
	    heard[nheard++] = flags & AUDCLNT_BUFFERFLAGS_SILENT ? 0 : ((float *) p)[i];
	  IAudioCaptureClient_ReleaseBuffer (cc, n);
	}
    }
  IAudioClient_Stop (c);
  return 0;
}
