#include "support/gcc8_c_support.h"
#include <exec/types.h>
#include <exec/execbase.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <stddef.h>
#include "ProcessSupport.h"

extern struct ExecBase *SysBase;
extern struct DosLibrary *DOSBase;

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
