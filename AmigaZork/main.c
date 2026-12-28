#include "support/gcc8_c_support.h"
#include <exec/types.h>
#include <exec/execbase.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <graphics/gfx.h>
#include <graphics/view.h>
//#include <hardware/cia.h>
#include <hardware/custom.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
//#include <hardware/intbits.h>
#include <string.h>
#include <stddef.h>
#include "ProcessSupport.h"
#include "DecompressV.h"
#include "DecompressU.h"

//#define FORCE_LOCATION 10

struct ExecBase *SysBase;
volatile struct Custom *custom;
struct DosLibrary *DOSBase;
struct IntuitionBase *IntuitionBase;
struct GfxBase *GfxBase;

//volatile struct CIA *ciaa = (volatile struct CIA *)0xbfe001;
__attribute__((always_inline)) inline short MouseLeft(){return !((*(volatile UBYTE*)0xbfe001)&64);}	
__attribute__((always_inline)) inline short MouseRight(){return !((*(volatile UWORD*)0xdff016)&(1<<10));}

static UBYTE ChunkyScreen[65536];
static UBYTE ChunkyScreenCompressed[65536];

int main(void)
{
    SysBase = *(struct ExecBase **)4UL;
	custom = (struct Custom*)0xdff000;

    IntuitionBase = (struct IntuitionBase *)OpenLibrary((CONST_STRPTR)"intuition.library", 0);
    GfxBase = (struct GfxBase *)OpenLibrary((CONST_STRPTR)"graphics.library", 0);
	DOSBase = (struct DosLibrary*)OpenLibrary((CONST_STRPTR)"dos.library", 0);

	Write(Output(), (APTR)"Zork III Picture viewer - V1.0.1\n", 33);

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

#ifndef FORCE_LOCATION
    UBYTE *processFound = 0;
    while (!processFound)
    {
        Write(Output(), (APTR)"Waiting for Zork3...\n", 21);

        processFound = GetProcessCodeStart("Zork3");
        if (processFound)
        {
//                printHex((int)processFound, 8);
//                Write(Output(), (APTR)"...\n", 4);
//                dumpMemory(processFound , 0x40);
//                Write(Output(), (APTR)"...\n", 4);

                int found = 0;
                // Look for process data: 002D 722D 6800 XX2D
                for (int i = 0 ; i < 0x80000 ; i++)
                {
                    if ( (processFound[i + 0] == 0x00)
                        && (processFound[i + 1] == 0x2d)
                        && (processFound[i + 2] == 0x72)
                        && (processFound[i + 3] == 0x2d)
                        && (processFound[i + 4] == 0x68)
                        && (processFound[i + 5] == 0x00)
            //            && (processFound[i + 6] == 0x04)
                        && (processFound[i + 7] == 0x2d)
                    )
                    {
                        Write(Output(), (APTR)"Found Zork3\n", 12);
                        processFound += i;
                        processFound -= 0x18;
                        found = 1;
                        break;
                    }
                }
                if (!found)
                {
                    processFound = 0;
                }
        }
        if (!processFound)
        {
            Delay(100);
        }
    }

//    printHex((int)processFound, 8);
//    Write(Output(), (APTR)"...\n", 4);
//    dumpMemory(processFound , 0x40);
//    Write(Output(), (APTR)"...\n", 4);
#endif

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

            PLANEPTR *planes = hamScreen->RastPort.BitMap->Planes;
            UWORD bytesPerRow = hamScreen->RastPort.BitMap->BytesPerRow; // 40 bytes for 320px wide

            int oldRoom = -1;
            while (!MouseRight())
            {
#ifdef FORCE_LOCATION
                int currentRoom = FORCE_LOCATION;
#else
                int currentRoom = processFound[0];
#endif
                // Apply any special case remapping
                if (currentRoom == 0x66)
                {
                    currentRoom = 0x61;
                }
                else if (currentRoom == 0x69)
                {
                    currentRoom = 0x62;
                }

                // If the room changes then try to load and render the image
                if (oldRoom != currentRoom)
                {
                    oldRoom = currentRoom;
                    Write(Output(), (APTR)"Room change detected ", 21);
                    printHex(currentRoom, 2);
                    Write(Output(), (APTR)"\n", 1);

                    char filename[100];
                    const char *fullPath = "compressed/0a.raw.cmpu";
                    memcpy(filename,fullPath,strlen(fullPath)+1);
                   
                    filename[11] = hexDigits[(currentRoom >> 4) & 0x0f];
                    filename[12] = hexDigits[currentRoom & 0x0f];

                    BPTR file = Open((CONST_STRPTR)filename, MODE_OLDFILE);
                    if (file)
                    {
                        Write(Output(), (APTR)"Found file\n", 11);
                        // Palette info first
                        int compSize = Read(file , ChunkyScreenCompressed , sizeof(ChunkyScreenCompressed));
                        Close(file);

                        int destLen;
//                        DecompressV(ChunkyScreenCompressed,compSize,ChunkyScreen,&destLen);
                        DecompressU(ChunkyScreenCompressed,compSize,ChunkyScreen,&destLen);
                        Write(Output(), (APTR)"Decomp\n", 7);

                        for (int i = 0 ; i < 16 ; i++)
                        {
                            UWORD pal = ((UWORD*)ChunkyScreen)[i];
                            SetRGB4(vp, i, (pal >> 8) & 0xf, (pal >> 4) & 0xf, pal & 0xf);
                        }
                        
                        UBYTE *chunkyPixels = ChunkyScreen + 32;
                        // Then pixels
                        int rowOffset = 0;
                        for (int row = 0 ; row < 180 ; row++ , rowOffset += bytesPerRow)
                        {
                            int thisRowOffset = rowOffset;
                            for (int column = 0 ; column < 320/8 ; column++ , thisRowOffset++)
                            {
                                UBYTE currentPlaneData[6] = {0,0,0,0,0,0};

                                for (int shift = 1<<7 ; shift >= 1 ; shift >>= 1)
                                {
                                    UBYTE chunkyPixel = *chunkyPixels;
                                    chunkyPixels++;

                                    for (int i = 5 ; i >= 0 ; i--)
                                    {
                                        if (chunkyPixel & 1)
                                        {
                                            currentPlaneData[i] |= shift;
                                        }
                                        chunkyPixel >>= 1;
                                    }
                                }

                                for (int i = 5 ; i >= 0 ; i--)
                                {
                                    planes[i][thisRowOffset] = currentPlaneData[i];
                                }
                            }
                        }
                    }
                }

                Delay(10);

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

