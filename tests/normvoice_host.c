/* Host test of the actual recorded bank's decoder and PCM queue logic.
 * The DAC and scheduler are simulated, not radio hardware. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "app/normvoice.h"

typedef struct { uint32_t offset, samples; } VoiceClip_t;
#include "app/normvoice_data.h"

static int16_t output[32000];
static unsigned used, queued, starts, stops, max_accept;
static bool playing, start_ok, beeping;

bool FMRX_Beeping(void) { return beeping; }
bool FMRX_PcmStart(void)
{
    starts++;
    if (!start_ok) return false;
    assert(!playing);
    playing = true;
    queued = used = 0;
    return true;
}
uint32_t FMRX_PcmQueued(void) { return queued; }
uint32_t FMRX_PcmPut(const int16_t *x, uint32_t n)
{
    assert(playing);
    if (n > 512u - queued) n = 512u - queued;
    if (n > max_accept) n = max_accept;
    assert(used + n <= sizeof(output)/sizeof(*output));
    for (unsigned i = 0; i < n; i++) output[used++] = x[i];
    queued += n;
    return n;
}
void FMRX_PcmStop(void)
{
    assert(playing);
    playing = false;
    queued = 0;
    stops++;
}
static void reset(void)
{
    NORMVOICE_Init();
    playing = beeping = false;
    start_ok = true;
    starts = stops = queued = used = 0;
    max_accept = 64;
}
static void drain(unsigned n)
{
    queued = queued > n ? queued - n : 0;
}
static void complete(const char *path)
{
    unsigned tail = 0;
    NORMVOICE_Request(NV_STARTUP);
    assert(NORMVOICE_Busy());
    for (int tick = 0; tick < 4000 && NORMVOICE_Busy(); ++tick) {
        drain(80);
        if (used == normvoice_clips[NV_STARTUP].samples && queued == 0u)
            tail++;
        NORMVOICE_Tick(true, 10);
        if (tail && tail < 4)
            assert(NORMVOICE_Busy());
    }
    assert(!NORMVOICE_Busy());
    assert(starts == 1 && stops == 1);
    assert(used == normvoice_clips[NV_STARTUP].samples && tail >= 4u);
    FILE *out = fopen(path, "wb");
    assert(out);
    for (unsigned i = 0; i < used; i++) {
        uint16_t v = (uint16_t)output[i];
        fputc(v & 255u, out);
        fputc(v >> 8, out);
    }
    assert(!fclose(out));
}
int main(int argc, char **argv)
{
    assert(argc == 3);
    reset();
    if (!normvoice_clips[NV_MENU].samples) NORMVOICE_Request(NV_MENU);
    NORMVOICE_Request(NV_NONE);
    NORMVOICE_Request((NormVoicePrompt_t)999);
    NORMVOICE_Tick(true, 10);
    assert(!NORMVOICE_Busy() && starts == 0 && stops == 0);
    assert(NORMVOICE_Key(KEY_0) == NV_ZERO);
    assert(NORMVOICE_Key(KEY_9) == NV_NINE);
    assert(NORMVOICE_Key(KEY_LONG(KEY_MENU)) == NV_MENU);
    assert(NORMVOICE_Key(KEY_INVALID) == NV_NONE);

    NORMVOICE_Request(NV_STARTUP);
    beeping = true;
    for (int i = 0; i < 5; ++i) NORMVOICE_Tick(true, 10);
    assert(NORMVOICE_Busy() && starts == 0);
    beeping = false;
    NORMVOICE_Tick(true, 10);
    assert(playing && used > 0);
    NORMVOICE_Tick(false, 10);         /* PTT / call / app / cable gate */
    assert(!NORMVOICE_Busy() && stops == 1 && !playing);
    NORMVOICE_Cancel();                /* no repeated stop of someone else's PCM */
    assert(stops == 1);

    reset();
    NORMVOICE_Request(NV_STARTUP);
    beeping = true;
    for (int i = 0; i < 60; ++i) NORMVOICE_Tick(true, 10);
    assert(!NORMVOICE_Busy() && starts == 0);
    reset();
    NORMVOICE_Request(NV_STARTUP);
    start_ok = false;
    NORMVOICE_Tick(true, 10);
    assert(!NORMVOICE_Busy() && starts == 1 && stops == 0);
    reset();
    NORMVOICE_Request(NV_STARTUP);
    for (int i = 0; i < 100; ++i) NORMVOICE_Tick(true, 10);  /* DAC stalled */
    assert(!NORMVOICE_Busy() && stops == 1);
    reset();
    complete(argv[1]);
    reset();
    max_accept = 57;                   /* simulate partial enqueue (no sample skipped) */
    complete(argv[2]);
    puts("NormTek voice: queue, cancellation, bank absence, timeouts and drain passed");
    return 0;
}
