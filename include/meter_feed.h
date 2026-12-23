// SPDX-License-Identifier: GPL-3.0-or-later
// Read-only MOD metering. Targeted patch:Get parsing adapted from Luode EQ.
// Define METER_URI, METER_COUNT and METER_PERIOD_MS before inclusion.
#pragma once
#include "lv2.h"
#include "atom.h"
#include "urid.h"
#include <stdbool.h>
#include <string.h>
#define PATCH_URI "http://lv2plug.in/ns/ext/patch#"
typedef struct {
    LV2_URID sequence, object, urid, get, property, frame, set, value, vector, real;
} DisplayIDs;

static inline void display_map(DisplayIDs *ids,const LV2_Feature *const *features) {
    for(;features&&*features;features++) {
        if(strcmp((*features)->URI,LV2_URID__map))continue;
        const LV2_URID_Map *m=(const LV2_URID_Map*)(*features)->data;
        if(!m||!m->map)return;
        DisplayIDs v={
            m->map(m->handle,LV2_ATOM__Sequence),m->map(m->handle,LV2_ATOM__Object),
            m->map(m->handle,LV2_ATOM__URID),m->map(m->handle,PATCH_URI "Get"),
            m->map(m->handle,PATCH_URI "property"),m->map(m->handle,METER_URI),
            m->map(m->handle,PATCH_URI "Set"),m->map(m->handle,PATCH_URI "value"),
            m->map(m->handle,LV2_ATOM__Vector),m->map(m->handle,LV2_ATOM__Float)
        };
        if(v.sequence&&v.object&&v.urid&&v.get&&v.property&&v.frame)*ids=v;
        return;
    }
}

static inline bool display_get(const DisplayIDs *ids,const uint8_t *p,size_t n) {
    LV2_Atom_Object_Body object;
    if(n<sizeof(object))return false;
    memcpy(&object,p,sizeof(object));
    if(object.otype!=ids->get)return false;
    p+=sizeof(object);n-=sizeof(object);
    for(unsigned i=0;i<16&&n>=sizeof(LV2_Atom_Property_Body);i++) {
        LV2_Atom_Property_Body prop;
        memcpy(&prop,p,sizeof(prop));
        p+=sizeof(prop);n-=sizeof(prop);
        if(prop.value.size>n)return false;
        if(prop.key==ids->property&&prop.value.type==ids->urid&&prop.value.size==sizeof(LV2_URID)){
            LV2_URID uri;
            memcpy(&uri,p,sizeof(uri));
            return uri==ids->frame;
        }
        size_t bytes=(prop.value.size+7u)&~7u;
        if(bytes>n)return false;
        p+=bytes;n-=bytes;
    }
    return false; // A generic Get on preset restore must not wake a display.
}

static inline bool display_requested(const DisplayIDs *ids,const LV2_Atom_Sequence *seq) {
    if(seq->atom.type!=ids->sequence||seq->atom.size<sizeof(seq->body)||seq->atom.size>65536)return false;
    const uint8_t *p=(const uint8_t *)(seq+1);
    size_t n=seq->atom.size-sizeof(seq->body);
    for(unsigned i=0;i<32&&n>=sizeof(LV2_Atom_Event);i++) {
        LV2_Atom_Event ev;
        memcpy(&ev,p,sizeof(ev));
        p+=sizeof(ev);n-=sizeof(ev);
        if(ev.body.size>n)return false;
        if(ev.body.type==ids->object&&display_get(ids,p,ev.body.size))return true;
        size_t bytes=(ev.body.size+7u)&~7u;
        if(bytes>n)return false;
        p+=bytes;n-=bytes;
    }
    return false;
}

// The complete message has a fixed, padded size for either panel.
typedef struct {
    LV2_Atom_Sequence seq;
    LV2_Atom_Event event;
    LV2_Atom_Object_Body object;
    LV2_Atom_Property_Body key;
    uint32_t property, pad;
    LV2_Atom_Property_Body value;
    LV2_Atom_Vector_Body vector;
    float version, count, levels[METER_COUNT];
} MeterMessage;
typedef char MeterLayoutCheck[sizeof(MeterMessage)==96+4*METER_COUNT &&
                              sizeof(MeterMessage)%8==0 ? 1 : -1];

typedef struct {
    const LV2_Atom_Sequence* request;
    LV2_Atom_Sequence* notify;
    DisplayIDs ids;
    uint32_t lease, period, remaining, until;
    bool managed, active, due, cached;
    float last[METER_COUNT];
} MeterFeed;

static inline void meter_init(MeterFeed *f, double rate, const LV2_Feature *const *features) {
    display_map(&f->ids,features);
    if(rate<1 || rate>1000000)rate=48000;
    f->lease=(uint32_t)(rate*2.5);
    f->period=(uint32_t)(rate*METER_PERIOD_MS*.001+.5);
    if(!f->period)f->period=1;
}
static inline void meter_reset(MeterFeed *f) {
    f->remaining=f->until=0;
    f->active=f->cached=f->managed=f->due=false;
}
// The caller always owns the original scalar outputs. Unconnected Atom
// ports or no URID map select legacy behaviour without a timeout.
static inline void meter_begin(MeterFeed *f, uint32_t n) {
    const DisplayIDs *ids=&f->ids;
    LV2_Atom_Sequence *out=f->notify;
    f->managed=out && f->request && ids->sequence && ids->set && ids->value && ids->vector && ids->real;
    const bool get=f->managed && display_requested(ids,f->request);
    const uint32_t capacity=out ? out->atom.size : 0;
    if(out && ids->sequence && capacity>=sizeof(out->body)) {
        out->atom.size=sizeof(out->body);
        out->atom.type=ids->sequence;
        memset(&out->body,0,sizeof(out->body));
    }
    if(!f->managed) {
        f->remaining=0; f->active=true; f->due=f->cached=false;
        return;
    }
    if(get) {
        if(!f->remaining)f->until=0;
        f->remaining=f->lease;
        f->cached=false; // A second view also needs the current steady frame.
    }
    f->active=f->remaining>0;
    f->remaining=f->remaining>n ? f->remaining-n : 0;
    f->due=false;
    if(!f->active || !n)return;
    if(f->until>n){f->until-=n;return;}
    if(capacity<sizeof(MeterMessage)-sizeof(LV2_Atom)){f->until=0;return;}
    // Retain the fractional block, including with variable host buffers.
    const uint32_t late=f->until ? n-f->until : 0;
    f->until=late<f->period ? f->period-late : f->period;
    f->due=true;
}
static inline void meter_send(MeterFeed *f,const float *levels) {
    if(!f->due || (f->cached&&!memcmp(f->last,levels,sizeof(f->last))))return;
    const DisplayIDs *ids=&f->ids;
    MeterMessage msg;
    memset(&msg,0,sizeof(msg));
    msg.seq.atom.size=sizeof(msg)-sizeof(LV2_Atom);
    msg.seq.atom.type=ids->sequence;
    msg.event.body.size=sizeof(msg)-sizeof(msg.seq)-sizeof(msg.event);
    msg.event.body.type=ids->object;
    msg.object.otype=ids->set;
    msg.key.key=ids->property;
    msg.key.value.size=sizeof(LV2_URID);
    msg.key.value.type=ids->urid;
    msg.property=ids->frame;
    msg.value.key=ids->value;
    msg.value.value.size=sizeof(msg.vector)+(METER_COUNT+2)*sizeof(float);
    msg.value.value.type=ids->vector;
    msg.vector.child_size=sizeof(float);
    msg.vector.child_type=ids->real;
    msg.version=1;msg.count=METER_COUNT;
    memcpy(msg.levels,levels,sizeof(msg.levels));
    memcpy(f->last,levels,sizeof(f->last));
    f->cached=true;
    memcpy(f->notify,&msg,sizeof(msg));
}
#undef PATCH_URI
