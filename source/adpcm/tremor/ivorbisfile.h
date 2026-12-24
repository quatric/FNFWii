/* The parts of Tremor's ov_* API that audio.c uses, reading IMA ADPCM WAV
 * files, for the handhelds: tools/convert.py --platform 3ds|nds writes the
 * music and sounds that way (keeping the .ogg names). Like Tremor, times are
 * in milliseconds. */
#ifndef FNF_IVORBISFILE_H
#define FNF_IVORBISFILE_H

#include <stdint.h>
#include <stdio.h>

#define OV_HOLE (-3)

typedef int64_t ogg_int64_t;

typedef struct {
    int channels;
    long rate;
} vorbis_info;

typedef struct {
    FILE *f;
    vorbis_info vi;
    long data_start;
    int block_bytes, block_frames;
    long total;  /* frames */
    long pos;    /* next frame to return */
    long loaded; /* block held in pcm, -1 for none */
    int16_t *pcm;
    uint8_t *raw;
} OggVorbis_File;

int ov_open(FILE *f, OggVorbis_File *vf, const char *initial, long ibytes);
int ov_clear(OggVorbis_File *vf);
vorbis_info *ov_info(OggVorbis_File *vf, int link);
long ov_read(OggVorbis_File *vf, char *buffer, int length, int *bitstream);
ogg_int64_t ov_pcm_total(OggVorbis_File *vf, int link);
ogg_int64_t ov_time_total(OggVorbis_File *vf, int link);
int ov_pcm_seek(OggVorbis_File *vf, ogg_int64_t pos);
int ov_time_seek(OggVorbis_File *vf, ogg_int64_t ms);
ogg_int64_t ov_pcm_tell(OggVorbis_File *vf);

#endif
