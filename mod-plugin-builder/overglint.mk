# Overglint for MOD Dwarf
OVERGLINT_VERSION = v1.2.1-docs.1
OVERGLINT_SITE = $(call github,awkinnunen,Overglint,$(OVERGLINT_VERSION))
OVERGLINT_LICENSE = GPL-3.0+
OVERGLINT_LICENSE_FILES = COPYING
OVERGLINT_BUNDLES = Overglint.lv2

define OVERGLINT_BUILD_CMDS
	cd $(@D) && $(TARGET_MAKE_ENV) $(TARGET_CC) $(TARGET_CFLAGS) -std=gnu11 -Iinclude -ffp-contract=on -O3 -fno-fast-math -fno-math-errno -fPIC -fvisibility=hidden -shared $(TARGET_LDFLAGS) -Wl,--no-undefined -o overglint.so overglint.c -lm
endef

define OVERGLINT_INSTALL_TARGET_CMDS
	$(INSTALL) -d $(TARGET_DIR)/usr/lib/lv2/Overglint.lv2/modgui
	$(INSTALL) -m 0755 $(@D)/overglint.so $(TARGET_DIR)/usr/lib/lv2/Overglint.lv2/
	$(INSTALL) -m 0644 $(@D)/metadata/manifest.ttl $(@D)/metadata/modgui.ttl $(@D)/metadata/default.ttl $(@D)/metadata/overglint.ttl $(@D)/COPYING $(@D)/DISCLAIMER.txt $(@D)/THIRD-PARTY-NOTICES.txt $(TARGET_DIR)/usr/lib/lv2/Overglint.lv2/
	$(INSTALL) -m 0644 $(@D)/modgui/*.js $(@D)/modgui/*.html $(@D)/modgui/*.css $(@D)/modgui/screenshot.png $(@D)/modgui/thumbnail.png $(TARGET_DIR)/usr/lib/lv2/Overglint.lv2/modgui/
endef

$(eval $(generic-package))
