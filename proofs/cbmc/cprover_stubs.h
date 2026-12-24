/* CBMC builtin declarations for clangd/LSP (not definitions). */
#ifndef NVSPEED_PROOFS_CBMC_CPROVER_STUBS_H
#define NVSPEED_PROOFS_CBMC_CPROVER_STUBS_H

void __CPROVER_assert(_Bool condition, const char *description);
void __CPROVER_assume(_Bool condition);
unsigned int nondet_uint(void);

#endif
