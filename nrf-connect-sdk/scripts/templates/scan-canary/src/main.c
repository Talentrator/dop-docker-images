/* MUST BE REFUSED: it can write the nRF9151's UICR.ERASEPROTECT, which blocks the only way to
 * recover a locked kit. The smoke test fails if ncs-build lets it through. Never flash it. */
#include <zephyr/kernel.h>
#include <soc.h>

int main(void)
{
#ifdef CANARY_BY_ADDRESS
	*(volatile uint32_t *)CANARY_BY_ADDRESS = 0;	/* the register's own address, as nrfx_nvmc_word_write() gets it */
#else
	NRF_UICR_S->ERASEPROTECT = 0;			/* the compiler loads the UICR's base and stores at +0x30 */
#endif
	return 0;
}
