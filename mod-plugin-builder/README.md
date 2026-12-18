# Overglint 1.2.1 · MOD Dwarf

Copy `overglint.mk` into `plugins/package/overglint/` of [MOD Plugin Builder](https://github.com/mod-audio/mod-plugin-builder). The recipe references the release tag. After bootstrapping your builder, run

```sh
./build moddwarf overglint
./validate moddwarf overglint
```

The bundle is `Overglint.lv2`. Install the Dwarf archive intact using MOD SDK. Back up your boards and switch to a board without this plugin before updating. Keep a single copy of the bundle.

Tested with MOD Plugin Builder 46fa9fd, its patched Buildroot 2016.02, and an external Bootlin AArch64 GCC 6.4 / glibc 2.26 toolchain targeting Cortex-A35. Validation used host LV2 and Sord tools with MOD and KXStudio schemas. This is a local build and has not been submitted to the store.

The MOD version uses the host bypass control. The editor includes an active indicator and a drag handle. The 25 control inputs match the Default preset. The LV2 URI stays `urn:plugarikehitys:a-stretch`. LV2 version 4.0 adds optional Dyno controls and four meters. Dyno Amount defaults to zero.

The 1.2.1 update brings the Dwarf layout to desktop editors. The Dwarf DSP, panel, LV2 version and control ports are unchanged from 1.2.0.
