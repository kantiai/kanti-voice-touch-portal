/* Kanti Voice for Touch Portal. Touch Portal starts this program; it says what the actions ask for.
   Messages are one JSON object a line, on 127.0.0.1:12136. Apache-2.0. */
#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#include <mmsystem.h>
#else
#include <arpa/inet.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#define closesocket close
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "kanti_lib.h"

#define ID "com.kantiai.voice"

/* The text after "key": in line, from place *at on, without its JSON escapes. NULL when there is none. */
static char *text_of(const char *line, const char *key, const char **at)
{
	char want[64];
	snprintf(want, sizeof want, "\"%s\"", key);
	const char *p = strstr(at && *at ? *at : line, want);
	if (!p) return NULL;
	p += strlen(want);
	while (*p == ' ' || *p == ':') p++;
	if (*p++ != '"') return NULL;
	char *out = malloc(strlen(p) + 1), *o = out;
	if (!out) return NULL;
	for (; *p && *p != '"'; p++) {
		if (*p != '\\') { *o++ = *p; continue; }
		switch (*++p) {
		case 0: goto end;
		case 'n': case 'r': case 't': case 'b': case 'f': *o++ = ' '; break;
		case 'u': {
			unsigned c = 0, low = 0;
			if (sscanf(p + 1, "%4x", &c) != 1 || strlen(p) < 5) goto end;
			p += 4;
			if (c >= 0xD800 && c < 0xDC00 && p[1] == '\\' && p[2] == 'u' && sscanf(p + 3, "%4x", &low) == 1 && strlen(p) >= 7) {
				c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
				p += 6;
			}
			if (c < 0x80) *o++ = (char)c;
			else if (c < 0x800) { *o++ = (char)(0xC0 | c >> 6); *o++ = (char)(0x80 | (c & 63)); }
			else if (c < 0x10000) { *o++ = (char)(0xE0 | c >> 12); *o++ = (char)(0x80 | (c >> 6 & 63)); *o++ = (char)(0x80 | (c & 63)); }
			else { *o++ = (char)(0xF0 | c >> 18); *o++ = (char)(0x80 | (c >> 12 & 63)); *o++ = (char)(0x80 | (c >> 6 & 63)); *o++ = (char)(0x80 | (c & 63)); }
			break;
		}
		default: *o++ = *p;
		}
	}
end:
	*o = 0;
	if (at) *at = p;
	return out;
}

/* A new sentence, or Stop, ends the one before. */
#ifdef _WIN32
static uint8_t *sound;
static void quiet(void)
{
	PlaySoundA(NULL, NULL, 0);
	kanti_free(sound);
	sound = NULL;
}
static void say(const char *text)
{
	quiet();
	if (kanti_say_wav(text, KANTI_DEFAULT_SEED, &sound) > 0) PlaySoundA((LPCSTR)sound, NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}
#else
static pid_t player;
static char dir[] = "/tmp/kanti-voice-XXXXXX", file[64];
static void quiet(void)
{
	if (player > 0) { kill(player, SIGTERM); waitpid(player, NULL, 0); }
	player = 0;
}
static void say(const char *text)
{
	quiet();
	if (kanti_say_wav_file(text, KANTI_DEFAULT_SEED, file) <= 0) return;
	player = fork();
	if (player) return;
#ifdef __APPLE__
	execl("/usr/bin/afplay", "afplay", file, (char *)NULL);
#else
	execlp("paplay", "paplay", file, (char *)NULL);
	execlp("aplay", "aplay", "-q", file, (char *)NULL);
#endif
	_exit(127);
}
#endif

int main(void)
{
#ifdef _WIN32
	WSADATA w;
	WSAStartup(MAKEWORD(2, 2), &w);
#else
	signal(SIGPIPE, SIG_IGN);
	if (!mkdtemp(dir)) return 1;
	snprintf(file, sizeof file, "%s/voice.wav", dir);
#endif
	kanti_init();
	struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(12136) };
	a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
#ifdef _WIN32
	SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
#else
	int s = socket(AF_INET, SOCK_STREAM, 0);
#endif
	static const char hello[] = "{\"type\":\"pair\",\"id\":\"" ID "\"}\n";
	if (connect(s, (struct sockaddr *)&a, sizeof a) || send(s, hello, sizeof hello - 1, 0) < 0) {
		fputs("Touch Portal is not running.\n", stderr);
		return 1;
	}
	size_t room = 1 << 16, have = 0;
	char *buf = malloc(room);
	int go = buf != NULL;
	while (go) {
		if (have + 1 >= room) {
			char *more = realloc(buf, room *= 2);
			if (!more) break;
			buf = more;
		}
		int n = (int)recv(s, buf + have, (int)(room - have - 1), 0);
		if (n <= 0) break;
		have += (size_t)n;
		buf[have] = 0;
		for (char *end; go && (end = strchr(buf, '\n')); ) {
			*end = 0;
			char *type = text_of(buf, "type", NULL), *action = text_of(buf, "actionId", NULL);
			if (type && !strcmp(type, "info")) { puts(buf); fflush(stdout); }
			if (type && !strcmp(type, "closePlugin")) go = 0;
			if (type && !strcmp(type, "action") && action) {
				if (!strcmp(action, ID ".stop")) quiet();
				if (!strcmp(action, ID ".say")) {
					const char *at = strstr(buf, "\"" ID ".text\"");
					char *text = NULL;
					if (at) {
						const char *from = at; /* "value" may stand before or after its "id" */
						while (from > buf && *from != '{') from--;
						text = text_of(from, "value", NULL);
					}
					if (text) say(text);
					free(text);
				}
			}
			free(type); free(action);
			have -= (size_t)(end + 1 - buf);
			memmove(buf, end + 1, have + 1);
		}
	}
	quiet();
	closesocket(s);
	free(buf);
#ifndef _WIN32
	unlink(file);
	rmdir(dir);
#endif
	return 0;
}
