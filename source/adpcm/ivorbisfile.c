/* See tremor/ivorbisfile.h. */
#include <stdlib.h>
#include <string.h>
#include <tremor/ivorbisfile.h>

static const int16_t step_table[89] = {
    7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,    28,
    31,    34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,   118,
    130,   143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,   408,   449,   494,
    544,   598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
    2272,  2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,
    9493,  10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int8_t index_table[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int ov_open(FILE *f, OggVorbis_File *vf, const char *initial, long ibytes)
{
    (void)initial;
    (void)ibytes;
    memset(vf, 0, sizeof(*vf));
    uint8_t h[12];
    if (fread(h, 1, 12, f) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) return -1;
    long fact = 0, data_bytes = 0;
    int format = 0;
    for (;;) {
        uint8_t ch[8];
        if (fread(ch, 1, 8, f) != 8) return -1;
        uint32_t len = le32(ch + 4);
        if (!memcmp(ch, "data", 4)) {
            vf->data_start = ftell(f);
            data_bytes = len;
            break;
        }
        uint8_t body[20] = {0};
        uint32_t take = len < sizeof(body) ? len : sizeof(body);
        if (fread(body, 1, take, f) != take) return -1;
        if (!memcmp(ch, "fmt ", 4)) {
            format = body[0] | body[1] << 8;
            vf->vi.channels = body[2] | body[3] << 8;
            vf->vi.rate = le32(body + 4);
            vf->block_bytes = body[12] | body[13] << 8;
        } else if (!memcmp(ch, "fact", 4)) {
            fact = le32(body);
        }
        if (fseek(f, (long)(len - take + (len & 1)), SEEK_CUR)) return -1;
    }
    int c = vf->vi.channels;
    if (format != 0x11 || (c != 1 && c != 2) || vf->block_bytes <= 4 * c || vf->vi.rate <= 0) return -1;
    vf->block_frames = 1 + (vf->block_bytes - 4 * c) * 2 / c;
    vf->total = (data_bytes / vf->block_bytes) * vf->block_frames;
    if (fact > 0 && fact < vf->total) vf->total = fact;
    vf->pcm = malloc((size_t)vf->block_frames * c * sizeof(int16_t));
    vf->raw = malloc(vf->block_bytes);
    if (!vf->pcm || !vf->raw) {
        free(vf->pcm);
        free(vf->raw);
        return -1;
    }
    vf->loaded = -1;
    vf->f = f;
    return 0;
}

int ov_clear(OggVorbis_File *vf)
{
    free(vf->pcm);
    free(vf->raw);
    if (vf->f) fclose(vf->f);
    memset(vf, 0, sizeof(*vf));
    return 0;
}

static int load_block(OggVorbis_File *vf, long block)
{
    if (vf->loaded == block) return 0;
    if (vf->loaded != block - 1 || vf->loaded < 0)
        if (fseek(vf->f, vf->data_start + block * vf->block_bytes, SEEK_SET)) return -1;
    if (fread(vf->raw, 1, vf->block_bytes, vf->f) != (size_t)vf->block_bytes) return -1;
    int c = vf->vi.channels;
    for (int ch = 0; ch < c; ch++) {
        const uint8_t *hd = vf->raw + 4 * ch;
        int pred = (int16_t)(hd[0] | hd[1] << 8);
        int index = hd[2] > 88 ? 88 : hd[2];
        int16_t *out = vf->pcm + ch;
        *out = pred;
        out += c;
        /* 4-byte words, one channel after the other, low nibble first */
        const uint8_t *p = vf->raw + 4 * c + 4 * ch;
        const uint8_t *end = vf->raw + vf->block_bytes;
        for (; p + 4 <= end; p += 4 * c) {
            for (int i = 0; i < 8; i++) {
                int nib = (p[i >> 1] >> ((i & 1) * 4)) & 0xf;
                int step = step_table[index];
                int diff = step >> 3;
                if (nib & 1) diff += step >> 2;
                if (nib & 2) diff += step >> 1;
                if (nib & 4) diff += step;
                pred += (nib & 8) ? -diff : diff;
                pred = pred > 32767 ? 32767 : pred < -32768 ? -32768 : pred;
                index += index_table[nib & 7];
                index = index < 0 ? 0 : index > 88 ? 88 : index;
                *out = pred;
                out += c;
            }
        }
    }
    vf->loaded = block;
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
    int c = vf->vi.channels;
    long want = length / (2 * c), done = 0;
    int16_t *out = (int16_t *)buffer;
    while (done < want && vf->pos < vf->total) {
        long block = vf->pos / vf->block_frames;
        int off = (int)(vf->pos % vf->block_frames);
        if (load_block(vf, block)) break;
        long n = vf->block_frames - off;
        if (n > want - done) n = want - done;
        if (n > vf->total - vf->pos) n = vf->total - vf->pos;
        memcpy(out + done * c, vf->pcm + off * c, (size_t)n * c * sizeof(int16_t));
        done += n;
        vf->pos += n;
    }
    return done * c * 2;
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
    vf->pos = pos < 0 ? 0 : pos > vf->total ? vf->total : (long)pos;
    vf->loaded = -1;
    return 0;
}

int ov_time_seek(OggVorbis_File *vf, ogg_int64_t ms)
{
    return ov_pcm_seek(vf, ms * vf->vi.rate / 1000);
}

ogg_int64_t ov_pcm_tell(OggVorbis_File *vf)
{
    return vf->pos;
}
