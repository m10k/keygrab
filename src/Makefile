OUTPUT = keygrab
OBJECTS = keygrab.o

ifeq ($(PREFIX), )
	PREFIX = /usr
endif
ifeq ($(MANPREFIX), )
	MANPREFIX = $(PREFIX)/share/man
endif

CFLAGS = -pedantic -Wall
LDFLAGS = -lX11

PHONY = all clean install uninstall

ifeq ($(DEBUG), 1)
	CFLAGS += -g
	LDFLAGS += -g
else
	CFLAGS += -O2
endif

all: $(OUTPUT)

install: all
	mkdir -p $(DESTDIR)$(PREFIX)/bin
	install -oroot -groot -m755 keygrab $(DESTDIR)$(PREFIX)/bin

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/keygrab

$(OUTPUT): $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

clean:
	rm -rf $(OBJECTS) $(OUTPUT)

.PHONY: $(PHONY)
