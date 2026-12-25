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

int strncmp(const char *s1, const char *s2, size_t n)
{
    while (n > 0 && *s1 && (*s1 == *s2))
    {
        s1++;
        s2++;
        n--;
    }
    if (n == 0)
    {
        return 0;
    }
    return *(const unsigned char *)s1 - *(const unsigned char *)s2;
}

int strcmp(const char *s1, const char *s2)
{
    while (*s1 && (*s1 == *s2))
    {
        s1++;
        s2++;
    }
    return *(const unsigned char *)s1 - *(const unsigned char *)s2;
}

struct ExecBase *SysBase;
volatile struct Custom *custom;
struct DosLibrary *DOSBase;
struct IntuitionBase *IntuitionBase;
struct GfxBase *GfxBase;

//volatile struct CIA *ciaa = (volatile struct CIA *)0xbfe001;
__attribute__((always_inline)) inline short MouseLeft(){return !((*(volatile UBYTE*)0xbfe001)&64);}	
__attribute__((always_inline)) inline short MouseRight(){return !((*(volatile UWORD*)0xdff016)&(1<<10));}

static struct Process *SearchTaskList(struct List *list, const char *targetName)
{
    struct Node *node;
    for (node = list->lh_Head; node->ln_Succ != NULL; node = node->ln_Succ)
    {
        struct Task *task = (struct Task *)node;

        // Only DOS Processes (NT_PROCESS) have SegLists
        if (task->tc_Node.ln_Type != NT_PROCESS)
        {
            continue;
        }

        struct Process *proc = (struct Process *)task;

        // Check standard Task/Process name (Workbench / CreateProc)
        if (task->tc_Node.ln_Name && strcmp(task->tc_Node.ln_Name, targetName) == 0)
        {
            return proc;
        }

        // Check CLI CommandName if running inside a Shell/CLI
        if (proc->pr_CLI != 0)
        {
            struct CommandLineInterface *cli = (struct CommandLineInterface *)BADDR(proc->pr_CLI);
            if (cli->cli_CommandName != 0)
            {
                // BSTR: byte 0 is string length, followed by characters (not always null-terminated)
                UBYTE *bstr = (UBYTE *)BADDR(cli->cli_CommandName);
                UBYTE len = bstr[0];
                if (len == strlen(targetName) && strncmp((char *)&bstr[1], targetName, len) == 0)
                {
                    return proc;
                }
            }
        }
    }
    return NULL;
}

APTR GetProcessCodeStart(const char *procName)
{
    struct Process *proc = NULL;
    APTR codeStart = NULL;

    Forbid();

    proc = SearchTaskList(&SysBase->TaskReady, procName);
    if (!proc)
    {
        proc = SearchTaskList(&SysBase->TaskWait, procName);
    }

    if (proc) {
        BPTR segList = 0;

        if (proc->pr_CLI != 0)
        {
            // For CLI programs, the loaded command's seglist is in cli_Module
            struct CommandLineInterface *cli = (struct CommandLineInterface *)BADDR(proc->pr_CLI);
            segList = cli->cli_Module;
        }
        else if (proc->pr_SegList != 0)
        {
            // For Workbench/CreateProc processes, user code is entry [3] of the SegList array
            BPTR *segArray = (BPTR *)BADDR(proc->pr_SegList);
            segList = segArray[3];
        }

        if (segList != 0)
        {
            // BADDR(segList) points to NextSeg BPTR; +1 ULONG (4 bytes) is the first instruction
            ULONG *hunkPtr = (ULONG *)BADDR(segList);
            codeStart = (APTR)(&hunkPtr[1]);
        }
    }

    Permit();
    return codeStart;
}

char *hexDigits = "0123456789abcdef";
void dumpMemory(BYTE *start, int len)
{
    for (int i = 0 ; i < len ; i++)
    {
        char text[10];
        text[0] = hexDigits[(start[i] >> 4) & 0x0f];
        text[1] = hexDigits[start[i] & 0x0f];
        text[2] = ' ';
        Write(Output(), (APTR)text, 3);
    }
}

void printHex(int value, int len)
{
    for (int i = 0 ; i < len / 2 ; i++)
    {
        char text[10];
        text[0] = hexDigits[(value >> 4) & 0x0f];
        text[1] = hexDigits[value & 0x0f];
        text[2] = ' ';
        Write(Output(), (APTR)text, 3);
        value >>= 8;
    }
}

int main(void)
{
    SysBase = *(struct ExecBase **)4UL;
	custom = (struct Custom*)0xdff000;

    IntuitionBase = (struct IntuitionBase *)OpenLibrary((CONST_STRPTR)"intuition.library", 0);
    GfxBase = (struct GfxBase *)OpenLibrary((CONST_STRPTR)"graphics.library", 0);
	DOSBase = (struct DosLibrary*)OpenLibrary((CONST_STRPTR)"dos.library", 0);

	Write(Output(), (APTR)"Zork III Picture viewer - V1.0\n", 31);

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

    UBYTE *processFound = 0;
    while (!processFound)
    {
        Write(Output(), (APTR)"Waiting for Zork3...\n", 21);

        processFound = GetProcessCodeStart("Zork3");
        if (processFound)
        {
                printHex((int)processFound, 8);
                Write(Output(), (APTR)"...\n", 4);
                dumpMemory(processFound , 0x40);
                Write(Output(), (APTR)"...\n", 4);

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

    printHex((int)processFound, 8);
    Write(Output(), (APTR)"...\n", 4);
    dumpMemory(processFound , 0x40);
    Write(Output(), (APTR)"...\n", 4);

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
                int currentRoom = processFound[0];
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
                    const char *fullPath = "locations/0a.raw";
                    memcpy(filename,fullPath,strlen(fullPath)+1);
                   
                    filename[10] = hexDigits[(currentRoom >> 4) & 0x0f];
                    filename[11] = hexDigits[currentRoom & 0x0f];

                    BPTR file = Open((CONST_STRPTR)filename, MODE_OLDFILE);
                    if (file)
                    {
                        Write(Output(), (APTR)"Found file\n", 11);
                        UBYTE tempRow[(320*6)/8];
                        // Palette info first
                        Seek(file,(320*180*6)/8 , OFFSET_BEGINNING);
                        Read(file , tempRow , 16 * sizeof(UWORD));
                        for (int i = 0 ; i < 16 ; i++)
                        {
                            UWORD pal = ((UWORD*)tempRow)[i];
                            SetRGB4(vp, i, (pal >> 8) & 0xf, (pal >> 4) & 0xf, pal & 0xf);
                        }
                        
                        // Then pixels
                        Seek(file,0 , OFFSET_BEGINNING);
                        for (int row = 0 ; row < 180 ; row++)
                        {
                            int rowOffset = row * bytesPerRow;
                            Read(file , tempRow , sizeof(tempRow));

                            for (int i = 0 ; i < 6 ; i++)
                            {
                                UBYTE *plane = planes[i];
                                int planeOffset = i * bytesPerRow;
                                int thisRow = rowOffset;
                                for (int x = 0 ; x < bytesPerRow ; x++)
                                {
                                    plane[thisRow++] = tempRow[planeOffset++];
                                }
                            }
                        }

                        Close(file);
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
