/* SPDX-License-Identifier: AGPL-3.0-only
 * Compile with -DGINNY_UPSTREAM and unmodified Nuked OPN2 335747d to
 * regenerate the reference traces. Inputs are synthetic register writes.
 */
#include "ym3438.h"
#include <stdint.h>
#include <stdio.h>
#include <inttypes.h>
static void mix(uint64_t* hash,uint16_t value) {
    *hash=(*hash^(value&255u))*UINT64_C(1099511628211);
    *hash=(*hash^(value>>8))*UINT64_C(1099511628211);
}
static uint64_t trace(int variant) {
    static const unsigned short sequence[][2]={
        {0x22,0x0e},{0x24,0xfa},{0x25,0x02},{0x26,0xf2},{0x27,0x0f},
        {0x30,0x11},{0x34,0x03},{0x38,0x42},{0x3c,0x01},
        {0x40,0x16},{0x44,0x11},{0x48,0x1e},{0x4c,0x02},
        {0x50,0x1a},{0x54,0x1f},{0x58,0x1c},{0x5c,0x1e},
        {0x60,0x8c},{0x64,0x88},{0x68,0x0b},{0x6c,0x86},
        {0x70,0x08},{0x74,0x09},{0x78,0x02},{0x7c,0x01},
        {0x80,0x67},{0x84,0x65},{0x88,0x65},{0x8c,0x5a},
        {0x90,0x0c},{0x94,0x09},{0xb0,0x20},{0xb4,0xf5},
        {0xa4,0x22},{0xa0,0x1d},{0x28,0xf0},
        {0x132,0x05},{0x142,0x14},{0x152,0x1f},{0x182,0x6e},{0x1b2,7},
        {0x1b6,0xc0},{0x1a6,0x23},{0x1a2,0x12},{0x28,0x16}
    };
    ym3438_t state;
    OPN2_Reset(&state);
#ifdef GINNY_UPSTREAM
    OPN2_SetChipType(variant);
#else
    OPN2_SetChipType(&state,variant);
#endif
    uint64_t result=UINT64_C(14695981039346656037);
    for(unsigned t=0;t<262144;t++) {
        unsigned idx=t/36u,sub=t%36u;
        unsigned addr=0,data=0;
        if(idx<sizeof(sequence)/sizeof(sequence[0])) {addr=sequence[idx][0];data=sequence[idx][1];}
        else if(idx%800==0){addr=0xb0;data=0x18+idx/800-1;}
        else if(idx==401){addr=0x27;data=0xbf;}
        else if(idx==802){addr=0x27;data=0x4f;}
        else if(idx==803){addr=0xac;data=0x23;}
        else if(idx==804){addr=0xa8;data=0x24;}
        else if(idx==1601){addr=0x2b;data=128;}
        else if(idx>1601 && idx<2400){addr=0x2a;data=(idx*31u+9u)&255;}
        else if(idx==2401){addr=0x2b;data=0;}
        else if(idx==2500){addr=0x27;data=0x30;}
        else if(idx==7100){addr=0x28;data=0;}
        if(addr && sub==0) OPN2_Write(&state,(addr>>7)&2,addr&255);
        if(addr && sub==2) OPN2_Write(&state,((addr>>7)&2)|1,data);
        int16_t lr[2];
        OPN2_Clock(&state,lr);
        mix(&result,(uint16_t)lr[0]);mix(&result,(uint16_t)lr[1]);
        mix(&result,(uint16_t)OPN2_ReadIRQPin(&state));
        mix(&result,(uint16_t)OPN2_Read(&state,0));
    }
    return result;
}
int main(void) {
    uint64_t a=trace(ym3438_mode_ym2612),b=trace(ym3438_mode_readmode);
    printf("YM2612=%016" PRIx64 " YM3438=%016" PRIx64 "\n",a,b);
#ifdef GINNY_UPSTREAM
    return 0;
#else
    return a!=UINT64_C(0x90f00fdc84fa23cd) || b!=UINT64_C(0x0fe0c907f7803c31);
#endif
}
