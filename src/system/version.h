/*
    TOUR:

    system/version.h 
    Turlum25, 22 Nov 2026
    =====================
    Contains version stuff.

    Added: 0.06b2

    yummy code! who would vibecode such
    a simple header, don't be a crybaby
*/

#ifndef VER_H
#define VER_H

#include "../kernel.h"

char sysname[65] = "tour"; // TOUR
char vernum[65] = "0.10"; // eg 0.06b2

                         // Dec 16 2026: FINALLY! 0.10 on TOUR!
                        //  September 23 - December 15 2026: 0.01 - 0.09.
                       //   Thank you DYTRootRed for joining in 0.09, wish you the best!

char branch[65] = "branch:main"; // What branch this is in.
char build[65] = "RELEASE";

int VERSION(int COLOR) { // This will never \n
    // Notes: This int just prints the version. Mod however you like, forkers 
    //        COLOR defines the color you wanna put. 
    printcol(vernum, COLOR);
}


#endif 
