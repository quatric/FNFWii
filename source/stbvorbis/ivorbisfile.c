/* See tremor/ivorbisfile.h. */
#include <string.h>
#include <tremor/ivorbisfile.h>

#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"

int ov_open(FILE *f, OggVorbis_File *vf, const char *initial, long ibytes)
{
    (void)initial;
    (void)ibytes;
    memset(vf, 0, sizeof(*vf));
    int err = 0;
    vf->v = stb_vorbis_open_file(f, 0, &err, NULL);
    if (!vf->v) return -1;
    stb_vorbis_info info = stb_vorbis_get_info(vf->v);
    vf->f = f;
    vf->vi.channels = info.channels;
    vf->vi.rate = info.sample_rate;
    vf->total = stb_vorbis_stream_length_in_samples(vf->v);
    return 0;
}

int ov_clear(OggVorbis_File *vf)
{
    if (vf->v) stb_vorbis_close(vf->v);
    if (vf->f) fclose(vf->f);
    memset(vf, 0, sizeof(*vf));
    return 0;
}

vorbis_info *ov_info(OggVorbis_File *vf, int link)
{
    (void)link;
    return &vf->vi;
}

long ov_read(OggVorbis_File *vf, char *buffer, int length, int *bitstream)
{
    if (bitstream) *bitstream = 0;
    int ch = vf->vi.channels;
    int n = stb_vorbis_get_samples_short_interleaved(vf->v, ch, (short *)buffer, length / 2);
    return (long)n * ch * 2;
}

ogg_int64_t ov_pcm_total(OggVorbis_File *vf, int link)
{
    (void)link;
    return vf->total;
}

ogg_int64_t ov_time_total(OggVorbis_File *vf, int link)
{
    (void)link;
    return (ogg_int64_t)vf->total * 1000 / vf->vi.rate;
}

int ov_pcm_seek(OggVorbis_File *vf, ogg_int64_t pos)
{
    if (pos < 0) pos = 0;
    if (pos >= vf->total) pos = vf->total ? vf->total - 1 : 0;
    return stb_vorbis_seek(vf->v, (unsigned)pos) ? 0 : -1;
}

int ov_time_seek(OggVorbis_File *vf, ogg_int64_t ms)
{
    return ov_pcm_seek(vf, ms * vf->vi.rate / 1000);
}

ogg_int64_t ov_pcm_tell(OggVorbis_File *vf)
{
    return stb_vorbis_get_sample_offset(vf->v);
}
