/* Not an example: the fixture that proves the safety net still works.
 *
 * max78002-build runs the bench's firmware-scan on everything it builds, and the
 * bench refuses to flash anything that can open the MAX78002's flash info block -
 * the trim and security settings, which there is no spare board to recover from.
 * The smoke test builds this and FAILS if the scan lets it through. */
#define FLC_ACTRL (*(volatile unsigned int *)0x40029040)

int main(void)
{
    FLC_ACTRL = 0x3a7f5ca3;     /* MXC_FLC_RevA_UnlockInfoBlock()'s */
    FLC_ACTRL = 0xa1e34f20;     /* ACNTL unlock sequence            */
    FLC_ACTRL = 0x9608b2c1;
    while (1) {}
}
