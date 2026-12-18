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
$(BUNDLE)/overglint.so: overglint.c include/lv2.h include/dsp_sample.h | $(BUNDLE)
	$(CC) $(CFLAGS) -std=c99 -fPIC -shared -Iinclude -o "$@" overglint.c -lm
$(BUNDLE)/editor.so: ui/editor.c include/panel.h ui/cairo_api.h include/ui.h include/urid.h include/lv2.h | $(BUNDLE)
	$(CC) $(CFLAGS) $(X11_CFLAGS) -std=c99 -fPIC -shared -Iinclude -o "$@" ui/editor.c $(UI_LIBS) -lm
$(BUNDLE)/manifest.ttl: metadata/manifest.ttl metadata/editor.ttl Makefile | $(BUNDLE)
	cp "$<" "$@"
ifeq ($(WITH_X11),1)
	cat metadata/editor.ttl >> "$@"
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
