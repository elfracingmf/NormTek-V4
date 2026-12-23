# NormTek V4 startup voice (source candidate)

This is a system-level change for the NormTek fork of Open-UV5R-Mini,
not an installable app. The approved source is
`assets/normtek/voice/startup.wav` (2.280 seconds of 8 kHz, signed
16-bit mono PCM, SHA-256
`3ef0955624b9b122d35c46b639f6fe50d6bc53617d40d02e8de01420ecf48e70`).
It is the approved "Sophisticated AI" short-pause recording, not the
user's example recording. Its timing is unchanged. The bank generator
raises its low input gain to a peak of 19000 before ADPCM encoding;
the source WAV is unchanged. The encoded payload is 9120 bytes.

The About heading says NORMTEK V4. The upstream application/API version
and actual build identifier are not changed or forged.

## Operation

The startup prompt is requested once, during the first five seconds of
the main loop, after both PTT contacts have been released long enough
to be armed. This does not extend the splash-picture hold. Normal
booting, radio reception, PTT, reprogramming and apps take priority.
It is skipped if no idle opportunity is found. BEEP enables or disables
speech as well as the existing key tones. Voice requires the FM/DAC
libraries and a normal main screen. It is silent during safe start,
hidden menus, sleep, active monitoring, scans, VOX, received traffic,
an app or a digital audio mode, cable/BT sessions, and RF sessions.
Opening a home app takes priority over the startup clip. A build with
CHIRP enabled but no monitor deliberately skips speech.

The existing 512-sample PCM queue supplies the speaker. The decoder
feeds bounded blocks of 64 samples, stops on an interrupt, invalid
radio state or a stalled queue, and allows the final DAC ring to drain.
Existing radio beeps/tones preempt voice. Neither transmitter settings
nor RF calibration, app storage, flash mappings, update core, or
application API layout are changed. The startup picture stays in its
existing external-flash location.

## Key and menu prompts

The decoder and key hooks accept individually approved 8 kHz,
16-bit mono WAVs in `assets/normtek/voice/`. Only startup is populated
in this source candidate. No label or menu announcement is claimed
to be recorded when its WAV is missing. Key beeps remain enabled
according to the existing setting. Audible app-internal keys and
semantic menu/value announcements require separate integration and
matching recordings. Shutdown speech is not implemented.

To add matching recordings later, use the names defined in
`tools/mknormtekvoice.py` and regenerate:

    python tools/mknormtekvoice.py
    python tests/normvoice_host.py

The bank has a 48 KiB limit; each clip is at most four seconds.
The target linker's limits still apply to the entire system image.
The generated data is included in the source so Python/audio tools are
not required on a radio or during an ordinary firmware compile.

## Build and validation status

Host decoder and PCM queue tests cover cancellation, absent clips,
start refusal, beep priority, stalled queue, tail drain and exact
sample continuity on partial queue writes. No radio audio playback
or full pi32v2 target link has been verified in the preparation
environment. The project's existing Build workflow fetches the
pinned toolchain and vendor libraries and builds both radio kinds
(including debug images).
Use the NRFB output only for the verified NRFB target. Do not
substitute NRF or an NRFB V0.04 cable container for V0.05.

The preferred follow-up is to verify the built artifact, current
radio build/layout/API and recovery backups, then evaluate a
system-only update rather than erase or reinstall applications.
Follow the project's `docs/TESTING.md` and `docs/PATCH-UPDATE.md`.
Do not flash this source ZIP or a raw binary as a UFW file.
