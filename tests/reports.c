// SPDX-License-Identifier: GPL-2.0-only
#include "../include/PenReports.h"
#include "../include/PenMotionSettings.h"
#include <assert.h>
#include "../include/PenAccess.h"
#include <stdio.h>

int main(void) {
    assert(penAccessMissing(0,0,0,0)==0);
    assert(penAccessMissing(1,0,0,0)==PenListen);
    assert(penAccessMissing(1,1,1,0)==PenPost);
    assert(penAccessMissing(1,1,1,1)==0);
    for (unsigned mode=0; mode<4; ++mode) {
        unsigned required=penRequired(mode&1,mode&2);
        assert(required==(mode==0 ? 4u : mode==1 ? 5u : 7u));
        for (unsigned granted=0; granted<8; ++granted)
            assert(penMissing(required,granted&4,granted&1,granted&2)==(required & ~granted));
    }
    puts("PASS Bluetooth, input and posting permissions across 32 combinations");
    unsigned pending=PenPost;
    assert(penNeedsRefresh(&pending,PenPost));
    assert(!penNeedsRefresh(&pending,PenPost));
    pending=PenListen;
    assert(!penNeedsRefresh(&pending,PenPost));
    unsigned value;
    int dx, dy;
    uint8_t rel[] = {1,0,255,127,0};
    assert(pen_relative(0x4d80,rel,5,&dx,&dy) && dx == -1 && dy == 127);
    assert(pen_relative(0x4d80,rel+1,4,&dx,&dy) && dx == -1 && dy == 127);
    assert(!pen_relative(0x4d80,rel,3,&dx,&dy));
    assert(!pen_relative(0x4d81,rel,5,&dx,&dy));
    uint8_t bare[14] = {5,1}, prefixed[15] = {5,255,15};
    assert(pen_decode(0x4d80,5,bare,14,&value) && value == 261);
    assert(pen_decode(0x4d80,5,bare,2,&value) && value == 261);
    assert(pen_decode(0x4d80,5,prefixed,15,&value) && value == 4095);
    assert(pen_decode(0x4d80,5,prefixed,3,&value) && value == 4095);
    assert(!pen_decode(0x4d80,5,prefixed,13,&value));
    assert(!pen_decode(0x4d80,4,prefixed,15,&value));
    assert(!pen_decode(0x4d82,5,bare,14,&value));
    uint8_t high[] = {255,255};
    assert(pen_decode(0x4d81,5,high,2,&value) && value == 16383);
    for (unsigned mask = 0; mask < 8; ++mask) {
        uint8_t keys[] = {2,mask&1?0x4e:0,mask&2?0x4b:0,mask&4?0x6e:0};
        assert(pen_decode(0x4d80,2,keys,4,&value) && value == mask);
        assert(pen_decode(0x4d80,2,keys+1,3,&value) && value == mask);
    }
    for (unsigned a=0; a<PEN_KEY_MODE_COUNT; ++a)
        for (unsigned b=0; b<PEN_KEY_MODE_COUNT; ++b)
            for (unsigned c=0; c<PEN_KEY_MODE_COUNT; ++c) {
                unsigned opt=pen_motion_pack_v3(1000,2,0,a,b,c);
                assert(pen_motion_valid(opt));
                assert(pen_motion_key_mode(opt,0)==a && pen_motion_key_mode(opt,1)==b &&
                       pen_motion_key_mode(opt,2)==c);
            }
    puts("PASS pressure layouts, 8 button masks, 3375 mappings");
}
