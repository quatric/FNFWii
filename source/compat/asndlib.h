/* libogc's ASND (16 software voices, each with a buffer playing and one queued
 * behind it), for the ports without it. The voices are mixed in software by
 * mix/asnd.c into one 48 kHz stereo stream that each port's audio output
 * plays. Based on GodModeU's ASND. */
#ifndef COMPAT_ASNDLIB_H
#define COMPAT_ASNDLIB_H

#include <stdbool.h>
#include <stdint.h>

#define MAX_SND_VOICES     16

#define SND_OK             0
#define SND_INVALID        (-1)
#define SND_BUSY           1

#define SND_UNUSED         0
#define SND_WORKING        1
#define SND_WAITING        2

#define VOICE_MONO_16BIT   1
#define VOICE_STEREO_16BIT 3

#ifndef MIX_RATE
#define MIX_RATE 48000 /* the handhelds mix at their audio files' rate */
#endif

typedef void (*ASNDVoiceCallback)(int32_t voice);

void ASND_Init(void);
void ASND_End(void);
void ASND_Pause(int32_t paused);
int32_t ASND_SetVoice(int32_t voice, int32_t format, int32_t pitch, int32_t delay, void *snd, int32_t size_snd,
                      int32_t volume_l, int32_t volume_r, ASNDVoiceCallback callback);
int32_t ASND_AddVoice(int32_t voice, void *snd, int32_t size_snd);
int32_t ASND_StopVoice(int32_t voice);
int32_t ASND_PauseVoice(int32_t voice, int32_t pause);
int32_t ASND_StatusVoice(int32_t voice);
int32_t ASND_ChangeVolumeVoice(int32_t voice, int32_t volume_l, int32_t volume_r);
int32_t ASND_TestPointer(int32_t voice, void *pointer);

/* The port's side: render `frames` stereo frames at MIX_RATE into out. */
void asnd_render(int16_t *out, int frames);
/* Opens / closes the audio output, which calls asnd_render from its own thread.
 * mix_lock guards the voices (it must be recursive). */
bool mix_output_open(void);
void mix_output_close(void);
void mix_lock(void);
void mix_unlock(void);

#endif
