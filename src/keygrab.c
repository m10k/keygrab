/*
 * Keygrab - Grab X11 keyboard events and invoke a handler
 * Copyright (C) 2026 Matthias Kruk
 *
 * Keygrab is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published
 * by the Free Software Foundation; either version 3, or (at your
 * option) any later version.
 *
 * Keygrab is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with keygrab; see the file COPYING.  If not, write to the
 * Free Software Foundation, Inc., 59 Temple Place - Suite 330,
 * Boston, MA 02111-1307, USA.
 */

#include <stdio.h>
#include <errno.h>
#include <getopt.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <X11/XKBlib.h>

#define ALLMODMASK      (Mod1Mask | Mod2Mask | Mod3Mask | Mod4Mask | Mod5Mask)
#define ALLMASK         (ShiftMask | ControlMask | ALLMODMASK)
#define CLEANMASK(mask) (mask & ~LockMask & ALLMASK)

#define MODE_IDLE  0
#define MODE_INPUT 1

#define SHORTOPTS "c:hqt:v"

static unsigned running     = 0;
static unsigned mode        = -1;
static int verbosity        = 0;
static const char *handler  = NULL;
static KeySym trigger_key   = XK_F1;
static unsigned trigger_mod = Mod4Mask;

#define VERBOSE      (verbosity > 0)
#define VERY_VERBOSE (verbosity > 1)

static struct option cmd_opts[] = {
	{ "command", required_argument, 0, 'c' },
	{ "help",    no_argument,       0, 'h' },
	{ "quiet",   no_argument,       0, 'q' },
	{ "trigger", required_argument, 0, 't' },
	{ "verbose", no_argument,       0, 'v' },
	{ NULL }
};

static void print_usage(const char *argv0)
{
	printf("Usage: %s [OPTIONS]\n"
	       "\n"
	       " -c  --command <cmd>   Command to pass events to\n"
	       " -h  --help            Print this text\n"
	       " -q  --quiet           Be more quiet\n"
	       " -t  --trigger <key>   Keyboard shortcut that triggers keygrab\n"
	       " -v  --verbose         Be more verbose\n",
	       argv0);
}

static void grab_key(Display *disp, Window window, KeySym sym, unsigned int mod)
{
	KeyCode code;

	code = XKeysymToKeycode(disp, sym);

	XGrabKey(disp, code, mod,            window, True, GrabModeAsync, GrabModeAsync);
	XGrabKey(disp, code, mod | LockMask, window, True, GrabModeAsync, GrabModeAsync);
}

static void idle_mode(Display *disp, Window root)
{
	XUngrabKeyboard(disp, 0);
	XUngrabKey(disp, AnyKey, AnyModifier, root);
	grab_key(disp, root, trigger_key, trigger_mod);
	XSync(disp, False);

	if (VERBOSE) {
		fprintf(stderr, "Idle mode\n");
	}

	mode = MODE_IDLE;
}

static void invoke_command(const KeySym keysym, const unsigned modmask)
{
	pid_t pid;

	if (VERY_VERBOSE) {
		fprintf(stderr, "Keysym: %lx, keymod: %x\n", keysym, modmask);
	}

	pid = fork();

	if (pid == 0) {
		char keyarg[16];
		char modarg[16];
		char *argv[4];

		snprintf(keyarg, sizeof(keyarg), "0x%lx", keysym);
		snprintf(modarg, sizeof(modarg), "0x%x", modmask);

		argv[0] = (char*)handler;
		argv[1] = keyarg;
		argv[2] = modarg;
		argv[3] = NULL;

		setsid();

		execvp(handler, argv);
		exit(0);
	}
}

static void input_mode(Display *disp, Window root)
{
	XGrabKeyboard(disp, root, True, GrabModeAsync, GrabModeAsync, 0);
	XSync(disp, False);

	if (VERBOSE) {
		fprintf(stderr, "Input mode\n");
	}

	mode = MODE_INPUT;
}

static int handle_keypress(Display *disp, Window root, XKeyEvent *event)
{
	KeySym keysym;
	unsigned int mask;

	keysym = XkbKeycodeToKeysym(disp, event->keycode, 0, 0);
	mask = CLEANMASK(event->state);

	if (keysym == trigger_key && mask == CLEANMASK(trigger_mod)) {
		if (mode == MODE_IDLE) {
			input_mode(disp, root);
		} else {
			idle_mode(disp, root);
		}
	} else {
		invoke_command(keysym, mask);
	}

	return 0;
}

static int parse_trigger(const char *trigger, KeySym *keysym, unsigned *modmask)
{
	const char *sep;
	KeySym sym;
	unsigned mask;

	sep = strchr(trigger, ':');

	mask = 0;
	errno = 0;

	sym = (KeySym)strtoul(trigger, NULL, 0);

	if (errno) {
		return -errno;
	} else if (!sym) {
		/* Trigger key should probably not be zero */
		return -EINVAL;
	}

	if (sep) {
		errno = 0;
		mask = (unsigned)strtoul(sep + 1, NULL, 0);

		if (errno) {
			return -errno;
		}
	}


	*keysym = sym;
	*modmask = mask;

	return 0;
}

int main(int argc, char *argv[])
{
	Display *display;
	unsigned int screen;
	Window root;
	int err;
	int opt;

	do {
		opt = getopt_long(argc, argv, SHORTOPTS,
		                  cmd_opts, NULL);

		switch (opt) {
		case 'c':
			handler = optarg;
			break;

		case 'h':
			print_usage(argv[0]);
			return 1;

		case 'q':
			verbosity--;
			break;

		case 't':
			if (parse_trigger(optarg, &trigger_key, &trigger_mod) < 0) {
				fprintf(stderr, "Could not parse trigger: `%s'\n", optarg);
				return 1;
			}
			break;

		case 'v':
			verbosity++;
			break;

		default:
			opt = -1;
			break;
		}
	} while (opt >= 0);

	display = XOpenDisplay(NULL);

	if (!display) {
		return 1;
	}

	screen = DefaultScreen(display);
	root = RootWindow(display, screen);
	running = 1;
	err = 0;

	XSelectInput(display, root, 0);
	XSync(display, False);

	idle_mode(display, root);

	while (running) {
		XEvent event;

		if (XNextEvent(display, &event) == 0) {
			if (event.type != KeyPress) {
				continue;
			}

			err = handle_keypress(display, root, (XKeyEvent*)&event);
		}
	}

	XCloseDisplay(display);
	return err;
}
