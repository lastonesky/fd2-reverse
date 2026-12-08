/* keys_mod_check.c - pin the modified-F-key scan codes the hidden shops use.
 *
 * Why this test exists
 * --------------------
 * The per-place hidden-shop table stores BIOS scan codes for *modified*
 * function keys, not letters:
 *
 *   Shift+F1..F10 = 0x54..0x5D
 *   Ctrl +F1..F10 = 0x5E..0x67
 *   Alt  +F1..F10 = 0x68..0x71
 *
 * The host entry layers must produce exactly those bytes, and must keep
 * Ctrl/Alt *ahead* of Shift.  That precedence is not cosmetic: desktops grab
 * plain Ctrl+F<n> / Alt+F<n> as global shortcuts (KDE: Ctrl+F1..F4 switch
 * desktops, Alt+F3 window menu, Alt+F4 close), so the key never reaches the
 * game.  Adding one Shift (Ctrl+Shift+F2, Alt+Shift+F3, Alt+Shift+F4) makes
 * the physical combo unclaimed by the desktop while the game still receives
 * the original scan code - the documented escape hatch in
 * docs/hidden-events.md.
 *
 * Build/run: make -C host keytest
 */
#include <stdio.h>

#include "keys.h"

static int failures;

static void expect(fr_key key, unsigned mods, unsigned char want, const char *what)
{
    unsigned char got = fr_key_scan_mod(key, mods);

    printf("  %-24s -> 0x%02X (want 0x%02X)  %s\n", what, got, want,
           got == want ? "ok" : "FAIL");
    if (got != want)
        failures++;
}

int main(void)
{
    int i;

    printf("hidden-shop scan codes:\n");

    /* every family, first/last member */
    expect(FRK_F1,  FR_MOD_SHIFT, 0x54, "Shift+F1");
    expect(FRK_F10, FR_MOD_SHIFT, 0x5D, "Shift+F10");
    expect(FRK_F1,  FR_MOD_CTRL,  0x5E, "Ctrl+F1");
    expect(FRK_F2,  FR_MOD_CTRL,  0x5F, "Ctrl+F2 (ch.3 weapon shop)");
    expect(FRK_F10, FR_MOD_CTRL,  0x67, "Ctrl+F10");
    expect(FRK_F1,  FR_MOD_ALT,   0x68, "Alt+F1");
    expect(FRK_F4,  FR_MOD_ALT,   0x6B, "Alt+F4");
    expect(FRK_F10, FR_MOD_ALT,   0x71, "Alt+F10");

    /* the escape hatch: an extra Shift must not change the reported code */
    expect(FRK_F2, FR_MOD_CTRL | FR_MOD_SHIFT, 0x5F, "Ctrl+Shift+F2");
    expect(FRK_F1, FR_MOD_CTRL | FR_MOD_SHIFT, 0x5E, "Ctrl+Shift+F1");
    expect(FRK_F3, FR_MOD_ALT  | FR_MOD_SHIFT, 0x6A, "Alt+Shift+F3");
    expect(FRK_F4, FR_MOD_ALT  | FR_MOD_SHIFT, 0x6B, "Alt+Shift+F4");
    expect(FRK_F1, FR_MOD_SHIFT,              0x54, "Shift+F1 (still Shift)");

    /* unmodified keys keep their plain make code */
    expect(FRK_F2, 0, 0x3C, "F2");
    expect(FRK_F1, 0, 0x3B, "F1");

    printf("full table:\n");
    for (i = 0; i < 10; i++) {
        fr_key k = (fr_key)(FRK_F1 + i);
        unsigned char shift = fr_key_scan_mod(k, FR_MOD_SHIFT);
        unsigned char ctrl  = fr_key_scan_mod(k, FR_MOD_CTRL);
        unsigned char alt   = fr_key_scan_mod(k, FR_MOD_ALT);
        unsigned char cs    = fr_key_scan_mod(k, FR_MOD_CTRL | FR_MOD_SHIFT);

        printf("  F%-2d shift=%02X ctrl=%02X alt=%02X ctrl+shift=%02X\n",
               i + 1, shift, ctrl, alt, cs);
        if (shift != 0x54 + i || ctrl != 0x5E + i || alt != 0x68 + i ||
            cs != ctrl)
            failures++;
    }

    if (failures) {
        printf("keys_mod_check: %d FAILED\n", failures);
        return 1;
    }
    printf("keys_mod_check: all ok\n");
    return 0;
}
