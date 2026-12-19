/* Feed PCM in host-sized chunks and report how many bytes lame_encode_flush() emits.
 * usage: flush_probe kbps channels rate chunk < f32le_interleaved */
#include <lame/lame.h>
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv) {
    int kbps = atoi(argv[1]), ch = atoi(argv[2]), rate = atoi(argv[3]), chunk = atoi(argv[4]);
    lame_global_flags *gf = lame_init();
    lame_set_num_channels(gf, ch); lame_set_in_samplerate(gf, rate);
    lame_set_brate(gf, kbps); lame_set_mode(gf, ch == 1 ? MONO : JOINT_STEREO); lame_set_quality(gf, 2);
    if (lame_init_params(gf) < 0) return 1;
    float *in = malloc(sizeof(float) * chunk * ch), *l = malloc(sizeof(float) * chunk), *r = malloc(sizeof(float) * chunk);
    static unsigned char out[1 << 20]; size_t n; int maxcall = 0;
    while ((n = fread(in, sizeof(float) * ch, chunk, stdin)) > 0) {
        for (size_t i = 0; i < n; i++) { l[i] = in[i * ch] * 32768.f; r[i] = in[i * ch + ch - 1] * 32768.f; }
        int b = lame_encode_buffer_float(gf, l, r, (int) n, out, sizeof out);   /* TwistedWave's call */
        if (b > maxcall) maxcall = b;
    }
    int f = lame_encode_flush(gf, out, sizeof out);
    printf("%s %3d kbps %s %d Hz: max per-call %5d B, final flush %6d B, out rate %d\n",
           get_lame_version(), kbps, ch == 1 ? "mono  " : "stereo", rate, maxcall, f, lame_get_out_samplerate(gf));
    return 0;
}
