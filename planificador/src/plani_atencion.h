#ifndef PLANI_ATENCION_H_
#define PLANI_ATENCION_H_

#include "plani_base.h"

//lucas(29/8):para correr en un hilo propio por cada Core conectado
void *atender_core(void *argumento);

#endif