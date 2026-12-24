#ifndef DEADLOCK_H
#define DEADLOCK_H

void deadlock_init(void);
int deadlock_check(int resource_count, const int *allocated, const int *requested);

#endif
