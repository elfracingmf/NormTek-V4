/* Experimental: bounded, cooperative speaker-only IMA ADPCM playback. */
#include "app/normvoice.h"
#if NORMVOICE_BANK_READY
#include "platform/jl_sdk/fmrx.h"

typedef struct { uint32_t offset, samples; } VoiceClip_t;
#include "app/normvoice_data.h"

static const int16_t step_table[89] = {
    7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,
    50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,
    253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,
    1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,
    3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,
    10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,
    27086,29794,32767
};
static const int8_t index_delta[8] = { -1,-1,-1,-1,2,4,6,8 };
typedef struct { uint32_t pos; int32_t predictor; int index; } Decoder_t;
typedef struct {
    Decoder_t decoder;
    NormVoicePrompt_t pending, playing;
    uint16_t tail_ms, pending_ms, stall_ms;
    bool active;
} VoiceState_t;
static VoiceState_t voice __attribute__((section(".ram2.normvoice")));

static int16_t decode(Decoder_t *d, const VoiceClip_t *c)
{
    uint8_t code = normvoice_data[c->offset + d->pos / 2u];
    code = (uint8_t)((d->pos++ & 1u) ? code >> 4 : code & 15u);
    int step = step_table[d->index];
    int diff = step >> 3;
    if (code & 4u) diff += step;
    if (code & 2u) diff += step >> 1;
    if (code & 1u) diff += step >> 2;
    d->predictor += code & 8u ? -diff : diff;
    if (d->predictor > 32767) d->predictor = 32767;
    if (d->predictor < -32768) d->predictor = -32768;
    d->index += index_delta[code & 7u];
    if (d->index < 0) d->index = 0;
    if (d->index > 88) d->index = 88;
    return (int16_t)d->predictor;
}
void NORMVOICE_Init(void)
{
    /* RAM2 is NOLOAD; set all fields explicitly. */
    voice = (VoiceState_t){ .pending = NV_NONE, .playing = NV_NONE };
}
void NORMVOICE_Cancel(void)
{
    if (voice.active) FMRX_PcmStop();
    NORMVOICE_Init();
}
bool NORMVOICE_Busy(void)
{
    return voice.active || voice.pending != NV_NONE;
}
void NORMVOICE_Request(NormVoicePrompt_t prompt)
{
    if ((unsigned)prompt >= NV_COUNT || !normvoice_clips[prompt].samples)
        return;
    NORMVOICE_Cancel(); /* most recent accepted key, never a backlog */
    voice.pending = prompt;
}
void NORMVOICE_Tick(bool allowed, uint16_t dt_ms)
{
    if (!allowed) { NORMVOICE_Cancel(); return; }
    if (voice.pending != NV_NONE) {
        if (FMRX_Beeping()) {
            /* Never play a stale prompt after a long alarm or tone. */
            if (voice.pending_ms + dt_ms > 500u) NORMVOICE_Cancel();
            else voice.pending_ms = (uint16_t)(voice.pending_ms + dt_ms);
            return;
        }
        if (!FMRX_PcmStart()) { NORMVOICE_Cancel(); return; }
        voice.playing = voice.pending;
        voice.pending = NV_NONE;
        voice.active = true;
        voice.decoder = (Decoder_t){0};
    }
    if (!voice.active) return;
    const VoiceClip_t *clip = &normvoice_clips[voice.playing];
    if (voice.decoder.pos == clip->samples) {
        if (FMRX_PcmQueued()) {
            voice.tail_ms = 0;
            if ((uint32_t)voice.stall_ms + dt_ms >= 500u)
                NORMVOICE_Cancel();
            else
                voice.stall_ms = (uint16_t)(voice.stall_ms + dt_ms);
            return;
        }
        /* PCM queue empty is not DAC ring empty; allow the audio tail out. */
        if ((uint32_t)voice.tail_ms + dt_ms >= 40u) NORMVOICE_Cancel();
        else voice.tail_ms = (uint16_t)(voice.tail_ms + dt_ms);
        return;
    }
    uint32_t start_pos = voice.decoder.pos;
    /* Bounded work. The interrupt/PCM pump only consumes the queue. */
    for (unsigned block = 0; block < 8 && voice.decoder.pos < clip->samples; block++) {
        uint32_t queued = FMRX_PcmQueued();
        if (queued >= 512u) break;
        uint32_t count = 512u - queued;
        if (count > 64u) count = 64u;
        uint32_t remaining = clip->samples - voice.decoder.pos;
        if (count > remaining) count = remaining;
        int16_t buf[64];
        Decoder_t next = voice.decoder;
        for (uint32_t i = 0; i < count; i++) buf[i] = decode(&next, clip);
        uint32_t accepted = FMRX_PcmPut(buf, count);
        if (accepted == count) voice.decoder = next;
        else {
            /* No sample skipped if the driver accepted only part. */
            if (accepted > count) accepted = count;
            for (uint32_t i = 0; i < accepted; i++) (void)decode(&voice.decoder, clip);
            break;
        }
    }
    if (voice.decoder.pos != start_pos)
        voice.stall_ms = 0;
    else if ((uint32_t)voice.stall_ms + dt_ms >= 500u)
        NORMVOICE_Cancel();           /* a lost DAC must not hold the speaker */
    else
        voice.stall_ms = (uint16_t)(voice.stall_ms + dt_ms);
}
NormVoicePrompt_t NORMVOICE_Key(KEY_Code_t key)
{
    key = KEY_BASE(key);
    int d = KEY_Digit(key);
    if (d >= 0) return (NormVoicePrompt_t)(NV_ZERO + d);
    switch (key) {
    case KEY_MENU: return NV_MENU;
    case KEY_EXIT: return NV_EXIT;
    case KEY_UP: return NV_UP;
    case KEY_DOWN: return NV_DOWN;
    case KEY_AB: return NV_AB;
    case KEY_VM: return NV_VFO;
    case KEY_STAR: return NV_STAR;
    case KEY_HASH: return NV_HASH;
    case KEY_LAMP: return NV_LIGHT;
    case KEY_EQUALS: return NV_SELECT;
    default: return NV_NONE;
    }
}
#endif
