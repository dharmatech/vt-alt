#include <u.h>
#include <libc.h>
#include <draw.h>
#include <thread.h>
#include <keyboard.h>

#include "kbd.h"

enum {
	Nkey = 256,
	Nbuf = 4096,
};

typedef struct Kbdstate Kbdstate;
struct Kbdstate {
	Keyboardctl	*kc;
	Rune	key[Nkey];
	int	nkey;
	int	caps;
	Rune	repeat;
	int	skipc;
};

int
mapphysicalbs(Rune *r, int raw, int bsdel)
{
	if(*r != Kphysicalbs)
		return 0;
	if(raw && bsdel){
		*r = Kdel;
		return 1;
	}
	*r = Kbs;
	return 0;
}

static int
has(Rune *key, int nkey, Rune r)
{
	int i;

	for(i = 0; i < nkey; i++)
		if(key[i] == r)
			return 1;
	return 0;
}

static int
ismod(Rune r)
{
	switch(r){
	case Kshift:
	case Kalt:
	case Kctl:
	case Kcaps:
	case Knum:
	case Kaltgr:
	case Kmod4:
		return 1;
	}
	return 0;
}

static Rune
shift(Rune r)
{
	if(r >= 'a' && r <= 'z')
		return r + ('A' - 'a');
	switch(r){
	case '`': return '~';
	case '1': return '!';
	case '2': return '@';
	case '3': return '#';
	case '4': return '$';
	case '5': return '%';
	case '6': return '^';
	case '7': return '&';
	case '8': return '*';
	case '9': return '(';
	case '0': return ')';
	case '-': return '_';
	case '=': return '+';
	case '[': return '{';
	case ']': return '}';
	case '\\': return '|';
	case ';': return ':';
	case '\'': return '"';
	case ',': return '<';
	case '.': return '>';
	case '/': return '?';
	}
	return r;
}

static Rune
control(Rune r)
{
	if(r >= 'a' && r <= 'z')
		return r - 'a' + 1;
	if(r >= 'A' && r <= 'Z')
		return r - 'A' + 1;
	if(r >= '@' && r <= '_')
		return r & 0x1f;
	if(r == '?')
		return 0x7f;
	return r;
}

static Rune
translate(Kbdstate *s, Rune r)
{
	if(has(s->key, s->nkey, Kshift))
		r = shift(r);
	else if(has(s->key, s->nkey, Kctl))
		r = control(r);
	if(s->caps && r >= 'a' && r <= 'z')
		r += 'A' - 'a';
	return r;
}

static void
sendkey(Kbdstate *s, Rune base)
{
	Rune esc, r;

	if(base == Kbs)
		r = Kphysicalbs;
	else
		r = translate(s, base);
	if(has(s->key, s->nkey, Kalt)){
		esc = Kesc;
		send(s->kc->c, &esc);
	}
	if(r != 0)
		send(s->kc->c, &r);
}

static void
state(Kbdstate *s, char *p)
{
	Rune key[Nkey], r;
	int nkey;

	nkey = 0;
	while(*p != 0 && nkey < nelem(key)){
		p += chartorune(&r, p);
		if(r != 0 && r != Runeerror)
			key[nkey++] = r;
	}

	if(has(key, nkey, Kcaps) && !has(s->key, s->nkey, Kcaps))
		s->caps ^= 1;

	memmove(s->key, key, nkey * sizeof(key[0]));
	s->nkey = nkey;
}

static void
keymsg(Kbdstate *s, char *msg)
{
	Rune old[Nkey], r;
	int i, nold;

	switch(msg[0]){
	case 'k':
		nold = s->nkey;
		memmove(old, s->key, nold * sizeof(old[0]));
		state(s, msg+1);
		for(i = 0; i < s->nkey; i++){
			r = s->key[i];
			if(ismod(r) || has(old, nold, r))
				continue;
			sendkey(s, r);
			s->repeat = r;
			s->skipc = 1;
		}
		break;
	case 'K':
		state(s, msg+1);
		if(s->repeat != 0 && !has(s->key, s->nkey, s->repeat)){
			s->repeat = 0;
			s->skipc = 0;
		}
		break;
	case 'c':
		if(s->repeat == 0 || has(s->key, s->nkey, Kalt))
			break;
		if(s->skipc){
			s->skipc = 0;
			break;
		}
		sendkey(s, s->repeat);
		break;
	}
}

static void
metakbdproc(void *v)
{
	Kbdstate s;
	Keyboardctl *kc;
	char buf[Nbuf], *p, *z;
	int m, n;

	kc = v;
	threadsetname("metakbdproc");
	memset(&s, 0, sizeof(s));
	s.kc = kc;
	n = 0;
	while((m = read(kc->consfd, buf+n, sizeof(buf)-n)) > 0){
		n += m;
		p = buf;
		while((z = memchr(p, 0, buf+n-p)) != nil){
			keymsg(&s, p);
			p = z+1;
		}
		n = buf+n-p;
		memmove(buf, p, n);
		if(n == sizeof(buf))
			n = 0;
	}
	close(kc->consfd);
	kc->consfd = -1;
	threadexits(nil);
}

Keyboardctl*
initmetakeyboard(char *file)
{
	Keyboardctl *kc;

	kc = mallocz(sizeof(*kc), 1);
	if(kc == nil)
		return nil;
	kc->file = strdup(file);
	kc->consfd = open(file, OREAD|OCEXEC);
	kc->ctlfd = -1;
	if(kc->file == nil || kc->consfd < 0){
		free(kc->file);
		free(kc);
		return nil;
	}
	kc->c = chancreate(sizeof(Rune), 64);
	if(kc->c == nil){
		close(kc->consfd);
		free(kc->file);
		free(kc);
		return nil;
	}
	kc->pid = proccreate(metakbdproc, kc, 8192);
	return kc;
}
