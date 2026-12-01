/*
 * selftest.c -- links the che library and exercises its C ABI.
 *
 *   che-selftest                 print privilege + current token only
 *   che-selftest <uuid-token>    also call Activate(<token>)
 *
 * On a machine where you are NOT admin/root, Activate prints 0 for a token
 * that needs writing -- that is the "not privileged" path, not a bug.
 */
#include "che.h"
#include <stdio.h>

static const char* activate_text(int r)
{
    return r == 2 ? "already set to this token"
         : r == 1 ? "set now (written + verified)"
         : "failed (invalid / not privileged / write error)";
}

int main(int argc, char** argv)
{
    char tok[128];
    int rc = CheReadToken(tok, (int)sizeof(tok));

    printf("privileged      : %s\n", CheIsPrivileged() ? "yes" : "no");
    printf("configured token: %s\n", (rc == 0 && tok[0]) ? tok : "(none)");

    if (argc < 2) {
        printf("\n(pass a token as an argument to exercise Activate)\n");
        return 0;
    }

    int r = Activate(argv[1]);
    printf("\nActivate -> %d (%s)\n", r, activate_text(r));
    return (r == 0) ? 1 : 0;
}
