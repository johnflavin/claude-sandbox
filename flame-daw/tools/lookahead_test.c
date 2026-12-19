/* Encode with a chosen FLAME lookahead; report final flush size. usage: lookahead_test kbps lookahead out.mp3 < f32le stereo 44.1k */
#include <lame/lame.h>
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv) {
    int kbps = atoi(argv[1]), la = atoi(argv[2]); FILE *o = fopen(argv[3], "wb");
    lame_global_flags *gf = lame_init();
    lame_set_num_channels(gf, 2); lame_set_in_samplerate(gf, 44100); lame_set_brate(gf, kbps);
    if (la >= 0) lame_set_flame_option(gf, "lookahead", la);
    if (lame_init_params(gf) < 0) return 1;
    float in[4096 * 2], l[4096], r[4096]; static unsigned char out[1 << 20]; size_t n;
    while ((n = fread(in, 8, 4096, stdin)) > 0) {
        for (size_t i = 0; i < n; i++) { l[i] = in[2 * i] * 32768.f; r[i] = in[2 * i + 1] * 32768.f; }
        fwrite(out, 1, lame_encode_buffer_float(gf, l, r, (int) n, out, sizeof out), o);
    }
    int f = lame_encode_flush(gf, out, sizeof out); fwrite(out, 1, f, o);
    printf("%3d kbps lookahead %2d: final flush %5d B\n", kbps, la, f); return 0;
}
