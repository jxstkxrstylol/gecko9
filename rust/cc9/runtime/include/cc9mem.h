#ifndef _CC9MEM_H
#define _CC9MEM_H
/* Diagnostics for the cc9 allocator's active-block ceiling. Not part of the
 * C/POSIX standard library; used by native allocator tests. */
unsigned long long cc9_mem_active_bytes(void);
unsigned long long cc9_mem_limit_bytes(void);
#endif
