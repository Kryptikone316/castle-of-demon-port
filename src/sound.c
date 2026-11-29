/* The game's sound. scene.scn lists each scene's effects (kind 200) and music
 * (kind 300); a script names one by its place in its own scene's list.
 *
 * As in the original: each effect has one voice, so playing it again starts it
 * over while different effects overlap; there is one piece of music, which a
 * scene change stops.
 *
 * Two threads meet here. The game's thread posts requests; the audio thread
 * mixes. The lock is only held to hand requests over and to add up effects -
 * never while the music is being decoded. */
#include "sound.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data.h"
#include "zg.h"

#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#include "third_party/dr_mp3.h"

enum { RES_SOUND = 200, RES_MUSIC = 300 };
#define MAX_ENTRIES 256
#define MAX_SAMPLES 64
#define MP3_BLOCK 1152
#define MIX_BLOCK 512
#define FULL_LEVEL 10000        /* the scripts' scale for volume */

typedef struct {
	int scene, kind, index;         /* index: place among the scene's own */
	int sample;                     /* effects: which decoded sample */
	char path[132];
} Entry;

typedef struct {
	char path[132];
	int16_t *pcm;                   /* mono, SOUND_RATE */
	int len;
	int pos, playing, loop;         /* the voice (under the lock) */
} Sample;

typedef struct {
	drmp3 mp3;
	uint8_t *file;
	int loop, ended;
	int16_t block[MP3_BLOCK * 2];
	int have, at;                   /* frames in block, next one */
	uint32_t step, phase;           /* 16.16: source frames per output frame */
	int from, to;                   /* the two source samples around phase */
} Music;

static Entry entries[MAX_ENTRIES];
static int nentries;
static Sample samples[MAX_SAMPLES];
static int nsamples;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static Music *incoming;         /* under the lock: the next music (NULL: silence) */
static int has_incoming;
static int script_level = FULL_LEVEL, user_level = 100;
static int stat_voices;
static long stat_clipped;
static Music *music;            /* the audio thread's own */

/* ------------------------------------------------------------- loading */

static uint32_t le32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static int le16(const uint8_t *p) { return p[0] | (p[1] << 8); }

/* plain PCM, 8 or 16 bit, mono or stereo -> mono at SOUND_RATE */
static int16_t *decode_wav(const uint8_t *w, long n, int *out_len)
{
	if (n < 12 || memcmp(w, "RIFF", 4) || memcmp(w + 8, "WAVE", 4)) return NULL;
	int channels = 0, rate = 0, bits = 0, format = 0;
	const uint8_t *body = NULL;
	long bytes = 0;
	for (long p = 12; p + 8 <= n; ) {
		const long size = (long)le32(w + p + 4), at = p + 8;
		if (size < 0 || size > n) break;
		if (!memcmp(w + p, "fmt ", 4) && size >= 16 && at + 16 <= n) {
			format = le16(w + at);
			channels = le16(w + at + 2);
			rate = (int)le32(w + at + 4);
			bits = le16(w + at + 14);
		} else if (!memcmp(w + p, "data", 4)) {
			body = w + at;
			bytes = at + size <= n ? size : n - at;
		}
		p = at + size + (size & 1);
	}
	if (!body || format != 1 || (bits != 8 && bits != 16) || channels < 1 || channels > 2
	    || rate < 4000 || rate > 96000) return NULL;
	const int width = channels * bits / 8;
	const long frames = bytes / width;
	if (frames < 1 || frames > (10L * 96000)) return NULL;
	const long len = (long)((int64_t)frames * SOUND_RATE / rate);
	int16_t *out = malloc((size_t)(len ? len : 1) * sizeof(*out));
	if (!out) return NULL;
	for (long i = 0; i < len; i++) {
		const int64_t where = (int64_t)i * rate;
		const long a = (long)(where / SOUND_RATE), b = a + 1 < frames ? a + 1 : a;
		const int part = (int)(where % SOUND_RATE);
		int v[2];
		for (int k = 0; k < 2; k++) {
			const uint8_t *s = body + (size_t)(k ? b : a) * width;
			int sum = 0;
			for (int c = 0; c < channels; c++)
				sum += bits == 8 ? ((int)s[c] - 128) * 256 : (int16_t)le16(s + 2 * c);
			v[k] = sum / channels;
		}
		out[i] = (int16_t)(v[0] + (int)((int64_t)(v[1] - v[0]) * part / SOUND_RATE));
	}
	*out_len = (int)len;
	return out;
}

static int sample_for(const char *path)
{
	for (int i = 0; i < nsamples; i++)
		if (!strcmp(samples[i].path, path)) return i;
	if (nsamples >= MAX_SAMPLES) return -1;
	long n;
	uint8_t *wav = data_load(path, &n);
	Sample *s = &samples[nsamples];
	memset(s, 0, sizeof(*s));
	s->pcm = wav ? decode_wav(wav, n, &s->len) : NULL;
	free(wav);
	if (!s->pcm) {
		fprintf(stderr, "sound: cannot use %s\n", path);
		return -1;
	}
	snprintf(s->path, sizeof(s->path), "%s", path);
	return nsamples++;
}

int sound_open(void)
{
	long n;
	uint8_t *scn = data_load("scene.scn", &n);
	if (!scn) return -1;
	nentries = nsamples = 0;
	script_level = FULL_LEVEL;
	for (long p = 4; p + 136 <= n && nentries < MAX_ENTRIES; p += 136) {
		const int scene = zg_int(scn + p, 0), kind = zg_int(scn + p, 4);
		if (scene <= 0 || (kind != RES_SOUND && kind != RES_MUSIC)) continue;
		Entry *e = &entries[nentries];
		e->scene = scene;
		e->kind = kind;
		e->index = 0;
		for (int i = 0; i < nentries; i++)
			if (entries[i].scene == scene && entries[i].kind == kind) e->index++;
		memcpy(e->path, scn + p + 8, 128);
		e->path[128] = 0;
		e->sample = kind == RES_SOUND ? sample_for(e->path) : -1;
		nentries++;
	}
	free(scn);
	long total = 0;
	for (int i = 0; i < nsamples; i++) total += samples[i].len;
	fprintf(stderr, "sound: %d effects ready (%ld kB)\n", nsamples, total * 2 / 1024);
	return 0;
}

static void music_free(Music *m)
{
	if (!m) return;
	drmp3_uninit(&m->mp3);
	free(m->file);
	free(m);
}

/* the audio thread must have stopped */
void sound_close(void)
{
	music_free(music);
	music_free(incoming);
	music = incoming = NULL;
	has_incoming = 0;
	for (int i = 0; i < nsamples; i++) free(samples[i].pcm);
	nsamples = nentries = 0;
}

static const Entry *find(int scene, int kind, int index)
{
	for (int i = 0; i < nentries; i++)
		if (entries[i].scene == scene && entries[i].kind == kind && entries[i].index == index)
			return &entries[i];
	return NULL;
}

static Music *music_load(const char *path, int loop)
{
	long n;
	uint8_t *file = data_load(path, &n);
	Music *m = file ? calloc(1, sizeof(*m)) : NULL;
	if (!m || !drmp3_init_memory(&m->mp3, file, (size_t)n, NULL)) {
		fprintf(stderr, "sound: cannot play %s\n", path);
		free(file);
		free(m);
		return NULL;
	}
	if (m->mp3.channels < 1 || m->mp3.channels > 2) {
		fprintf(stderr, "sound: %s has %d channels\n", path, (int)m->mp3.channels);
		drmp3_uninit(&m->mp3);
		free(file);
		free(m);
		return NULL;
	}
	m->file = file;
	m->loop = loop;
	m->step = (uint32_t)(((uint64_t)m->mp3.sampleRate << 16) / SOUND_RATE);
	m->phase = 2u << 16;            /* read two samples before the first output */
	return m;
}

static void hand_over(Music *next)
{
	pthread_mutex_lock(&lock);
	Music *unused = has_incoming ? incoming : NULL;
	incoming = next;
	has_incoming = 1;
	script_level = FULL_LEVEL;      /* new music starts at full */
	pthread_mutex_unlock(&lock);
	music_free(unused);
}

void sound_event(const AudioEvent *e)
{
	if (e->kind == AUDIO_SFX) {
		const Entry *r = find(e->scene, RES_SOUND, e->id);
		if (!r || r->sample < 0) return;
		pthread_mutex_lock(&lock);
		Sample *s = &samples[r->sample];
		s->pos = 0;
		s->playing = 1;
		s->loop = e->loop;
		pthread_mutex_unlock(&lock);
	} else if (e->kind == AUDIO_MUSIC) {
		const Entry *r = find(e->scene, RES_MUSIC, e->id);
		if (r) hand_over(music_load(r->path, e->loop));
	} else if (e->kind == AUDIO_STOP_MUSIC) {
		hand_over(NULL);
	} else if (e->kind == AUDIO_VOLUME) {
		pthread_mutex_lock(&lock);
		script_level = e->loop < 0 ? 0 : e->loop > FULL_LEVEL ? FULL_LEVEL : e->loop;
		pthread_mutex_unlock(&lock);
	}
}

void sound_set_music_level(int percent)
{
	pthread_mutex_lock(&lock);
	user_level = percent < 0 ? 0 : percent > 100 ? 100 : percent;
	pthread_mutex_unlock(&lock);
}

/* ------------------------------------------------------------- mixing */

/* the next source sample, as mono; 0 once the music is over */
static int music_next(Music *m, int *out)
{
	if (m->at >= m->have) {
		m->have = (int)drmp3_read_pcm_frames_s16(&m->mp3, MP3_BLOCK, m->block);
		if (m->have <= 0 && m->loop) {
			drmp3_seek_to_pcm_frame(&m->mp3, 0);
			m->have = (int)drmp3_read_pcm_frames_s16(&m->mp3, MP3_BLOCK, m->block);
		}
		m->at = 0;
		if (m->have <= 0) return 0;
	}
	if (m->mp3.channels == 2) *out = (m->block[2 * m->at] + m->block[2 * m->at + 1]) / 2;
	else *out = m->block[m->at];
	m->at++;
	return 1;
}

static void music_add(Music *m, int32_t *sum, int frames, int level /* of 256 */)
{
	for (int i = 0; i < frames && !m->ended; i++) {
		while (m->phase >= (1u << 16)) {
			int v;
			if (!music_next(m, &v)) { m->ended = 1; return; }
			m->from = m->to;
			m->to = v;
			m->phase -= 1u << 16;
		}
		const int v = m->from + (int)(((int64_t)(m->to - m->from) * m->phase) >> 16);
		sum[i] += (v * level) >> 8;
		m->phase += m->step;
	}
}

static void mix_block(int16_t *stereo, int frames)
{
	int32_t sum[MIX_BLOCK];
	memset(sum, 0, (size_t)frames * sizeof(sum[0]));

	pthread_mutex_lock(&lock);
	Music *old = NULL;
	if (has_incoming) {
		old = music;
		music = incoming;
		incoming = NULL;
		has_incoming = 0;
	}
	const int level = (int)((int64_t)script_level * user_level * 256 / (FULL_LEVEL * 100));
	int voices = 0;
	for (int k = 0; k < nsamples; k++) {
		Sample *s = &samples[k];
		if (!s->playing) continue;
		voices++;
		for (int i = 0; i < frames && s->playing; ) {
			int n = s->len - s->pos;
			if (n > frames - i) n = frames - i;
			for (int j = 0; j < n; j++) sum[i + j] += s->pcm[s->pos + j];
			i += n;
			s->pos += n;
			if (s->pos >= s->len) {
				s->pos = 0;
				if (!s->loop || s->len <= 0) s->playing = 0;
			}
		}
	}
	if (voices > stat_voices) stat_voices = voices;
	pthread_mutex_unlock(&lock);

	music_free(old);
	if (music) music_add(music, sum, frames, level);

	long clipped = 0;
	for (int i = 0; i < frames; i++) {
		int v = sum[i];
		if (v > 32767) { v = 32767; clipped++; }
		else if (v < -32768) { v = -32768; clipped++; }
		stereo[2 * i] = stereo[2 * i + 1] = (int16_t)v;
	}
	if (clipped) {
		pthread_mutex_lock(&lock);
		stat_clipped += clipped;
		pthread_mutex_unlock(&lock);
	}
}

void sound_mix(int16_t *stereo, int frames)
{
	while (frames > 0) {
		const int n = frames > MIX_BLOCK ? MIX_BLOCK : frames;
		mix_block(stereo, n);
		stereo += 2 * n;
		frames -= n;
	}
}

void sound_stats(int *voices_max, long *clipped)
{
	pthread_mutex_lock(&lock);
	*voices_max = stat_voices;
	*clipped = stat_clipped;
	stat_voices = 0;
	stat_clipped = 0;
	pthread_mutex_unlock(&lock);
}
