# SPDX-License-Identifier: GPL-3.0-or-later
NAME = Overglint
DPF_PATH ?= ../dpf
DPF_BUILD_DIR ?= ../build/desktop/obj
DPF_TARGET_DIR ?= ../build/desktop/bin
FILES_DSP = OverglintPlugin.cpp core.c
CFLAGS += -I../include
CXXFLAGS += -I../include
.DEFAULT_GOAL := vst3
include $(DPF_PATH)/Makefile.plugins.mk
