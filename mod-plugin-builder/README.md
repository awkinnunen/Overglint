# Overglint 1.1.2 · MOD Dwarf

Copy `overglint.mk` into `plugins/package/overglint/` of [MOD Plugin Builder](https://github.com/mod-audio/mod-plugin-builder). The recipe references the release tag. After bootstrapping your builder, run

```sh
./build moddwarf overglint
./validate moddwarf overglint
```

The bundle is `Overglint.lv2`. Install the Dwarf archive intact using MOD SDK. Back up your boards and switch to a board without this plugin before updating. Keep a single copy of the bundle.

Tested with MOD Plugin Builder 46fa9fd, its patched Buildroot 2016.02, and an external Bootlin AArch64 GCC 6.4 / glibc 2.26 toolchain targeting Cortex-A35. Validation used host LV2 and Sord tools with MOD and KXStudio schemas. This is a local build and has not been submitted to the store.

The MOD version uses the host bypass control. The editor includes an active indicator and a drag handle. The 14 control inputs match the Default preset. The UID stays `urn:plugarikehitys:a-stretch`. Desktop and JSFX downloads retain their previous versions.
