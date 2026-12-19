/* Replays the LAME call sequence of Audacity 4's MP3 exporter in CBR mode
 * (au3/modules/import-export/mod-mp3/ExportMP3.cpp: InitializeStream,
 * EncodeBufferStereo/EncodeRemainderStereo, FinishStream), so that whichever
 * libmp3lame.so.0 the dynamic linker picks up is driven exactly as Audacity
 * would drive it.
 *
 * usage: audacity_harness <kbps> <channels> <rate> < interleaved_f32le_pcm > out.mp3
 */
#include <lame/lame.h>
#include <stdio.h>
#include <stdlib.h>

enum { SAMPLES_PER_CHUNK = 220500 };
/* Audacity's mOutBufferSize */
enum { OUT_BUFFER_SIZE = SAMPLES_PER_CHUNK * (320 / 8) / 8 + 4 * 1152 * (320 / 8) / 8 + 512 };

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "usage: %s kbps channels rate < f32le > out.mp3\n", argv[0]);
        return 2;
    }
    int kbps = atoi(argv[1]), channels = atoi(argv[2]), rate = atoi(argv[3]);

    lame_global_flags *gf = lame_init();
    lame_set_error_protection(gf, 0);
    lame_set_num_channels(gf, channels);
    lame_set_in_samplerate(gf, rate);
    lame_set_out_samplerate(gf, rate);
    lame_set_disable_reservoir(gf, 0);
    lame_set_bWriteVbrTag(gf, 1);
    lame_set_VBR(gf, vbr_off);                 /* MODE_CBR (Audacity's default mode) */
    lame_set_brate(gf, kbps);
    lame_set_mode(gf, channels == 1 ? MONO : JOINT_STEREO);
    if (lame_init_params(gf) < 0) {
        fprintf(stderr, "lame_init_params failed\n");
        return 1;
    }
    fprintf(stderr, "library: LAME %s\n", get_lame_version());

    float *in = malloc(sizeof(float) * SAMPLES_PER_CHUNK * channels);
    unsigned char *out = malloc(OUT_BUFFER_SIZE);
    size_t n;
    while ((n = fread(in, sizeof(float) * channels, SAMPLES_PER_CHUNK, stdin)) > 0) {
        int bytes = channels == 2
            ? lame_encode_buffer_interleaved_ieee_float(gf, in, (int) n, out, OUT_BUFFER_SIZE)
            : lame_encode_buffer_ieee_float(gf, in, in, (int) n, out, OUT_BUFFER_SIZE);
        if (bytes < 0) {
            fprintf(stderr, "encode error %d\n", bytes);
            return 1;
        }
        fwrite(out, 1, (size_t) bytes, stdout);
    }
    int bytes = lame_encode_flush(gf, out, OUT_BUFFER_SIZE);
    if (bytes < 0) {
        fprintf(stderr, "flush error %d\n", bytes);
        return 1;
    }
    fwrite(out, 1, (size_t) bytes, stdout);
    lame_close(gf);
    return 0;
}
