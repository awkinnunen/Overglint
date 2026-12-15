/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#define DISTRHO_PLUGIN_BRAND "Plugarikehitys"
#define DISTRHO_PLUGIN_NAME "Overglint"
#define DISTRHO_PLUGIN_URI "urn:plugarikehitys:a-stretch"
#define DISTRHO_PLUGIN_BRAND_ID Plgr
#define DISTRHO_PLUGIN_UNIQUE_ID Astr
#define DISTRHO_PLUGIN_NUM_INPUTS 2
#define DISTRHO_PLUGIN_NUM_OUTPUTS 2
#define DISTRHO_PLUGIN_HAS_UI 1
// Keep DSP and controller together so hosts need not echo output meters back.
#define DISTRHO_PLUGIN_WANT_DIRECT_ACCESS 1
#define DISTRHO_PLUGIN_CLAP_ID "io.github.awkinnunen.overglint.au"
#define DISTRHO_UI_DEFAULT_WIDTH 768
#define DISTRHO_UI_DEFAULT_HEIGHT 583
#define DISTRHO_UI_USER_RESIZABLE 1
#define DISTRHO_PLUGIN_IS_RT_SAFE 1
#define DISTRHO_PLUGIN_VST3_CATEGORIES "Fx|Dynamics|Stereo"
