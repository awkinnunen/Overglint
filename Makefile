# SPDX-License-Identifier: GPL-3.0-or-later
BUNDLE ?= build/linux/Overglint.lv2
WITH_X11 ?= 1
CFLAGS ?= -O2 -Wall -Wextra
UI_LIBS ?= -l:libcairo.so.2 -l:libX11.so.6
RESOURCES := $(patsubst modgui/%,$(BUNDLE)/modgui/%,$(wildcard modgui/*))
ifeq ($(WITH_X11),0)
RESOURCES := $(filter-out $(BUNDLE)/modgui/panel.png,$(RESOURCES))
endif
all: $(BUNDLE)/overglint.so $(BUNDLE)/manifest.ttl $(BUNDLE)/default.ttl $(BUNDLE)/overglint.ttl $(BUNDLE)/modgui.ttl $(RESOURCES)
ifeq ($(WITH_X11),1)
all: $(BUNDLE)/editor.so $(BUNDLE)/editor.ttl
endif
$(BUNDLE) $(BUNDLE)/modgui:
	mkdir -p "$@"
$(BUNDLE)/overglint.so: overglint.c include/lv2.h include/dsp_sample.h include/atom.h include/urid.h include/meter_feed.h | $(BUNDLE)
	$(CC) $(CFLAGS) -std=c99 -fPIC -shared -Iinclude -o "$@" overglint.c -lm
$(BUNDLE)/editor.so: ui/editor.c include/panel.h ui/cairo_api.h include/ui.h include/urid.h include/lv2.h | $(BUNDLE)
	$(CC) $(CFLAGS) $(X11_CFLAGS) -std=c99 -fPIC -shared -Iinclude -o "$@" ui/editor.c $(UI_LIBS) -lm
$(BUNDLE)/manifest.ttl: metadata/manifest.ttl metadata/editor.ttl Makefile | $(BUNDLE)
	cp "$<" "$@"
ifeq ($(WITH_X11),1)
	cat metadata/editor.ttl >> "$@"
endif
# The X11 editor consumes the original eight scalar levels. Only the MOD
# bundle advertises the new meter ports and uses a read-only Atom stream.
ifeq ($(WITH_X11),0)
$(BUNDLE)/overglint.ttl: metadata/overglint.ttl metadata/meter-ports.inc Makefile | $(BUNDLE)
	sed 's/lv2:minorVersion 4 ; lv2:microVersion 0/lv2:minorVersion 6 ; lv2:microVersion 2/' "$<" > "$@"
	cat metadata/meter-ports.inc >> "$@"
$(BUNDLE)/modgui.ttl: metadata/modgui.ttl Makefile | $(BUNDLE)
	sed '/modgui:monitoredOutputs/c\ ] .' "$<" > "$@"
endif
$(BUNDLE)/%.ttl: metadata/%.ttl | $(BUNDLE)
	cp "$<" "$@"
$(BUNDLE)/modgui/%: modgui/% | $(BUNDLE)/modgui
	cp "$<" "$@"

.PHONY: artwork
artwork:
	python3 ui/art.py
	mkdir -p build
	$(CC) $(CFLAGS) $(X11_CFLAGS) -std=c99 -DPANEL_PREVIEW -Iinclude -o build/preview ui/editor.c $(UI_LIBS) -lm
	build/preview modgui/panel.png docs/desktop.png -31 -20 -10 -37 1
