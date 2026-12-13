/* `tnfs --engine-sound WORD --wav OUT.wav`, what Studio's Listen plays: the engine of sound_from=WORD (car_piece.h), mixed by the game's sound code to a WAV with no window
 * and no audio device, a second at each of three revs. */
#ifndef TNFS_ENGINE_AUDITION_H
#define TNFS_ENGINE_AUDITION_H

/* 0 when the WAV is written; 1 with the reason on stderr (WORD is not one, or the WAV cannot be written) */
/* port (piece 2): `own_dir` (--engine-own DIR, a car piece's folder; NULL for none): its engine.wav and engine_off.wav in place of WORD's engine */
int engine_audition_run(const char *data_root, const char *word, const char *own_dir, const char *wav_path);

#endif
