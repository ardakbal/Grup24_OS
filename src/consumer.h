#ifndef GROUP24_CONSUMER_H
#define GROUP24_CONSUMER_H

#include "producer.h"

/* WorkerArgs.in_buffer zorunludur. out_buffer NULL ise son tüketici,
 * aksi halde iki tampon arasında işlem yapan ara düğümdür. */
void *consumer_thread(void *arg);

#endif
