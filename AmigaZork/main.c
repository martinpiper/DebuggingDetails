#include "support/gcc8_c_support.h"
#include <exec/types.h>
#include <exec/execbase.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <graphics/gfx.h>
#include <graphics/view.h>
#include <hardware/cia.h>
#include <hardware/custom.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <hardware/intbits.h>

struct ExecBase *SysBase;
volatile struct Custom *custom;
struct DosLibrary *DOSBase;
struct IntuitionBase *IntuitionBase;
struct GfxBase *GfxBase;

//volatile struct CIA *ciaa = (volatile struct CIA *)0xbfe001;
__attribute__((always_inline)) inline short MouseLeft(){return !((*(volatile UBYTE*)0xbfe001)&64);}	
__attribute__((always_inline)) inline short MouseRight(){return !((*(volatile UWORD*)0xdff016)&(1<<10));}

static inline void WriteHAM16(PLANEPTR *planes, ULONG byteOffset, const UWORD p[6])
{
    *(UWORD *)(planes[0] + byteOffset) = p[0];
    *(UWORD *)(planes[1] + byteOffset) = p[1];
    *(UWORD *)(planes[2] + byteOffset) = p[2];
    *(UWORD *)(planes[3] + byteOffset) = p[3];
    *(UWORD *)(planes[4] + byteOffset) = p[4];
    *(UWORD *)(planes[5] + byteOffset) = p[5];
}

int main(void)
{
    SysBase = *(struct ExecBase **)4UL;
	custom = (struct Custom*)0xdff000;

    IntuitionBase = (struct IntuitionBase *)OpenLibrary((CONST_STRPTR)"intuition.library", 0);
    GfxBase = (struct GfxBase *)OpenLibrary((CONST_STRPTR)"graphics.library", 0);
	DOSBase = (struct DosLibrary*)OpenLibrary((CONST_STRPTR)"dos.library", 0);

//    KPrintF("Hello debugger from Amiga!\n");
	Write(Output(), (APTR)"Zork III Picture viewer\n", 24);
//	Delay(50);
//	warpmode(1);
//	warpmode(0);
//	Delay(50);

    if (DOSBase)
    {
        Write(Output(), (APTR)"Got DOSBase\n", 12);
    }
    if (IntuitionBase)
    {
        Write(Output(), (APTR)"Got IntuitionBase\n", 18);
    }
    if (GfxBase)
    {
        Write(Output(), (APTR)"Got GfxBase\n", 12);
    }

    if (IntuitionBase && GfxBase)
    {
        struct NewScreen ns =
        {
            0, 0,
            320, 256,
            6,
            0, 1,
            HAM,
            CUSTOMSCREEN | SCREENQUIET/* | SCREENBEHIND*/,
            NULL,
            (UBYTE *)"HAM Screen",
            NULL,
            NULL
        };

        struct Screen *hamScreen = OpenScreen(&ns);
        if (hamScreen)
        {
            struct ViewPort *vp = &hamScreen->ViewPort;
            struct RastPort *rp = &hamScreen->RastPort;

            SetRGB4(vp, 0, 0, 0, 0);
            SetRGB4(vp, 1, 15, 15, 15);

#if 1
            PLANEPTR *planes = hamScreen->RastPort.BitMap->Planes;
            UWORD bytesPerRow = hamScreen->RastPort.BitMap->BytesPerRow; // 40 bytes for 320px wide

            UWORD p[6] = {0, 0, 0, 0, 0, 0};
            for (int bit = 0; bit < 16; bit++)
            {
                UBYTE hamPixel = (bit == 0) ? 0x01 : (0x10 | bit);
                UWORD mask = 1 << (15 - bit);
                for (int plane = 0; plane < 6; plane++)
                {
                    if (hamPixel & (1 << plane))
                    {
                        p[plane] |= mask;
                    }
                }
            }

            for (int y = 0; y < 256; y++) {
                ULONG rowOffset = (ULONG)y * bytesPerRow;
                for (int wordIdx = 0; wordIdx < 20; wordIdx++) {
                    WriteHAM16(planes, rowOffset + (wordIdx * 2), p);
                }
            }
#else

            for (WORD y = 0; y < 256; y++)
            {
                SetAPen(rp, 0);
                WritePixel(rp, 0, y);

                for (WORD r = 0; r < 16; r++)
                {
                    SetAPen(rp, 0x20 | r);
                    WritePixel(rp, 1 + r, y);
                }

                for (WORD g = 0; g < 16; g++)
                {
                    SetAPen(rp, 0x30 | g);
                    WritePixel(rp, 17 + g, y);
                }

                for (WORD b = 0; b < 16; b++)
                {
                    SetAPen(rp, 0x10 | b);
                    WritePixel(rp, 33 + b, y);
                }
            }
#endif

            while (!MouseRight()) {
                WaitTOF();
            }

            CloseScreen(hamScreen);
        }
    }

    if (GfxBase) CloseLibrary((struct Library *)GfxBase);
    if (IntuitionBase) CloseLibrary((struct Library *)IntuitionBase);
    if (DOSBase) CloseLibrary((struct Library *)DOSBase);

    return 0;
}
