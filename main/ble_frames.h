#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// v1 wire header: magic, kind, transfer id LE16, byte offset LE16, total LE16.
// kind 0 is an atomic command, 1/3/4/5 frozen status/diagnostics/history/events.
// Requests for a page append a LE32 history cursor. No ATT value exceeds 512.
enum { SHU1_FRAME_HEADER=8, SHU1_FRAME_MAX=512, SHU1_FRAME_MAGIC=0xa1 };

static inline unsigned shu1_get16(const uint8_t *p) {return (unsigned)p[0] | ((unsigned)p[1]<<8);}
static inline void shu1_put16(uint8_t *p, unsigned v) {p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}

typedef struct {
    unsigned id, total, used;
    uint8_t body[CONFIG_SHU1_BLE_MAX_WRITE_BYTES+1];
} shu1_assembly_t;

static inline void shu1_reset_assembly(shu1_assembly_t *a) {
    memset(a,0,sizeof(*a));
}

// 0: accepted fragment, 1: complete, -1: abort without side effects.
static inline int shu1_assemble(shu1_assembly_t *a,const uint8_t *p,size_t n) {
    if (n<=SHU1_FRAME_HEADER || n>SHU1_FRAME_MAX || p[0]!=SHU1_FRAME_MAGIC || p[1]!=0)
        goto abort;
    const unsigned id=shu1_get16(p+2), off=shu1_get16(p+4), total=shu1_get16(p+6);
    if (!id || !total || total>=sizeof(a->body) || off+n-SHU1_FRAME_HEADER>total) goto abort;
    if (off==0) {
        shu1_reset_assembly(a);
        a->id=id;
        a->total=total;
    }
    if (a->id!=id || a->used!=off || a->total!=total) goto abort;
    memcpy(a->body+off,p+SHU1_FRAME_HEADER,n-SHU1_FRAME_HEADER);
    a->used+=n-SHU1_FRAME_HEADER;
    return a->used==a->total;
abort:
    shu1_reset_assembly(a);
    return -1;
}

static inline unsigned shu1_page_length(unsigned mtu, unsigned remaining) {
    if (mtu<23) return 0;
    // Leave one byte of headroom to avoid triggering a Read Blob procedure.
    unsigned n=(mtu-2<SHU1_FRAME_MAX?mtu-2:SHU1_FRAME_MAX)-SHU1_FRAME_HEADER;
    return n<remaining?n:remaining;
}
